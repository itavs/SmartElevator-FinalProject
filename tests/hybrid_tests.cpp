#include "smartelevator/config.hpp"
#include "smartelevator/hybrid_run.hpp"
#include "smartelevator/request_csv.hpp"
#include "smartelevator/hybrid_view.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>

using namespace smartelevator;
using namespace smartelevator::hybrid;
namespace {
constexpr auto etd = AllocationPolicy::estimated_destination;
constexpr auto nearest = AllocationPolicy::nearest_source;
using K = EventKind;
using Rows = std::vector<Request>;
using Profile = physical::mock::Config;
int checks = 0;
void check(bool ok, const char* label) {
    if (!ok) throw std::runtime_error(label);
    ++checks;
}
Report execute(const SimulationConfig& c, const Profile& m, const Rows& rows,
               AllocationPolicy policy = etd, Script script = Script::normal) {
    auto result = run(c,m,rows,policy,script);
    if (auto* err = std::get_if<Error>(&result)) throw std::runtime_error(err->message);
    return std::get<Report>(std::move(result));
}
double when(const Report& r, const std::string& id, K kind) {
    for (const auto& f : r.journal.records())
        if (f.attempt_id == id && f.kind == kind) return f.occurred_s;
    throw std::runtime_error("Missing event for " + id);
}
bool close(double a, double b) { return std::abs(a-b) < 1e-9; }

void verifyTrips(const Report& r, const Rows& rows) {
    check(r.complete && r.evaluation.completed == rows.size() && r.registry.trips().size() == rows.size(),
          "Incomplete cohort");
    double total = 0;
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const auto& trip = r.registry.trips()[i];
        const auto& original = rows[i];
        check(trip.original.request_id == original.request_id && trip.original.time_ms == original.time_ms &&
              trip.destination_s && trip.exit_s && *trip.exit_s >= *trip.destination_s, "Original or clocks lost");
        std::vector<K> sequence;
        for (const auto& f : r.journal.records()) {
            if (f.trip != i || !f.physical_id || f.kind == K::motion_started) continue;
            const auto& a = r.registry.attempts().at(f.attempt_id);
            if (a.stage == AttemptStage::failed) continue;
            check(a.elevator == f.elevator_id && f.floor == (sequence.size() < 5 ? original.src : original.dst),
                  "Wrong car or landing");
            if (f.kind == K::destination_complete)
                check(f.occurred_s == *trip.destination_s && f.observed_s == f.occurred_s, "Destination clock");
            sequence.push_back(f.kind);
        }
        check(sequence == std::vector<K>{K::actual_stop,K::doors_open,K::pickup,K::boarding_complete,
              K::doors_closed,K::actual_stop,K::doors_open,K::destination_complete,K::physical_exit,
              K::doors_closed}, "Service ordering or duplicate passenger credit");
        total += *trip.destination_s - static_cast<double>(original.time_ms)/1000;
    }
    check(r.evaluation.total_s && close(*r.evaluation.total_s,total), "Independent objective");
}

