#include "smartelevator/physical_controller.hpp"

#include <iostream>
#include <limits>
#include <stdexcept>
#include <tuple>

using namespace smartelevator::physical;
namespace {
void check(bool ok, const char* what) {
    if (!ok) throw std::runtime_error(what);
}

// Synthetic inputs only. No model calibration or physical qualification.
Profile profile() {
    return {7, {{-1, -40}, {0, 0}, {4, 150}}, 0, -60, 200, 2, 100, 20, 10, false, true};
}
constexpr Context session{1, 1, 7};
constexpr Visit first{session, 1, 1, 1, 4, 100};
Observation sample(Millis t, double position = 0, Motion motion = Motion::rest, Door door = Door::closed) {
    Observation s{};
    s.acquired_ms = s.heartbeat_ms = t;
    s.position_mm = {Quality::valid, position};
    s.load_g = {Quality::valid, 20};
    s.motion = {Quality::valid, motion};
    s.door = {Quality::valid, door};
    s.upper = s.lower = s.emergency = {Quality::valid, false};
    s.protected_drive = s.link = {Quality::valid, true};
    s.held = {Quality::valid, motion == Motion::rest};
    s.encoder_consistent = {Quality::not_applicable, false};
    return s;
}
void rejected(Transition r, Reason why) {
    check(r.outcome == Outcome::rejected && r.reason == why && r.action == Action::none &&
          r.before == r.after, "rejection must not act");
}
void replay(Transition r) {
    check(r.outcome == Outcome::replay && r.action == Action::none && r.before == r.after,
          "replay emitted an action");
}
void tripped(Controller& c, Transition r, Reason why) {
    check(r.outcome == Outcome::tripped && r.reason == why && r.after == State::fault &&
          r.action == Action::stop_and_inhibit && r.next == Need::recovery, "missing fault containment");
    check(!c.secured() && c.lastFault() == why && c.faultCount() > 0, "false holding or lost fault");
}
void ready(Controller& c, Observation s = sample(1)) {
    check(c.process(1, s).action == Action::inhibit, "observations cannot arm");
    auto r = c.process(1, Enable{session, true, true});
    check(r.after == State::ready && r.action == Action::none && r.next == Need::visit && c.secured(),
          "explicit readiness failed");
}
void moving(Controller& c) {
    ready(c);
    auto r = c.process(2, first);
    check(r.action == Action::up && r.next == Need::motion && r.after == State::starting,
          "command mistaken for observed travel");
    r = c.process(3, sample(3, 20, Motion::up));
    check(r.after == State::moving && r.next == Need::target && r.work && r.work->operation == 1,
          "movement evidence missing");
}
void held(Controller& c) {
    moving(c);
    auto r = c.process(4, sample(4, 149, Motion::up));
    check(r.action == Action::stop_and_hold && r.next == Need::rest_and_hold && !c.secured(),
          "zone entered without a stop request");
    rejected(c.process(4, Open{first}), Reason::unexpected);
    r = c.process(5, sample(5, 150));
    check(r.after == State::holding && r.next == Need::open_authority && c.secured(), "unverified arrival");
}
void startup() {
    Controller c(profile(), 1);
    check(c.process(0, Tick{}).action == Action::inhibit && !c.secured(), "unsafe startup");
    rejected(c.process(0, first), Reason::unauthorized);
    rejected(c.process(0, Enable{session, true, true}), Reason::hold);
    ready(c);
    rejected(c.process(1, Enable{session, true, true}), Reason::unexpected);
    auto p = profile();
    p.landings[1].height_mm = -39;
    Controller invalid(p, 1);
    rejected(invalid.process(0, Tick{}), Reason::configuration);
}
void doorCycle(bool automatic) {
    auto p = profile();
    p.actuated_doors = automatic;
    Controller c(p, 1);
    held(c);
    rejected(c.process(5, ServiceRelease{first}), Reason::unexpected);
    auto r = c.process(5, Open{first});
    check(r.action == (automatic ? Action::open : Action::none) && r.next == Need::open_door,
          "door mode mismatch");
    replay(c.process(5, Open{first}));
    check(c.process(6, Tick{}).next == Need::open_door, "timer opened door");
    check(c.process(7, sample(7, 150, Motion::rest, Door::open)).next == Need::service_release,
          "opening did not wait for supervised service");
    auto wrong = first;
    ++wrong.visit;
    rejected(c.process(7, ServiceRelease{wrong}), Reason::unauthorized);
    r = c.process(7, ServiceRelease{first});
    check(r.action == (automatic ? Action::close : Action::none) && r.next == Need::closed_door,
          "early door closure");
    replay(c.process(7, ServiceRelease{first}));
    const Visit next{session, 2, 2, 1, -1, 100};
    rejected(c.process(7, next), Reason::unexpected);
    r = c.process(8, sample(8, 150));
    check(r.after == State::ready && r.work && r.work->visit == 1 && !c.incomplete(), "lost visit closure");
    replay(c.process(8, first));
    replay(c.process(8, ServiceRelease{first}));
    check(c.process(9, next).action == Action::down, "downward order missing");
    check(c.process(10, sample(10, 30, Motion::down)).next == Need::target, "down travel");
    check(c.process(11, sample(11, -40, Motion::down)).action == Action::stop_and_hold, "down stop");
    check(c.process(12, sample(12, -40)).next == Need::open_authority && c.secured(), "down hold");
}
void departure() {
    Controller c(profile(), 1);
    rejected(c.process(1, sample(1, 0, Motion::rest, Door::open)), Reason::door);
    rejected(c.process(1, Enable{session, true, true}), Reason::hold);
    rejected(c.process(1, first), Reason::unauthorized);
    Controller d(profile(), 1);
    ready(d);
    tripped(d, d.process(2, sample(2, 0, Motion::rest, Door::open)), Reason::door);
    rejected(d.process(2, first), Reason::unauthorized);
}
void identity() {
    Controller c(profile(), 1);
    ready(c);
    auto bad = first;
    bad.expires_ms = 2;
    rejected(c.process(2, bad), Reason::expired);
    bad = first;
    bad.context.session = 99;
    rejected(c.process(2, bad), Reason::unauthorized);
    bad = first;
    bad.floor = 77;
    rejected(c.process(2, bad), Reason::unauthorized);
    bad = first;
    bad.operation = 2;
    rejected(c.process(2, bad), Reason::order);
    bad = first;
    bad.revision = 0;
    rejected(c.process(2, bad), Reason::order);
    check(c.process(2, first).action == Action::up, "valid visit rejected");
    replay(c.process(2, first));
    bad = first;
    bad.floor = -1;
    rejected(c.process(2, bad), Reason::conflict);
    check(c.incomplete()->floor == 4, "conflict changed target");
}
void arrival() {
    Controller c(profile(), 1);
    ready(c);
    c.process(2, first);
    check(c.process(4, Tick{}).next == Need::motion, "elapsed time counted as arrival");
    tripped(c, c.process(5, sample(5, 150)), Reason::motion);
    Controller d(profile(), 1);
    moving(d);
    d.process(4, sample(4, 150, Motion::up));
    auto s = sample(5, 150);
    s.held.value = false;
    check(d.process(5, s).next == Need::rest_and_hold && !d.secured(), "rest mistaken for holding");
    s.acquired_ms = 6;
    s.held.quality = Quality::missing;
    tripped(d, d.process(6, s), Reason::hold);
}
void watchdogs() {
    Controller c(profile(), 1);
    moving(c);
    tripped(c, c.process(13, Tick{}), Reason::link);
    check(c.incomplete() && c.incomplete()->visit == 1, "link loss lost outstanding visit");
    check(c.process(14, sample(14)).action == Action::inhibit, "reconnection armed drive");
    rejected(c.process(14, first), Reason::unauthorized);
    Context renewed{1, 2, 7};
    rejected(c.process(14, Enable{session, true, true}), Reason::unauthorized);
    rejected(c.process(14, Enable{renewed, false, true}), Reason::unauthorized);
    rejected(c.process(14, Enable{renewed, true, false}), Reason::unauthorized);
    auto r = c.process(14, Enable{renewed, true, true});
    check(r.after == State::ready && r.action == Action::none && c.lastFault() == Reason::link &&
          c.faultCount() == 1 && !c.incomplete(), "recovery lost history or started movement");
    rejected(c.process(14, first), Reason::unauthorized);
    auto fresh = first;
    fresh.context = renewed;
    check(c.process(15, fresh).action == Action::up, "fresh movement authority required");

    auto p = profile();
    p.freshness_ms = 5;
    Controller d(p, 1);
    moving(d);
    tripped(d, d.process(8, sample(8, 40, Motion::up)), Reason::position);
    Controller e(profile(), 1);
    ready(e);
    fresh = first;
    fresh.expires_ms = 4;
    e.process(2, fresh);
    tripped(e, e.process(4, Tick{}), Reason::expired);
}
void restart() {
    Controller c(profile(), 1);
    moving(c);
    tripped(c, c.process(4, Restart{2}), Reason::restart);
    check(c.incomplete() && c.incomplete()->context.boot == 1, "restart lost pending work");
    rejected(c.process(5, Enable{{2, 2, 7}, true, true}), Reason::hold);
    c.process(6, sample(6));
    rejected(c.process(6, Enable{{1, 2, 7}, true, true}), Reason::unauthorized);
    rejected(c.process(6, Enable{{2, 2, 9}, true, true}), Reason::unauthorized);
    check(c.process(6, Enable{{2, 2, 7}, true, true}).action == Action::none, "restart moved");
    rejected(c.process(6, first), Reason::unauthorized);
}
void layoutsAndHistory() {
    auto p = profile();
    p.landings = {{0, 0}, {4, 53}};
    Controller c(p, 1);
    ready(c);
    auto v = first;
    v.floor = 0;
    const auto original = v;
    for (Id i = 1; i <= 4; ++i) {
        v.operation = v.visit = v.revision = i;
        const auto t = i * 4;
        check(c.process(t, v).action == Action::stop_and_hold, "same-floor motion");
        check(c.process(t+1, sample(t+1)).next == Need::open_authority, "same-floor hold");
        c.process(t+1, Open{v});
        c.process(t+2, sample(t+2, 0, Motion::rest, Door::open));
        c.process(t+2, ServiceRelease{v});
        check(c.process(t+3, sample(t+3)).next == Need::visit, "visit not closed");
    }
    rejected(c.process(19, original), Reason::order);
    replay(c.process(19, v));
    ++v.operation;
    ++v.visit;
    --v.revision;
    rejected(c.process(19, v), Reason::order);
    ++v.revision;
    v.floor = 4;
    check(c.process(20, v).action == Action::up, "replacement layout");
    c.process(21, sample(21, 25, Motion::up));
    check(c.process(22, sample(22, 53, Motion::up)).action == Action::stop_and_hold, "wrong geometry");
}
void encoder() {
    auto p = profile();
    p.encoder_required = true;
    Controller c(p, 1);
    tripped(c, c.process(1, sample(1)), Reason::encoder);
    Controller d(p, 1);
    auto s = sample(1);
    s.encoder_consistent = {Quality::valid, true};
    ready(d, s);
    d.process(2, first);
    s = sample(3, 30, Motion::up);
    s.encoder_consistent = {Quality::valid, false};
    tripped(d, d.process(3, s), Reason::encoder);
}
auto trace() {
    Controller c(profile(), 1);
    std::vector<std::tuple<Millis,State,State,Action,Reason,Outcome,Need,Id>> records;
    const Event events[] = {sample(1), Enable{session,true,true}, first, first,
                            sample(5,30,Motion::up), sample(6,150,Motion::up), sample(7,150),
                            Open{first}, sample(9,150,Motion::rest,Door::open), Interrupt{}};
    Millis time = 0;
    for (const auto& event : events) {
        auto r = c.process(++time, event);
        records.emplace_back(r.time_ms,r.before,r.after,r.action,r.reason,r.outcome,r.next,
                             r.work ? r.work->operation : 0);
    }
    check(c.lastFault() == Reason::interruption && c.incomplete() && records.size() == 10,
          "incomplete replay fixture");
    return records;
}
void repeat() {
    const auto expected = trace();
    for (int i = 0; i < 100; ++i) check(trace() == expected, "non-deterministic transition stream");
}
void startupFault() {
    Controller c(profile(), 1);
    tripped(c, c.process(1, sample(1, 20, Motion::up)), Reason::motion);
    c.process(2, sample(2, 150));
    rejected(c.process(2, Enable{session, true, true}), Reason::position);
    check(c.state() == State::fault && !c.incomplete(), "startup fault bypassed start floor");
}
void drift() {
    Controller c(profile(), 1);
    moving(c);
    c.process(4, sample(4, 19, Motion::up));
    c.process(5, sample(5, 18, Motion::up));
    tripped(c, c.process(6, sample(6, 17, Motion::up)), Reason::motion);
}
void serviceGuards() {
    Controller c(profile(), 1);
    held(c);
    c.process(5, Open{first});
    c.process(6, sample(6, 150, Motion::rest, Door::open));
    tripped(c, c.process(7, sample(7, 150)), Reason::door);
    check(c.incomplete().has_value(), "early closure silently completed");
    Controller d(profile(), 1);
    held(d);
    auto s = sample(6, 150);
    s.held.value = false;
    tripped(d, d.process(6, s), Reason::hold);
}
void safetyPrecedence() {
    Controller start(profile(), 1);
    ready(start);
    start.process(2, first);
    auto target = sample(3, 150, Motion::up);
    target.upper.value = true;
    tripped(start, start.process(3, target), Reason::limit);

    Controller stop(profile(), 1);
    moving(stop);
    check(stop.process(4, sample(4, 150, Motion::up)).after == State::stopping, "stop setup");
    auto rest = sample(5, 150);
    rest.emergency.value = true;
    tripped(stop, stop.process(5, rest), Reason::emergency);
    check(stop.incomplete() && stop.incomplete()->visit == 1, "unsafe stop credited");

    Controller service(profile(), 1);
    held(service);
    service.process(5, Open{first});
    auto opened = sample(6, 150, Motion::rest, Door::open);
    opened.load_g.value = 101;
    tripped(service, service.process(6, opened), Reason::load);
    rejected(service.process(6, ServiceRelease{first}), Reason::unauthorized);
}
void lateStop() {
    auto p = profile();
    p.freshness_ms = 5;
    Controller c(p, 1);
    moving(c);
    check(c.process(4, sample(4, 150, Motion::up)).action == Action::stop_and_hold, "stop setup");
    check(c.process(8, Tick{}).next == Need::rest_and_hold, "absent evidence credited");
    tripped(c, c.process(9, sample(9, 150)), Reason::position);
    check(c.incomplete() && c.incomplete()->operation == 1, "late hold lost operation");
    rejected(c.process(9, Open{first}), Reason::unauthorized);
}
void numericBoundaries() {
    for (double value : {std::numeric_limits<double>::quiet_NaN(),
                         std::numeric_limits<double>::infinity()}) {
        auto invalid = [](const Profile& p) {
            Controller c(p, 1);
            rejected(c.process(1, sample(1)), Reason::configuration);
            rejected(c.process(1, first), Reason::configuration);
            check(c.state() == State::inhibited && !c.incomplete(), "invalid profile armed");
        };
        auto p = profile();
        p.landings.back().height_mm = value;
        invalid(p);
        for (auto field : {&Profile::minimum_mm, &Profile::maximum_mm,
                           &Profile::maximum_g, &Profile::tolerance_mm}) {
            p = profile();
            p.*field = value;
            invalid(p);
        }
        Controller c(profile(), 1);
        moving(c);
        tripped(c, c.process(4, sample(4, value, Motion::up)), Reason::position);
    }
}
void exhaustedIdentities() {
    constexpr Id maxId = std::numeric_limits<Id>::max();
    Controller c(profile(), maxId);
    c.process(1, sample(1));
    check(c.process(1, Enable{{maxId, maxId, 7}, true, true}).after == State::ready, "max context");
    auto order = first;
    order.context = {maxId, maxId, 7};
    order.operation = order.visit = maxId;
    rejected(c.process(2, order), Reason::order);
    order.operation = order.visit = 0;
    rejected(c.process(2, order), Reason::order);
    tripped(c, c.process(3, Restart{0}), Reason::unauthorized);
    c.process(4, sample(4));
    rejected(c.process(4, Enable{{maxId, 0, 7}, true, true}), Reason::unauthorized);
    rejected(c.process(4, Enable{{maxId, maxId, 7}, true, true}), Reason::unauthorized);
}
void timeIntegrity() {
    Controller c(profile(), 1);
    moving(c);
    tripped(c, c.process(4, sample(3, 20, Motion::up)), Reason::clock);
    Controller d(profile(), 1);
    moving(d);
    tripped(d, d.process(2, Tick{}), Reason::clock);
    Controller e(profile(), 1);
    moving(e);
    tripped(e, e.process(4, sample(5, 20, Motion::up)), Reason::clock);
}
} // namespace

