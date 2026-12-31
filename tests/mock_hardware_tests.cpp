#include "smartelevator/mock_hardware.hpp"
#include "json.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <stdexcept>

using namespace smartelevator::physical;
using namespace smartelevator::physical::mock;
using Json = nlohmann::json;
namespace {
void check(bool ok, const char* why) {
    if (!ok) throw std::runtime_error(why);
}
void accepted(Transition r, State state, Action action = Action::none) {
    check(r.outcome == Outcome::accepted && r.after == state && r.action == action, "unexpected transition");
}
void rejected(Transition r) {
    check(r.outcome == Outcome::rejected && r.action == Action::none && r.before == r.after, "expected rejection");
}
void fault(const Runner& run, Transition r, Reason expected, bool pending = true) {
    check(r.outcome == Outcome::tripped && r.after == State::fault && r.action == Action::stop_and_inhibit &&
          r.reason == expected && run.controller().lastFault() == expected, "wrong fault reaction");
    check(run.controller().incomplete().has_value() == pending &&
          run.plant().motion == Motion::rest && !run.controller().secured(), "false confirmation");
}
Visit order(const Config& c, std::int64_t target, Id id = 1) {
    return {{1,1,c.car.revision},id,id,1,target,100000};
}
void enable(Runner& run, Visit v) {
    accepted(run.step(), State::inhibited, Action::inhibit);
    accepted(run.command(Enable{v.context,true,true}), State::ready);
}
void launch(Runner& run, Visit v) {
    enable(run, v);
    accepted(run.command(v), State::starting, Action::up);
    accepted(run.step(), State::moving);
    check(run.controller().observation()->motion.value == Motion::up && run.plant().mm > 0, "drive absent");
}
void approach(Runner& run, Visit v, Action direction) {
    const auto before = run.plant().mm;
    if (direction == Action::stop_and_hold) {
        accepted(run.command(v), State::stopping, direction);
        check(run.plant().mm == before, "same floor displaced");
        return;
    }
    accepted(run.command(v), State::starting, direction);
    check(run.plant().mm == before, "command moved instantly");
    accepted(run.step(), State::moving);
    check(direction == Action::up ? run.plant().mm > before : run.plant().mm < before, "wrong direction");
    while (run.controller().state() == State::moving) {
        const double previous = run.plant().mm;
        auto r = run.step();
        const auto& observed = run.controller().observation();
        check(observed && observed->position_mm.value == run.plant().mm &&
              (direction == Action::up ? run.plant().mm > previous : run.plant().mm < previous),
              "motion or observation mismatch");
        if (r.after != State::moving) accepted(r, State::stopping, Action::stop_and_hold);
    }
    check(!run.controller().secured() && run.plant().motion == Motion::rest, "premature stop proof");
}
void visit(Runner& run, const Config& c, Visit v, Action direction, double target, double grams) {
    approach(run, v, direction);
    const auto stopped = run.now();
    rejected(run.command(Open{v}));
    accepted(run.step(), State::holding);
    check(run.controller().secured() && run.controller().observation()->acquired_ms > stopped &&
          std::abs(run.plant().mm - target) <= c.car.tolerance_mm, "missing arrival evidence");
    const bool autoDoor = c.car.actuated_doors;
    accepted(run.command(Open{v}), State::opening, autoDoor ? Action::open : Action::none);
    check(run.plant().door == Door::closed, "command credited opening");
    auto duplicate = run.command(Open{v});
    check(duplicate.outcome == Outcome::replay && duplicate.action == Action::none, "duplicate actuator open");
    accepted(run.step({Injection::stuck_door}), State::opening);
    rejected(run.command(ServiceRelease{v}));
    accepted(run.step({autoDoor ? Injection::none : Injection::manual_open}), State::service);
    accepted(run.step({Injection::none, grams}), State::service);
    check(run.controller().observation()->load_g.value == grams && run.controller().incomplete(),
          "load credited as release");
    accepted(run.command(ServiceRelease{v}), State::closing, autoDoor ? Action::close : Action::none);
    duplicate = run.command(ServiceRelease{v});
    check(duplicate.outcome == Outcome::replay && duplicate.action == Action::none, "duplicate actuator close");
    check(run.plant().door == Door::open, "command credited closure");
    accepted(run.step({autoDoor ? Injection::none : Injection::manual_close}), State::ready);
    check(!run.controller().incomplete() && run.plant().door == Door::closed, "unfinished visit");
}
void invalid(const std::string& data) {
    try { (void)parseMock(data); }
    catch (const std::invalid_argument&) { return; }
    throw std::runtime_error("invalid mock input accepted");
}
void badProfiles(const Json& base, const char* path) {
    bool denied = false;
    try { (void)loadMock(path); }
    catch (const std::invalid_argument&) { denied = true; }
    check(denied, "template admitted");
    for (auto group = base.begin(); group != base.end(); ++group) {
        for (auto key = group->begin(); key != group->end(); ++key) {
            auto j = base;
            j[group.key()].erase(key.key());
            invalid(j.dump());
        }
    }
    auto reject = [&](const char* pathName, const Json& value) {
        auto j = base;
        j[Json::json_pointer(pathName)] = value;
        invalid(j.dump());
    };
    reject("/meta/version","1.1");
    reject("/meta/mode","physical");
    reject("/meta/origin","verified");
    reject("/meta/calibration","unverified");
    reject("/meta/capabilities/0","unsupported");
    reject("/geometry/floors/1/mm",1);
    reject("/geometry/floors/1/id",0);
    reject("/geometry/start",-99);
    reject("/geometry/maxMm",301);
    reject("/geometry/toleranceMm",0);
    reject("/drive/speedMmS",0);
    reject("/drive/accelMmS2",-1);
    reject("/sensors/distanceCalibration","inches");
    reject("/sensors/doorMode","actuated");
    reject("/sensors/maxAgeMs",10);
    reject("/safety/holdG",1);
    reject("/safety/retention",nullptr);
    reject("/execution/endpoint","tcp");
    reject("/execution/telemetryMs",100);
    reject("/execution/linkMs",10);
    invalid("{\"meta\":null," + base.dump().substr(1));
    invalid("{");
    auto malformed = base.dump();
    const auto start = malformed.find("\"speedMmS\":") + std::string("\"speedMmS\":").size();
    for (const char* token : {"NaN", "Infinity", "1e999", "-1e999"})
        invalid(malformed.substr(0, start) + token + malformed.substr(malformed.find_first_of(",}", start)));
    reject("/meta/capabilities/1","drive");
    reject("/geometry/floors/2/mm",100);
    reject("/execution/bindings","hardware");
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 3) return 2;
    int count = 0;
    const char* current = "load";
    try {
        std::ifstream input(argv[1]);
        Json base;
        input >> base;
        const auto c = loadMock(argv[1]);
        const Visit v = order(c, 1);
        auto test = [&](const char* name, auto body) {
            current = name;
            body();
            std::cout << "PASS " << name << '\n';
            ++count;
        };
        test("manual upward", [&] {
            Runner r(c);
            enable(r,v);
            visit(r,c,v,Action::up,100,40);
        });
        test("downward and load removal", [&] {
            auto j = base;
            j["geometry"]["start"] = 3;
            auto d = parseMock(j.dump());
            Runner r(d);
            enable(r,v);
            accepted(r.step({Injection::none,45}), State::ready);
            visit(r,d,v,Action::down,100,0);
        });
        test("actuated doors", [&] {
            auto j = base;
            j["sensors"]["doorMode"] = "actuated";
            j["sensors"]["actuator"] = "mock-actuator";
            j["meta"]["capabilities"].push_back("actuation");
            auto d = parseMock(j.dump());
            Runner r(d);
            enable(r,v);
            visit(r,d,v,Action::up,100,45);
        });
        test("same floor repeated", [&] {
            Runner r(c);
            enable(r,v);
            visit(r,c,order(c,0),Action::stop_and_hold,0,20);
            visit(r,c,order(c,0,2),Action::stop_and_hold,0,0);
        });
        test("nonuniform three-floor map", [&] {
            auto j = base;
            j["geometry"]["floors"] = Json::parse(R"([{"id":-3,"mm":-20},{"id":0,"mm":0},{"id":8,"mm":73}])");
            auto d = parseMock(j.dump());
            Runner r(d);
            enable(r,v);
            visit(r,d,order(d,8),Action::up,73,50);
            visit(r,d,order(d,-3,2),Action::down,-20,0);
        });
        test("overload before departure", [&] {
            Runner r(c);
            enable(r,v);
            fault(r,r.step({Injection::none,201}),Reason::load,false);
            rejected(r.command(v));
            check(r.plant().mm == 0 && r.plant().grams == 201, "overload moved");
        });
        test("open before departure", [&] {
            Runner r(c);
            enable(r,v);
            fault(r,r.step({Injection::manual_open}),Reason::door,false);
            rejected(r.command(v));
            check(r.plant().mm == 0 && r.plant().door == Door::open, "open departure");
        });
        auto inject = [&](const char* name, Injection what, Reason why) {
            test(name, [&] {
                Runner r(c);
                launch(r,v);
                auto prior = r.now();
                fault(r,r.step({what}),why);
                const auto& row = r.records().back();
                const auto& s = std::get<Observation>(row.event);
                check(row.injection == what && row.raw.motion == Motion::up, "wrong fault source");
                if (what == Injection::stale)
                    check(s.acquired_ms == prior && s.position_mm.quality == Quality::stale &&
                          s.position_mm.value != row.raw.mm, "restamped stale sample");
                if (what == Injection::missing) check(s.position_mm.quality == Quality::missing, "missing masked");
                if (what == Injection::invalid_range)
                    check(s.position_mm.value > c.car.maximum_mm && s.position_mm.quality == Quality::invalid,
                          "invalid sample masked");
                if (what == Injection::contradictory)
                    check(s.position_mm.quality == Quality::contradictory, "conflict masked");
                const auto stopped = r.plant().mm;
                r.step();
                rejected(r.command(v));
                check(r.plant().mm == stopped && r.controller().incomplete(), "fault resumed");
                check(r.trace().find("disposition=incomplete") != std::string::npos, "silent fault outcome");
            });
        };
        inject("unexpected door",Injection::unexpected_open,Reason::door);
        inject("missing distance",Injection::missing,Reason::position);
        inject("stale distance",Injection::stale,Reason::position);
        inject("contradictory limits",Injection::conflict,Reason::disagreement);
        inject("upper limit",Injection::upper,Reason::limit);
        inject("lower limit",Injection::lower,Reason::limit);
        inject("emergency",Injection::emergency,Reason::emergency);
        inject("invalid range",Injection::invalid_range,Reason::position);
        inject("contradictory reading",Injection::contradictory,Reason::position);
        inject("motion disagreement",Injection::reverse,Reason::motion);
        inject("protection lost",Injection::protection_loss,Reason::protection);
        test("independent heartbeat deadline", [&] {
            auto j = base;
            j["execution"]["linkMs"] = 95;
            auto d = parseMock(j.dump());
            Runner r(d);
            launch(r,v);
            const auto heartbeat = r.now();
            for (int i=0; i<9; ++i) {
                accepted(r.step({Injection::no_link_progress}), State::moving);
                const auto& s = r.controller().observation().value();
                check(s.acquired_ms == r.now() && s.heartbeat_ms == heartbeat, "heartbeat refreshed");
            }
            fault(r,r.step({Injection::no_link_progress}),Reason::link);
            check(r.now() == heartbeat + 95 && std::holds_alternative<Tick>(r.records().back().event),
                  "missed intermediate deadline");
            const auto stopped = r.plant().mm;
            accepted(r.step(),State::fault,Action::inhibit);
            rejected(r.command(v));
            check(r.plant().mm == stopped && r.controller().incomplete() &&
                  r.controller().observation()->heartbeat_ms == r.now(), "reconnection resumed work");
        });
        test("duplicate motion", [&] {
            Runner r(c);
            launch(r,v);
            auto at = r.plant().mm;
            auto response = r.command(v);
            check(response.outcome == Outcome::replay && response.action == Action::none &&
                  r.plant().mm == at && r.controller().incomplete(), "repeat drive");
            auto changed = v;
            changed.floor = 2;
            rejected(r.command(changed));
            check(r.controller().state() == State::moving && r.controller().incomplete()->floor == 1,
                  "target changed");
        });
        test("no holding confirmation", [&] {
            Runner r(c);
            enable(r,v);
            approach(r,v,Action::up);
            accepted(r.step({Injection::lost_hold}), State::stopping);
            check(!r.controller().secured() && r.controller().incomplete(), "hold fabricated");
            rejected(r.command(Open{v}));
            for (int i=0; i<4; ++i) accepted(r.step({Injection::no_frame}),State::stopping);
            fault(r,r.step({Injection::no_frame}),Reason::position);
        });
        test("restart in transit", [&] {
            Runner r(c);
            launch(r,v);
            fault(r,r.command(Restart{2}),Reason::restart);
            accepted(r.step(),State::fault,Action::inhibit);
            rejected(r.command(Enable{{1,2,c.car.revision},true,true}));
            rejected(r.command(v));
            check(r.controller().incomplete()->context.boot == 1, "restart lost work");
        });
        test("recovery needs new work", [&] {
            Runner r(c);
            enable(r,v);
            accepted(r.command(v),State::starting,Action::up);
            fault(r,r.command(Interrupt{}),Reason::interruption);
            accepted(r.step(),State::fault,Action::inhibit);
            auto fresh = v;
            fresh.context.session = 2;
            rejected(r.command(Enable{fresh.context,false,true}));
            rejected(r.command(Enable{fresh.context,true,false}));
            check(r.controller().incomplete().has_value(), "lost unreconciled operation");
            accepted(r.command(Enable{fresh.context,true,true}),State::ready);
            rejected(r.command(v));
            check(r.plant().mm == 0 && !r.controller().incomplete() && r.plant().motion == Motion::rest,
                  "recovery restarted");
            accepted(r.command(fresh),State::starting,Action::up);
            check(r.controller().incomplete()->context.session == 2, "missing renewed work");
        });
        test("invalid configurations", [&] { badProfiles(base,argv[2]); });
        test("byte-stable nominal and emergency history", [&] {
            for (bool emergency : {false,true}) {
                const auto a = demonstrate(c,emergency);
                check(a == demonstrate(c,emergency), "history changed");
                check(a.find("synthetic profile=") != std::string::npos &&
                      a.find(emergency ? "moving->fault action=stop_and_inhibit" : "closing->ready") != std::string::npos &&
                      a.find(emergency ? "result=incomplete fault=emergency" : "result=visit_closed") != std::string::npos,
                      "missing outcome");
            }
        });
        test("encoder disagreement", [&] {
            auto j = base;
            j["drive"]["encoder"] = "mock-encoder";
            j["drive"]["countsPerMm"] = 2;
            j["meta"]["capabilities"].push_back("encoder");
            Runner r(parseMock(j.dump()));
            launch(r,v);
            fault(r,r.step({Injection::encoder_fault}), Reason::encoder);
        });
        test("bounded history without silent eviction", [&] {
            Runner r(c);
            enable(r,v);
            bool full = false;
            try {
                for (int i=0; i<17000; ++i) accepted(r.step(),State::ready);
            } catch (const std::length_error&) { full = true; }
            check(full && r.records().size() <= 16384 && r.records().front().transition.time_ms == c.period &&
                  !r.controller().incomplete() && r.plant().mm == 0, "history admission or idle drift");
        });
        test("expiry before sample", [&] {
            Runner r(c);
            enable(r,v);
            auto shortVisit = v;
            shortVisit.expires_ms = r.now()+15;
            accepted(r.command(shortVisit),State::starting,Action::up);
            accepted(r.step(),State::moving);
            fault(r,r.step(),Reason::expired);
            check(r.now() == shortVisit.expires_ms,"authority deadline skipped");
        });
        test("alternative JSON motion profile", [&] {
            auto j = base;
            j["drive"]["speedMmS"] = 50;
            j["drive"]["accelMmS2"] = 100;
            const auto d = parseMock(j.dump());
            Runner r(d);
            enable(r,v);
            accepted(r.command(v),State::starting,Action::up);
            accepted(r.step(),State::moving);
            check(r.plant().speed == 1 && r.plant().mm == 0.01, "acceleration ignored");
            for (int i=0; i<50; ++i) accepted(r.step(),State::moving);
            check(r.plant().speed == 50, "speed limit ignored");
            check(demonstrate(d,false).find("result=visit_closed") != std::string::npos, "alternate drive failed");
        });
        test("missed target is not clamped to success", [&] {
            auto j = base;
            j["drive"]["speedMmS"] = 100;
            j["drive"]["accelMmS2"] = 10000;
            j["geometry"]["toleranceMm"] = 1;
            Runner r(parseMock(j.dump()));
            launch(r,v);
            for (int i=1; i<98; ++i) accepted(r.step(),State::moving);
            check(r.plant().mm == 98, "overshoot setup");
            for (int i=0; i<3; ++i) accepted(r.step({Injection::no_frame}),State::moving);
            check(r.plant().mm == 101 && r.plant().motion == Motion::up && !r.plant().held,
                  "plant stopped without controller action");
            fault(r,r.step(),Reason::position);
            check(r.plant().mm == 102 && r.controller().incomplete(), "overshoot credited");
            rejected(r.command(Open{v}));
        });
        test("stop request without any subsequent frame", [&] {
            Runner r(c);
            enable(r,v);
            approach(r,v,Action::up);
            const auto& frame = r.controller().observation().value();
            check(frame.motion.value == Motion::up && !frame.held.value, "stop rewrote evidence");
            for (int i=0; i<4; ++i) accepted(r.step({Injection::no_frame}),State::stopping);
            rejected(r.command(Open{v}));
            fault(r,r.step({Injection::no_frame}),Reason::position);
        });
        test("stalled door exhausts bounded trace", [&] {
            Runner r(c);
            enable(r,v);
            approach(r,v,Action::up);
            accepted(r.step(),State::holding);
            accepted(r.command(Open{v}),State::opening);
            bool limited = false;
            try {
                for (int i=0; i<9000; ++i) accepted(r.step({Injection::stuck_door}),State::opening);
            } catch (const std::length_error&) { limited = true; }
            check(limited && r.records().size() <= 16384 && r.controller().incomplete() &&
                  r.plant().door == Door::closed, "stall exceeded budget or claimed completion");
        });
    } catch (const std::exception& e) {
        std::cerr << "FAIL " << current << ": " << e.what() << '\n';
        return 1;
    }
    std::cout << count << " mock cases passed\n";
}
