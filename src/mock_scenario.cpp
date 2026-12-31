#include "smartelevator/mock_hardware.hpp"
#include <algorithm>
#include <iomanip>
#include <locale>
#include <sstream>
#include <stdexcept>

namespace smartelevator::physical::mock {
namespace {
constexpr std::size_t record_limit = 16384;
constexpr const char* states[] = {"inhibited","ready","starting","moving","stopping","holding",
                                  "opening","service","closing","fault"};
constexpr const char* actions[] = {"none","inhibit","up","down","stop_and_hold","open","close","stop_and_inhibit"};
constexpr const char* outcomes[] = {"accepted","rejected","replay","tripped"};
constexpr const char* reasons[] = {"none","configuration","unexpected","unauthorized","expired","conflict","order",
    "exhausted","clock","position","motion","load","door","limit","emergency","protection","hold","link",
    "encoder","disagreement","restart","interruption"};
constexpr const char* events[] = {"clock.tick","devices.frame","script.enable","script.visit","script.open",
                                  "script.release","script.restart","script.interrupt"};
constexpr const char* qualities[] = {"valid","missing","invalid","stale","contradictory","na"};
constexpr const char* injections[] = {"none","manual_open","manual_close","unexpected_open","missing","stale",
    "invalid_range","conflict","upper","lower","no_link_progress","emergency","reverse","lost_hold",
    "no_frame","protection_loss","encoder_fault","contradictory","stuck_door"};

void identity(std::ostream& out, const Visit& v) {
    out << " work=" << v.context.boot << '/' << v.context.session << '/' << v.context.profile
        << '/' << v.operation << '/' << v.visit << '/' << v.revision
        << " floor=" << v.floor << " expires=" << v.expires_ms;
}
} // namespace

Runner::Runner(const Config& c) : config_(c), controller_(c.car, 1), devices_(c) {
    if (!c.period || c.period > 60000) throw std::invalid_argument("Invalid synthetic interval");
}

Transition Runner::feed(const Event& event, Injection injection) {
    if (records_.size() >= record_limit) throw std::length_error("Mock history exhausted");
    auto result = controller_.process(now_, event);
    records_.push_back({devices_.raw(), event, result, injection, controller_.incomplete()});
    devices_.apply(result);
    return result;
}

Transition Runner::command(const Event& event) {
    if (std::holds_alternative<Observation>(event) || std::holds_alternative<Tick>(event))
        throw std::invalid_argument("Use the synthetic acquisition clock");
    return feed(event, Injection::none);
}

Transition Runner::step(Step stimulus) {
    if (records_.size() > record_limit - 2) throw std::length_error("Mock step exceeds history budget");
    Millis elapsed = config_.period;
    // Stop at any earlier deadline, even when it falls between sample boundaries.
    if (controller_.state() != State::fault && controller_.state() != State::inhibited) {
        const auto& s = controller_.observation().value();
        elapsed = std::min(elapsed, config_.car.freshness_ms - (now_ - s.acquired_ms));
        elapsed = std::min(elapsed, config_.car.link_ms - (now_ - s.heartbeat_ms));
        if (controller_.incomplete())
            elapsed = std::min(elapsed, controller_.incomplete()->expires_ms - now_);
    }
    devices_.advance(elapsed);
    now_ += elapsed;
    const auto tick = feed(Tick{}, stimulus.injection);
    if (tick.outcome == Outcome::tripped) return tick;
    const auto frame = devices_.sample(now_, stimulus);
    return frame ? feed(*frame, stimulus.injection) : tick;
}

std::string Runner::trace() const {
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << std::setprecision(17) << "synthetic profile=" << config_.name << " revision=" << config_.car.revision
        << " period_ms=" << config_.period << '\n';
    for (const auto& row : records_) {
        const auto& r = row.transition;
        const auto& e = row.event;
        out << r.time_ms << "ms " << events[e.index()] << " " << states[int(r.before)] << "->"
            << states[int(r.after)] << " action=" << actions[int(r.action)] << " " << outcomes[int(r.outcome)]
            << " reason=" << reasons[int(r.reason)] << " input=" << injections[int(row.injection)]
            << " pending=" << (row.outstanding ? row.outstanding->operation : 0)
            << " raw=" << row.raw.mm << ',' << row.raw.grams << ',' << int(row.raw.motion)
            << ',' << row.raw.held << ',' << int(row.raw.door) << ',' << row.raw.speed;
        if (const auto* v = std::get_if<Visit>(&e)) identity(out, *v);
        else if (const auto* vOpen = std::get_if<Open>(&e)) identity(out, vOpen->work);
        else if (const auto* vRelease = std::get_if<ServiceRelease>(&e)) identity(out, vRelease->work);
        else if (r.work) identity(out, *r.work);
        if (auto boot = std::get_if<Restart>(&e)) out << " boot=" << boot->boot;
        if (auto arm = std::get_if<Enable>(&e))
            out << " context=" << arm->context.boot << '/' << arm->context.session << '/' << arm->context.profile
                << " supervisor=" << arm->supervisor << " reconciled=" << arm->reconciled;
        if (auto s = std::get_if<Observation>(&e)) {
            out << " acquired=" << s->acquired_ms << " heartbeat=" << s->heartbeat_ms;
            auto field = [&](const char* name, auto reading) {
                out << ' ' << name << '=' << +reading.value << '/' << qualities[int(reading.quality)];
            };
            field("mm", s->position_mm);
            field("g", s->load_g);
            out << " motion=" << int(s->motion.value) << '/' << qualities[int(s->motion.quality)]
                << " door=" << int(s->door.value) << '/' << qualities[int(s->door.quality)];
            field("held", s->held);
            field("upper", s->upper);
            field("lower", s->lower);
            field("emergency", s->emergency);
            field("protection", s->protected_drive);
            field("link", s->link);
            field("encoder", s->encoder_consistent);
        }
        out << '\n';
    }
    out << "final_state=" << states[int(controller_.state())]
        << " pending=" << (controller_.incomplete() ? controller_.incomplete()->operation : 0)
        << " faults=" << controller_.faultCount() << " last_fault=" << reasons[int(controller_.lastFault())]
        << " disposition=" << (controller_.incomplete() || controller_.state() == State::fault
                                ? "incomplete" : "no_pending_work") << '\n';
    return out.str();
}

std::string demonstrate(const Config& c, bool emergency) {
    Runner run(c);
    const Context context{1, 1, c.car.revision};
    const auto& floors = c.car.landings;
    if (floors.size() < 2) throw std::invalid_argument("Travel demo needs two served floors");
    const auto target = floors.back().height_mm - run.plant().mm >= run.plant().mm - floors.front().height_mm
                        ? floors.back().floor : floors.front().floor;
    const Visit work{context, 1, 1, 1, target, record_limit * c.period};
    auto expect = [](const Transition& r, State state) {
        if (r.outcome != Outcome::accepted || r.after != state)
            throw std::runtime_error("Incomplete mock demonstration");
    };
    expect(run.step(), State::inhibited);
    expect(run.command(Enable{context,true,true}), State::ready);
    expect(run.command(work), State::starting);
    expect(run.step(), State::moving);
    if (emergency) {
        const auto r = run.step({Injection::emergency});
        if (r.reason != Reason::emergency || r.after != State::fault ||
            r.action != Action::stop_and_inhibit || !run.controller().incomplete())
            throw std::runtime_error("Missing emergency containment");
        return "scenario=emergency\n" + run.trace() + "result=incomplete fault=emergency\n";
    }
    while (run.controller().state() == State::moving) run.step();
    if (run.controller().state() != State::stopping) throw std::runtime_error("Missing stop");
    expect(run.step(), State::holding);
    expect(run.command(Open{work}), State::opening);
    expect(run.step({c.car.actuated_doors ? Injection::none : Injection::manual_open}), State::service);
    expect(run.step({Injection::none, c.car.maximum_g / 2}), State::service);
    expect(run.command(ServiceRelease{work}), State::closing);
    expect(run.step({c.car.actuated_doors ? Injection::none : Injection::manual_close}), State::ready);
    return "scenario=normal\n" + run.trace() + "result=visit_closed\n";
}
} // namespace smartelevator::physical::mock
