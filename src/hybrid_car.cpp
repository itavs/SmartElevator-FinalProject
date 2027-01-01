#include "hybrid_car.hpp"
#include <cmath>

namespace smartelevator::hybrid::detail {
using namespace physical;
namespace {
bool matches(double a, double b) {
    return std::isfinite(a) && std::isfinite(b) && std::abs(a-b) <= 1e-10 * std::max(std::abs(a), std::abs(b));
}
bool correlated(const Visit& a, const Visit& b) {
    return a.operation == b.operation && a.visit == b.visit && a.revision == b.revision &&
           a.context.boot == b.context.boot && a.context.session == b.context.session &&
           a.context.profile == b.context.profile && a.floor == b.floor && a.expires_ms == b.expires_ms;
}
} // namespace

const ElevatorSpec& compatible(const SimulationConfig& c, const mock::Config& m, double weight) {
    const auto& cars = c.building.elevators;
    const auto it = std::find_if(cars.begin(), cars.end(), [&](const auto& e){ return e.id == m.elevator; });
    require(cars.size() == 3 && it != cars.end(), "Expected two virtual cars and the named mock car");
    const auto& p = m.car;
    require(p.landings.size() >= 2 && p.landings.size() == it->floors.size() &&
            p.start == it->initial_floor, "Incompatible landing count or start");
    require(m.period && m.period <= 60000 && m.period < p.freshness_ms && m.period < p.link_ms,
            "Invalid observation interval");
    const double pitch = m.speed / it->max_speed_floors_per_s;
    require(pitch > 0 && matches(pitch * it->acceleration_floors_per_s2, m.acceleration),
            "Inconsistent nominal acceleration");
    const Landing* prior = nullptr;
    for (const auto& l : p.landings) {
        require(it->floors.contains(l.floor) && c.building.floors.contains(l.floor),
                "Incompatible mock floor set");
        if (prior) {
            const double gap = static_cast<double>(l.floor) - static_cast<double>(prior->floor);
            require(gap > 0 && matches(gap * pitch, l.height_mm - prior->height_mm),
                    "Irregular pitch or inconsistent nominal speed");
        }
        prior = &l;
    }
    const double capacity = p.maximum_g * m.kg_per_g;
    require(std::isfinite(capacity) && capacity >= it->max_weight_kg &&
            (weight > it->max_weight_kg || (weight / m.kg_per_g <= p.maximum_g &&
             (weight / m.kg_per_g) * m.kg_per_g == weight)), "Incompatible synthetic weight conversion");
    for (double door : {it->door_open_s, it->door_close_s}) {
        const double ticks = door / seconds(m.period);
        require(door <= seconds(horizon) && ticks >= 1 && matches(ticks, std::round(ticks)) &&
                (!p.actuated_doors || matches(ticks, 1)), "Door timing cannot be realized on mock grid");
    }
    return *it;
}

MockCar::MockCar(const SimulationConfig& c, const mock::Config& m, const ElevatorSpec& e,
                 Script script, Report& report)
    : floors_(c.building.floors), cfg_(m), spec_(e), script_(script), report_(report),
      plan_(report.mock_plan), controller_(m.car, 1), devices_(m), context_{1,1,m.car.revision},
      resting_(m.car.start) {
    plan_ = {e.id, 0, {}};
    feed(devices_.sample(0, {}).value());
    feed(Enable{context_, true, true});
}

Transition MockCar::feed(const Event& event) {
    auto t = controller_.process(now_, event);
    devices_.apply(t);
    if (t.outcome == Outcome::accepted && std::holds_alternative<Observation>(event))
        last_valid_ = controller_.observation();
    if (t.before != t.after || t.outcome != Outcome::accepted) {
        const auto* sample = std::get_if<Observation>(&event);
        report_.controller.push_back({t, plan_.work.empty() ? "" : plan_.work.front().request.request_id,
                                      sample ? *sample : controller_.observation()});
    }
    if (t.outcome == Outcome::tripped) report_.fault = t.reason;
    require(t.outcome == Outcome::accepted, "Controller interrupted or rejected execution");
    return t;
}

Millis MockCar::boundary() const {
    const auto age = now_ - reading().heartbeat_ms;
    return now_ + std::min({cfg_.period, cfg_.car.link_ms - age, horizon - now_});
}

void MockCar::interrupt(double now) {
    if (controller_.state() == State::fault) return; // Keep the original cause and cleared observation.
    // Stamp an off-grid terminal command at the last elapsed millisecond. Never acquire a future frame.
    auto ms = static_cast<Millis>(now * 1000);
    if (seconds(ms + 1) <= now) ++ms;
    if (seconds(ms) > now) --ms;
    now_ = std::max(now_, ms);
    const auto t = controller_.process(now_, Interrupt{});
    devices_.apply(t);
    report_.fault = t.reason;
    report_.controller.push_back({t, plan_.work.empty() ? "" : plan_.work.front().request.request_id,
                                  std::nullopt});
}

void MockCar::startHead(double now) {
    if (work_ || plan_.work.empty() || now != seconds(now_)) return;
    require(controller_.state() == State::ready, "Mock not ready");
    ++serial_;
    work_ = Visit{context_, serial_, serial_, plan_.revision, target(plan_.work.front()), horizon};
    feed(*work_);
}

bool MockCar::canBoard(double kg) const {
    // Append-only paired visits guarantee at most one passenger aboard.
    return !entering_ && onboard_.empty() && kg <= spec_.max_weight_kg;
}

Millis MockCar::due(double duration) const {
    require(duration >= 0 && duration <= seconds(horizon), "Service exceeds run bound");
    // Compare in the shared seconds domain. For example, 0.07 / 0.01 rounds above seven.
    auto ticks = std::max<Millis>(1, static_cast<Millis>(duration / seconds(cfg_.period)));
    if (seconds(ticks * cfg_.period) < duration) ++ticks;
    return now_ + ticks * cfg_.period;
}

mock::Step MockCar::stimulus() const {
    using I = mock::Injection;
    const auto state = controller_.state();
    if (state == State::moving) {
        if (script_ == Script::emergency) return {I::emergency};
        if (script_ == Script::missing) return {I::missing};
        if (script_ == Script::invalid_position) return {I::invalid_range};
        if (script_ == Script::contradictory) return {I::contradictory};
        if (script_ == Script::stale) return {I::stale};
        if (script_ == Script::link_loss) return {I::no_link_progress};
    }
    if (now_ < deadline_) return {};
    if (!cfg_.car.actuated_doors && state == State::opening) return {I::manual_open};
    if (!cfg_.car.actuated_doors && state == State::closing) return {I::manual_close};
    if (state == State::service) {
        const auto& v = plan_.work.front();
        if (!v.pickup && script_ == Script::missing_exit) return {};
        return {I::none, v.pickup ? v.weight_kg / cfg_.kg_per_g : 0.0};
    }
    return {};
}

RecordedEvent MockCar::fact(EventKind kind) const {
    const auto& v = plan_.work.front();
    return {kind, seconds(acquired()), seconds(now_), 0, v.trip, v.request.request_id, spec_.id,
            kind == EventKind::motion_started ? resting_ : target(v)};
}

void MockCar::confirm(const Transition& t, const mock::Step& step, std::vector<RecordedEvent>& facts) {
    // This in-process adapter publishes exactly one immutable sample per tick.
    if (consumed_ && t.time_ms == *consumed_) {
        ++report_.duplicates;
        return;
    }
    consumed_ = t.time_ms;
    if (!work_) return;
    const auto& v = plan_.work.front();
    require(t.work && correlated(*work_, *t.work) && target(v) == work_->floor, "Visit mismatch");
    const auto& s = reading();
    if (t.before == State::starting && s.motion.value != Motion::rest)
        facts.push_back(fact(EventKind::motion_started));
    if (t.after == State::starting || t.after == State::moving || t.after == State::stopping) return;
    require(controller_.secured(), "Missing rest or retention");
    if (t.after == State::holding) {
        resting_ = target(v);
        facts.push_back(fact(EventKind::actual_stop));
        feed(Open{*work_});
        deadline_ = now_ + static_cast<Millis>(std::llround(spec_.door_open_s * 1000));
    } else if (t.before == State::opening && t.after == State::service) {
        require(now_ >= deadline_ && s.door.value == Door::open, "Missing open evidence");
        facts.push_back(fact(EventKind::doors_open));
        if (v.pickup && !canBoard(v.weight_kg)) {
            facts.push_back(fact(EventKind::pickup_failed));
            require(plan_.work.size() >= 2 && plan_.work[1].request.request_id == v.request.request_id &&
                    !plan_.work[1].pickup, "Missing paired destination");
            plan_.work.erase(plan_.work.begin()+1);
            ++plan_.revision;
            feed(ServiceRelease{*work_});
            deadline_ = now_ + static_cast<Millis>(std::llround(spec_.door_close_s * 1000));
            return;
        }
        require(v.pickup || onboard_ == v.request.request_id, "Destination passenger mismatch");
        entering_ = v.pickup;
        facts.push_back(fact(v.pickup ? EventKind::pickup : EventKind::destination_complete));
        deadline_ = due(v.service_s);
    } else if (t.after == State::service && now_ >= deadline_) {
        // PC transfer stimulus is bound to this head. Mass corroborates it but cannot identify a rider.
        require(step.grams && s.load_g.value == *step.grams && s.door.value == Door::open &&
                (v.pickup ? entering_ : onboard_ == v.request.request_id), "Missing correlated transfer");
        entering_ = false;
        onboard_ = v.pickup ? v.request.request_id : "";
        if (!v.pickup) ++exits_;
        facts.push_back(fact(v.pickup ? EventKind::boarding_complete : EventKind::physical_exit));
        feed(ServiceRelease{*work_});
        deadline_ = now_ + static_cast<Millis>(std::llround(spec_.door_close_s * 1000));
    } else if (t.after == State::ready) {
        require(t.before == State::closing && now_ >= deadline_ && s.door.value == Door::closed,
                "Missing closure evidence");
        facts.push_back(fact(EventKind::doors_closed));
        plan_.work.erase(plan_.work.begin());
        ++plan_.revision;
        work_.reset();
    }
}

std::vector<RecordedEvent> MockCar::tick() {
    const auto next_ms = boundary();
    devices_.advance(next_ms - now_);
    now_ = next_ms;
    feed(Tick{});
    const auto step = stimulus();
    const auto t = feed(devices_.sample(now_, step).value());
    std::vector<RecordedEvent> facts;
    confirm(t, step, facts);
    if (script_ == Script::duplicate && !facts.empty()) confirm(t, step, facts);
    return facts;
}

ElevatorState MockCar::observe(double now) const {
    const auto& s = reading();
    require(seconds(acquired()) <= now && now - seconds(acquired()) < seconds(cfg_.car.freshness_ms) &&
            now - seconds(s.heartbeat_ms) < seconds(cfg_.car.link_ms), "Unavailable mock capture");
    Floor floor = resting_;
    if (s.motion.value != Motion::rest) {
        const auto& first = cfg_.car.landings.front();
        const double pitch = cfg_.speed / spec_.max_speed_floors_per_s;
        const double x = static_cast<double>(first.floor) + (s.position_mm.value - first.height_mm) / pitch;
        const bool up = s.motion.value == Motion::up;
        // Never regress past the last confirmed landing because of the stop tolerance.
        const double pos = up ? std::max(x, static_cast<double>(resting_)) :
                                std::min(x, static_cast<double>(resting_));
        if (floors_.range) floor = static_cast<Floor>(up ? std::floor(pos) : std::ceil(pos));
        else if (up) floor = *std::prev(std::upper_bound(floors_.values.begin(), floors_.values.end(), pos));
        else floor = *std::lower_bound(floors_.values.begin(), floors_.values.end(), pos);
    }
    ElevatorState state{spec_.id, now, floor, {}, onboard_.empty() ? 0u : 1u, s.load_g.value * cfg_.kg_per_g};
    for (const auto& v : plan_.work) state.queue.push_back(target(v));
    return state;
}
ElevatorDisplay MockCar::display(double now, View& view) const {
    view.mock_id = spec_.id;
    view.state = controller_.state();
    view.fault = controller_.lastFault();
    view.faults = controller_.faultCount();
    view.work = controller_.incomplete();
    view.current = controller_.observation();
    view.last_valid = last_valid_;
    view.secured = controller_.secured();
    if (view.faults && !report_.controller.empty()) view.rejected = report_.controller.back().reading;
    for (auto i = report_.controller.rbegin(); i != report_.controller.rend(); ++i) {
        if (i->transition.action == Action::none) continue;
        view.last_action = i->transition.action;
        view.action_ms = i->transition.time_ms;
        break;
    }
    ElevatorDisplay car{};
    car.id = spec_.id;
    car.max_persons = spec_.max_persons;
    car.max_weight_kg = spec_.max_weight_kg;
    car.remaining_stops = plan_.work.size();
    for (const auto& v : plan_.work) car.stop_preview.push_back(target(v));
    if (view.current) {
        const auto state = observe(now);
        const auto& s = *view.current;
        const auto& origin = cfg_.car.landings.front();
        car.reported_floor = state.floor;
        car.physical = {static_cast<double>(origin.floor) +
                        (s.position_mm.value - origin.height_mm) * spec_.max_speed_floors_per_s / cfg_.speed,
                        s.motion.value != Motion::rest ? PhysicalPhase::moving :
                        s.door.value == Door::open ? PhysicalPhase::service_begin : PhysicalPhase::idle,
                        static_cast<std::size_t>(*state.persons), *state.load_kg, entering_};
    }
    return car;
}
} // namespace smartelevator::hybrid::detail