void fleet(const SimulationConfig& c, const Profile& m, const Rows& rows, AllocationPolicy policy) {
    const auto r = execute(c,m,rows,policy);
    verifyTrips(r,rows);
    check(close(*r.evaluation.total_s,55.235) && close(r.end_s,36.07), "Fixture timing");
    const auto& a = r.registry.attempts();
    check(a.at("A").elevator == m.elevator && a.at("B").elevator == "Pine" &&
          a.at("C").elevator == "Cedar" && a.at("D").elevator == "Pine" &&
          a.at("E").elevator == m.elevator, "Natural fleet participation");
    check(when(r,"A",K::motion_started) < when(r,"D",K::request_released) &&
          when(r,"B",K::motion_started) < when(r,"D",K::request_released) &&
          when(r,"B",K::physical_exit) < when(r,"A",K::destination_complete), "Concurrent execution");
    check(r.captures.size() == 11, "Initial and paired batches");
    for (std::size_t i=0; i<rows.size(); ++i) {
        const auto& before = r.captures[2*i+1];
        const auto& after = r.captures[2*i+2];
        const auto& row = rows[i];
        check(before.attempt == row.request_id && after.attempt == before.attempt &&
              !before.post_plan && after.post_plan, "Canonical release order");
        for (const auto* batch : {&before,&after}) {
            check(batch->states.size() == 3 && batch->acquired_ms <= row.time_ms &&
                  row.time_ms - batch->acquired_ms < m.period, "Coherent time");
            for (std::size_t j=0;j<3;++j) {
                const auto& state = batch->states[j];
                check(state.elevator_id == c.building.elevators[j].id &&
                      state.time_s == static_cast<double>(row.time_ms)/1000, "Batch identity");
                if (batch->post_plan) {
                    const auto& prior = before.states[j];
                    check(state.floor == prior.floor && state.load_kg == prior.load_kg &&
                          state.persons == prior.persons && batch->acquired_ms == before.acquired_ms,
                          "Plan acceptance cannot advance motion or transfer passengers");
                    auto queue = before.states[j].queue;
                    if (a.at(row.request_id).elevator == state.elevator_id)
                        queue.insert(queue.end(), {row.src,row.dst});
                    check(state.queue == queue, "Post-plan queue");
                }
            }
        }
    }
    check(r.captures[7].acquired_ms == 1000 && r.captures[7].states[0].persons == 1 &&
          r.captures[7].states[0].load_kg == 70, "Mid-flight mass and acquisition");
    std::vector<Floor> held;
    for (const auto& entry : r.controller) {
        const auto& t = entry.transition;
        if (!t.work) continue;
        const auto& w = *t.work;
        check(w.context.boot == 1 && w.context.session == 1 && w.context.profile == m.car.revision &&
              w.revision > 0 && w.operation == w.visit && t.time_ms < w.expires_ms &&
              entry.attempt == (w.visit <= 2 ? "A" : "E"), "Controller correlation");
        if (t.after == physical::State::holding) {
            check(entry.reading && entry.reading->held.value && entry.reading->motion.value == physical::Motion::rest &&
                  w.visit == held.size()+1, "Rest evidence");
            held.push_back(w.floor);
        }
        if (t.after == physical::State::service)
            check(entry.reading && entry.reading->door.value == physical::Door::open, "Door confirmation");
    }
    check(held == std::vector<Floor>{0,2,2,3}, "Repeated floor and no pass-through stop");
    const auto repeat = execute(c,m,rows,policy);
    check(describe(r,c,m,policy,true) == describe(repeat,c,m,policy,true), "Complete replay");
    const auto prefix = execute(c,m,Rows(rows.begin(),rows.begin()+3),policy);
    for (const auto& pair : prefix.registry.attempts())
        check(pair.second.elevator == a.at(pair.first).elevator, "Unreleased suffix changed prefix");
}

void interrupts(const SimulationConfig& c, const Profile& m, const Rows& rows) {
    using R = physical::Reason;
    for (auto script : {Script::missing,Script::stale,Script::link_loss,Script::emergency,Script::contradictory}) {
        const auto r = execute(c,m,rows,etd,script);
        const auto reason = script == Script::emergency ? R::emergency :
                            script == Script::link_loss ? R::link : R::position;
        if (script == Script::contradictory)
            check(r.controller.back().reading && r.controller.back().reading->position_mm.quality ==
                  physical::Quality::contradictory, "Retain contradictory source quality");
        check(!r.complete && r.fault == reason && !r.evaluation.total_s && r.evaluation.completed == 0 &&
              r.evaluation.originals == 5 && r.journal.records().back().kind == K::run_incomplete,
              "Fault containment");
        check(r.registry.attempts().size() == 3 && r.registry.attempts().at("A").stage == AttemptStage::onboard &&
              r.mock_plan.work.size() == 1 && r.controller.back().transition.work &&
              r.controller.back().transition.work->visit == 2 &&
              r.controller.back().transition.action == physical::Action::stop_and_inhibit, "Retained work");
        const auto diagnostic = describe(r,c,m,etd,true);
        check(diagnostic.find("unreleased=2 released_unfinished=3") != std::string::npos &&
              diagnostic.find("J_s=") == std::string::npos && r.controller.back().transition.after == physical::State::fault,
              "Interrupted cohort classification");
        check(close(r.end_s,script == Script::link_loss ? 0.52 : 0.43), "Watchdog boundary");
        check(describe(r,c,m,etd,true) == describe(execute(c,m,rows,etd,script),c,m,etd,true), "Fault replay");
    }
    auto odd = m;
    odd.car.link_ms = 97;
    const auto boundary = execute(c,odd,rows,etd,Script::link_loss);
    check(boundary.fault == R::link && close(boundary.end_s,0.517), "Off-grid watchdog");
    const auto tied = execute(c,m,{{"A",0,0,2},{"B",430,1,0}},etd,Script::emergency);
    check(tied.fault == R::emergency && tied.registry.attempts().count("B") == 0, "Inhibit before release");
    const auto duplicated = execute(c,m,rows,etd,Script::duplicate);
    verifyTrips(duplicated,rows);
    check(duplicated.duplicates > 0 && close(*duplicated.evaluation.total_s,55.235), "Duplicate confirmation");
    const auto stalled = execute(c,m,{rows.front()},etd,Script::missing_exit);
    check(!stalled.complete && stalled.evaluation.completed == 1 && !stalled.evaluation.total_s &&
          !stalled.registry.trips().front().exit_s && !stalled.mock_plan.work.empty(), "No implicit exit");
}