int main() {
    int count = 0;
    const char* current = "";
    auto test = [&](const char* name, auto run) {
        current = name;
        run();
        ++count;
        std::cout << "PASS " << name << '\n';
    };
    auto unsafe = [&](const char* name, Reason reason, auto inject) {
        test(name, [&] {
            Controller c(profile(), 1);
            moving(c);
            auto s = sample(4, 40, Motion::up);
            inject(s);
            tripped(c, c.process(4, s), reason);
            check(c.incomplete() && c.incomplete()->operation == 1, "fault cleared work");
            rejected(c.process(5, first), Reason::unauthorized);
            rejected(c.process(5, Open{first}), Reason::unauthorized);
        });
    };
    try {
        test("inhibited startup, readiness and invalid configuration", startup);
        test("actuated doors, upward and downward visits", [] { doorCycle(true); });
        test("manual doors, supervised release and closure", [] { doorCycle(false); });
        test("open door departure", departure);
        test("identity, order, conflict and duplicate", identity);
        test("unexpected arrival and missing hold", arrival);
        test("independent watchdogs and deliberate recovery", watchdogs);
        test("restart invalidates authority", restart);
        test("two-floor layout and bounded replay window", layoutsAndHistory);
        test("required encoder unavailable or inconsistent", encoder);
        test("deterministic replay x100", repeat);
        test("startup fault cannot bypass initial position", startupFault);
        test("cumulative reverse movement", drift);
        test("early door closure and lost holding", serviceGuards);
        test("safety before motion, holding and service", safetyPrecedence);
        test("late stopping evidence at freshness deadline", lateStop);
        test("nonfinite configuration and position", numericBoundaries);
        test("identity exhaustion and invalid ordinals", exhaustedIdentities);
        test("repeated, regressing and future clocks", timeIntegrity);
        unsafe("open in motion", Reason::door, [](auto& s){ s.door.value = Door::open; });
        unsafe("unconfirmed door", Reason::door, [](auto& s){ s.door.quality = Quality::missing; });
        unsafe("missing position", Reason::position, [](auto& s){ s.position_mm.quality = Quality::missing; });
        unsafe("invalid position", Reason::position, [](auto& s){ s.position_mm.quality = Quality::invalid; });
        unsafe("stale position", Reason::position, [](auto& s){ s.position_mm.quality = Quality::stale; });
        unsafe("overshoot", Reason::position, [](auto& s){ s.position_mm.value = 155; });
        unsafe("overload", Reason::load, [](auto& s){ s.load_g.value = 101; });
        unsafe("unknown load", Reason::load, [](auto& s){ s.load_g.quality = Quality::missing; });
        unsafe("nonfinite load", Reason::load, [](auto& s){ s.load_g.value = std::numeric_limits<double>::quiet_NaN(); });
        unsafe("upper limit", Reason::limit, [](auto& s){ s.upper.value = true; });
        unsafe("lower limit", Reason::limit, [](auto& s){ s.lower.value = true; });
        unsafe("conflicting limits", Reason::disagreement, [](auto& s){ s.upper.value = s.lower.value = true; });
        unsafe("contradictory position", Reason::position, [](auto& s){ s.position_mm.quality = Quality::contradictory; });
        unsafe("emergency stop", Reason::emergency, [](auto& s){ s.emergency.value = true; });
        unsafe("link loss", Reason::link, [](auto& s){ s.link.value = false; });
        unsafe("loss of protection", Reason::protection, [](auto& s){ s.protected_drive.value = false; });
        unsafe("wrong direction", Reason::motion, [](auto& s){ s.motion.value = Motion::down; });
        unsafe("wrong displacement", Reason::motion, [](auto& s){ s.position_mm.value = 10; });
        unsafe("motion and hold", Reason::disagreement, [](auto& s){ s.held.value = true; });
        unsafe("missing rest evidence", Reason::motion, [](auto& s){ s.motion.quality = Quality::missing; });
    } catch (const std::exception& e) {
        std::cerr << "FAIL " << current << ": " << e.what() << '\n';
        return 1;
    }
    std::cout << count << " controller cases passed\n";
}