void capacity(SimulationConfig c, const Profile& m) {
    auto& cars = c.building.elevators;
    cars[0].max_weight_kg = 60;
    cars[1].initial_floor = 0;
    const Rows rows{{"Retry1",125,0,2}};
    const auto r = execute(c,m,rows);
    verifyTrips(r,rows);
    const auto& attempts = r.registry.attempts();
    check(attempts.size() == 2 && attempts.at("Retry1").stage == AttemptStage::failed &&
          attempts.at("Retry1").elevator == m.elevator && attempts.at("Retry2").elevator == "Pine" &&
          attempts.at("Retry2").trip == 0 && attempts.at("Retry2").request.time_s == when(r,"Retry1",K::pickup_failed),
          "Failed head, reserved ID and successful retry");
    const auto limited = execute(c,m,rows,nearest);
    check(!limited.complete && !limited.evaluation.total_s && limited.registry.attempts().size() == 3 &&
          limited.registry.attempts().at("Retry3").stage == AttemptStage::pending, "Spent capacity tokens");
    cars[0].max_weight_kg = 200;
    cars[1].max_weight_kg = 60;
    cars[1].id = "Alpha";
    const auto reverse = execute(c,m,rows);
    verifyTrips(reverse,rows);
    check(reverse.registry.attempts().at("Retry1").elevator == "Alpha" &&
          reverse.registry.attempts().at("Retry2").elevator == m.elevator, "Virtual refusal to mock retry");
    cars[1].initial_floor = 1;
    cars[1].max_weight_kg = 200;
    const auto occupied = execute(c,m,{{"A",0,0,2},{"B",10700,1,0},{"C",10880,1,0}});
    check(occupied.complete && occupied.captures.at(3).states[0].persons == 1 && occupied.captures.at(5).states[0].persons == 0,
          "Capacity released only after exit");
}

void rounding(SimulationConfig c, const Profile& m) {
    const Rows rows{{"A",0,0,2}};
    for (double duration : {0.07, std::nextafter(0.07, 1.0)}) {
        c.building.elevators.front().boarding_time_s = {duration,0,0};
        const auto r = execute(c,m,rows);
        check(r.complete && when(r,"A",K::boarding_complete) == (duration == 0.07 ? 0.18 : 0.19),
              "Grid rounding at and immediately above seven ticks");
    }
}

void limits(SimulationConfig c, const Profile& m) {
    const auto late = execute(c,m,{{"Late",3599990,0,2}});
    check(!late.complete && !late.evaluation.total_s && late.end_s == 3600 &&
          late.fault == physical::Reason::expired && late.mock_plan.work.size() == 2 &&
          !late.registry.trips().front().destination_s, "Exclusive expiry with active work");
    check(std::holds_alternative<Error>(run(c,m,{{"Late",3600000,0,2}},etd)), "Late original admitted");

    // The 257th attempt is a retry created during a virtual pickup between mock ticks.
    c.building.elevators[1].max_weight_kg = 60;
    c.building.elevators[1].door_open_s = 0.105;
    Rows burst{{"A",0,0,2}};
    for (int i=100; i<355; ++i) burst.push_back({"B"+std::to_string(i),0,1,0});
    const auto r = execute(c,m,burst,nearest);
    check(!r.complete && !r.evaluation.total_s && r.registry.attempts().size() == 256 &&
          r.captures.size() == 513 && r.registry.attempts().at("B100").stage == AttemptStage::failed &&
          r.reason.find("attempt resource") != std::string::npos, "Attempt limit lost accepted work");
    const auto& last = r.controller.back();
    check(r.end_s == 0.105 && last.transition.time_ms == 105 && !last.reading &&
          last.transition.action == physical::Action::stop_and_inhibit && last.transition.work &&
          r.mock_plan.work.size() == 2 && r.journal.records().back().kind == K::run_incomplete,
          "Off-grid interruption must not claim confirmed rest");
    burst.push_back({"B355",0,1,0});
    check(std::holds_alternative<Error>(run(c,m,burst,etd)), "Excess original admission");
}

void profiles(SimulationConfig c, Profile m) {
    for (int i=0;i<9;++i) {
        auto bad = m;
        auto input = c;
        auto& e = input.building.elevators.front();
        switch (i) {
        case 0: bad.elevator = "Unknown"; break;
        case 1: bad.car.start = 1; break;
        case 2: bad.car.landings[1].height_mm += 5; break;
        case 3: bad.kg_per_g = 0.5; break;
        case 4: e.door_close_s = 0.105; break;
        case 5: e.acceleration_floors_per_s2 = 0.6; break;
        case 6: e.max_speed_floors_per_s = 1; break;
        case 7: e.floors.max = 2; break;
        case 8: input.building.elevators.pop_back(); break;
        }
        check(std::holds_alternative<Error>(run(input,bad,{},etd)), "Invalid profile admitted");
    }
    m.car.landings = {{-1,0},{0,100},{2,300}};
    m.elevator = "Lift";
    ++m.car.revision;
    c.building.floors = {false,0,0,{-1,0,2}};
    for (auto& e : c.building.elevators) e.floors = c.building.floors;
    c.building.elevators[0].id = m.elevator;
    c.building.elevators[1].initial_floor = -1;
    c.building.elevators[2].initial_floor = 2;
    std::swap(c.building.elevators[0],c.building.elevators[1]);
    const Rows rows{{"Alternate",0,0,-1}};
    const auto alt = execute(c,m,rows);
    verifyTrips(alt,rows);
    check(alt.registry.attempts().at("Alternate").elevator == m.elevator && !alt.controller.empty(),
          "Alternate layout and identity");
}
struct Probe final : Observer {
    unsigned stride, boundaries = 0, frames = 0, terminals = 0;
    explicit Probe(unsigned n) : stride(n) {}
    bool wantsFrame(double) override { return boundaries++ % stride == 0; }
    bool proceed(double) override { return true; }
    void publish(View v) override {
        if (v.fleet.terminal) ++terminals;
        else ++frames;
    }
};

void replay(const SimulationConfig& c, const Profile& m, const Rows& rows) {
    for (auto policy : {etd,nearest}) {
        for (auto script : {Script::normal,Script::emergency,Script::invalid_position,Script::duplicate}) {
            const auto base = execute(c,m,rows,policy,script);
            if (script == Script::invalid_position)
                check(!base.complete && base.fault == physical::Reason::position &&
                      !base.evaluation.total_s, "Invalid observation failed open");
            for (unsigned stride : {1u,37u}) {
                Probe observer(stride);
                auto result = run(c,m,rows,policy,script,70,&observer);
                const auto& r = std::get<Report>(result);
                check(observer.terminals == 1 && observer.frames > 0 &&
                      observer.frames == (observer.boundaries+stride-1)/stride, "Frame delivery");
                check(describe(base,c,m,policy,true) == describe(r,c,m,policy,true) &&
                      base.evaluation.total_s == r.evaluation.total_s &&
                      base.registry.trips().size() == r.registry.trips().size() &&
                      base.controller.size() == r.controller.size(), "Observer changed history");
                for (std::size_t i=0; i<r.controller.size(); ++i) {
                    const auto& a = base.controller[i].transition;
                    const auto& b = r.controller[i].transition;
                    check(a.before == b.before && a.action == b.action && a.reason == b.reason &&
                          a.outcome == b.outcome && a.next == b.next, "Controller replay");
                }
                for (std::size_t i=0; i<r.registry.trips().size(); ++i) {
                    const auto& a = base.registry.trips()[i];
                    const auto& b = r.registry.trips()[i];
                    check(a.original.request_id == b.original.request_id && a.latent == b.latent &&
                          a.destination_s == b.destination_s && a.exit_s == b.exit_s &&
                          a.infeasible == b.infeasible, "Passenger replay");
                }
            }
        }
    }
}

void futureDemand(const SimulationConfig& c, const Profile& m, Rows rows) {
    auto changed = rows;
    changed.back() = {"Later",31000,3,0};
    for (auto policy : {etd,nearest}) {
        const auto original = execute(c,m,rows,policy);
        const auto variant = execute(c,m,changed,policy);
        auto prefix = [](const Report& r) {
            std::vector<RecordedEvent> events;
            for (const auto& f : r.journal.records()) if (f.observed_s < 30) events.push_back(f);
            return events;
        };
        const auto a = prefix(original), b = prefix(variant);
        check(!a.empty() && a.size() == b.size(), "Future demand changed prefix length");
        for (std::size_t i=0; i<a.size(); ++i)
            check(a[i].kind == b[i].kind && a[i].occurred_s == b[i].occurred_s &&
                  a[i].observed_s == b[i].observed_s && a[i].physical_id == b[i].physical_id &&
                  a[i].attempt_id == b[i].attempt_id && a[i].trip == b[i].trip &&
                  a[i].floor == b[i].floor && a[i].elevator_id == b[i].elevator_id,
                  "Unreleased suffix changed an earlier event");
    }
}

void variedMotion(SimulationConfig c, Profile m) {
    // A different synthetic pitch, motion pair and array position, with both door modes.
    for (auto& floor : m.car.landings) floor.height_mm *= 0.8;
    m.speed = 32;
    m.acceleration = 64;
    auto& cars = c.building.elevators;
    cars.front().max_speed_floors_per_s = 0.4;
    cars.front().acceleration_floors_per_s2 = 0.8;
    std::swap(cars.front(),cars.back());
    const Rows rows{{"Up",0,0,2},{"Down",20000,2,0}};
    for (bool actuated : {false,true}) {
        m.car.actuated_doors = actuated;
        if (actuated) {
            check(std::holds_alternative<Error>(run(c,m,rows,etd)), "Multi-tick actuator admitted");
            cars.back().door_open_s = cars.back().door_close_s = m.period / 1000.0;
        }
        const auto r = execute(c,m,rows);
        verifyTrips(r,rows);
        for (const auto& row : rows)
            check(r.registry.attempts().at(row.request_id).elevator == m.elevator, "Mock route not exercised");
    }
}
} // namespace
int main(int argc, char** argv) try {
    if (argc != 4) return 1;
    const auto cfg = std::get<SimulationConfig>(loadConfig(argv[1]));
    const auto profile = physical::mock::loadMock(argv[2]);
    const auto rows = std::get<Rows>(loadRequestCsv(argv[3],cfg,256));
    auto test = [](const char* name, auto body) {
        body();
        std::cout << "PASS " << name << '\n';
    };
    test("fleet_etd", [&]{ fleet(cfg,profile,rows,etd); });
    test("fleet_nearest", [&]{ fleet(cfg,profile,rows,nearest); });
    test("interrupts", [&]{ interrupts(cfg,profile,rows); });
    test("capacity", [&]{ capacity(cfg,profile); });
    test("profiles", [&]{ profiles(cfg,profile); });
    test("rounding", [&]{ rounding(cfg,profile); });
    test("limits", [&]{ limits(cfg,profile); });
    test("observer_replay", [&]{ replay(cfg,profile,rows); });
    test("future_demand", [&]{ futureDemand(cfg,profile,rows); });
    test("varied_motion", [&]{ variedMotion(cfg,profile); });
    std::cout << checks << " hybrid checks passed\n";
    return 0;
} catch (const std::exception& e) {
    std::cerr << "Failure after " << checks << " checks: " << e.what() << '\n';
    return 1;
}
