#include "commands.hpp"
#include "lcd1602.hpp"
#include "stepper.hpp"
#include <cstdlib>
#include <limits>
#include <iostream>
#include <string>
#include <vector>

namespace {
using namespace diagnostics;
int cases = 0, checks = 0;
void check(bool ok, int line) {
    ++checks;
    if (!ok) {
        std::cerr << "Case " << cases << " failed at line " << line << '\n';
        std::exit(1);
    }
}
#define CHECK(...) check((__VA_ARGS__), __LINE__)

struct Fake : StepIo {
    std::int64_t time = 0;
    unsigned preparations = 0;
    bool locked = false, timer = false;
    bool setup = true, arm = true, disarm = true, allowPhase = true, low = true;
    std::vector<unsigned> masks;
    void lock() override { CHECK(!locked); locked = true; }
    void unlock() override { CHECK(locked); locked = false; }
    std::int64_t now() override { return time; }
    bool prepare() override { ++preparations; return setup; }
    bool drive(unsigned mask) override {
        masks.push_back(mask);
        return mask ? allowPhase : low;
    }
    bool startTimer() override { timer = arm; return timer; }
    bool stopTimer() override { if (disarm) timer = false; return disarm; }
};

struct Display : I2cTransport {
    unsigned starts = 0;
    Result start() override { ++starts; return Result::ok; }
    Result stop() override { return Result::ok; }
    Result add(std::uint8_t, void*& h) override { h = this; return Result::ok; }
    Result remove(void*) override { return Result::ok; }
    Result probe(std::uint8_t, int) override { return Result::ok; }
    Result write(void*, const std::uint8_t*, std::size_t, int) override { return Result::ok; }
    void delayUs(unsigned) override {}
};
std::string reply;
void capture(const char* line) { reply += line; reply += '\n'; }
struct Rig {
    Fake io;
    Stepper motor{io};
    Display display;
    I2cBus bus{display};
    Lcd1602 lcd{bus};
    Terminal terminal{capture, nullptr, &lcd, &motor};
    void command(std::string_view in, std::string_view expected) {
        reply.clear();
        for (auto c : in) terminal.receive(c);
        terminal.receive('\r');
        terminal.receive('\n');
        CHECK(reply.find(expected) != reply.npos);
    }
    void tick(std::int64_t delta) {
        io.time += delta;
        io.lock();
        motor.tickLocked();
        io.unlock();
    }
};

void commands() {
    ++cases;
    Rig r;
    r.command("STATUS","idle");
    r.command("HELP","STEPPER STEP");
    r.command("SYSTEM STATUS","Motion authorization: DENIED");
    r.command("COMPONENTS","VL53L0X | temporarily unavailable");
    r.command("COMPONENTS","stepper 28BYJ-48 ULN2003 | bench tested (operator history) | driver present | not initialized | not verified live | disabled");
    CHECK(reply.find("lcd LCD1602 PCF8574T | bench tested (operator history) | driver present") != reply.npos);
    CHECK(reply.find("servo SG90 | bench tested (operator history) | driver not loaded") != reply.npos);
    r.command("STEPPER STOP","OK");
    r.command("RELEASE","OK");
    CHECK(!r.io.timer && !r.io.preparations && r.io.masks.empty());
    ++cases;
    for (auto text : {"STEP FWD 1","STEPPER","STEPPER STEP CW 4","STEPPER STEP REV 0",
            "STEPPER STEP FWD -1","STEPPER STEP FWD 257","STEPPER STEP FWD 99999999999999999",
            "STEPPER STEP REV 8 999","STEPPER STEP REV 8 10001","STEPPER STEP FWD 1 1501",
            "STEPPER STEP FWD 1 1500 2","STEPPER STEP REV 1 1.25","STEPPER STEP REV 1 +1500"})
        r.command(text,"ERROR");
    r.command("STEPPER STEP FWD 1"+std::string(90,' '),"too long");
    CHECK(!r.io.preparations && r.io.masks.empty());
    ++cases;
    r.command("lcd probe","ACK");
    r.command("STEPPER STEP FWD 2","LCD DEINIT required");
    CHECK(!r.io.preparations);
    r.command("lcd deinit","released");
    r.command("stepper  step fwd  8","accepted");
    r.command("STEPPER STATUS","0/8 | interval 1500");
    r.command("LCD INIT","release stepper");
    r.command("STEPPER STEP REV 1","busy");
    CHECK(r.display.starts == 1);
    r.tick(1499);
    CHECK(r.io.masks.empty());
    r.tick(1);
    for (int i = 0; i < 8; ++i) r.tick(1500);
    CHECK(r.io.masks == std::vector<unsigned>{1,3,2,6,4,12,8,9,0});
    r.command("STATUS","completed");
    CHECK(!r.io.timer);
    ++cases;
    r.io.masks.clear();
    r.command("STEPPER STEP REV 8 1000","accepted");
    for (int i = 0; i < 9; ++i) r.tick(1000);
    CHECK(r.io.masks == std::vector<unsigned>{1,9,8,12,4,6,2,3,0});
    r.command("STATUS","position unknown");
    r.command("LCD INIT","OK");
    r.command("LCD TEST","pattern 1");
}
void cancellation() {
    ++cases;
    Rig r;
    r.command("STEPPER STEP FWD 256 10000","accepted");
    r.tick(10000);
    r.command("STOP","OK");
    r.tick(10000);
    r.command("STATUS","stopped");
    CHECK(r.io.masks == std::vector<unsigned>{1,0});
    ++cases;
    r.command("STEPPER STEP REV 7 1250","accepted");
    r.command("STEPPER RELEASE","OK");
    r.tick(1250);
    CHECK(r.io.masks == std::vector<unsigned>{1,0,0});
    ++cases;
    r.command("STEPPER STEP FWD 2","accepted");
    r.tick(1500);
    r.terminal.interrupt();
    r.command("STEPPER STEP FWD 20","");
    CHECK(!r.motor.status().running() && !r.io.timer && r.io.masks.back()==0);
    ++cases;
    r.command("STEPPER STEP REV 3","accepted");
    r.tick(2999);
    r.tick(1);
    CHECK(r.motor.status().emitted == 1);
    r.tick(3000);
    r.command("STATUS","timeout");
    r.command("STEPPER STEP FWD 4","inspect");
    CHECK(!r.io.timer && r.io.masks.back()==0);
    r.command("RELEASE","OK");
    ++cases;
    r.command("STEPPER STEP FWD 1","accepted");
    r.tick(-1);
    CHECK(r.motor.status().state == StepState::timeout);
    ++cases;
    Rig slow;
    slow.command("STEPPER STEP FWD 256 10000","accepted");
    while (slow.io.timer && slow.io.masks.size() < 258) slow.tick(11500);
    CHECK(slow.motor.status().state == StepState::timeout && slow.io.masks.back()==0);
    ++cases;
    Rig max;
    max.command("STEPPER STEP REV 256 10000","accepted");
    for (int i=0; i<257; ++i) max.tick(10000);
    CHECK(max.motor.status().state == StepState::completed && max.motor.status().emitted==256);
}
void faults() {
    for (int fault=0; fault<5; ++fault) {
        ++cases;
        Rig r;
        r.io.setup = fault!=0;
        r.io.arm = fault!=1;
        r.io.allowPhase = fault!=2;
        r.io.low = fault!=3;
        r.io.disarm = fault!=4;
        r.command("STEPPER STEP FWD 1",fault<2 ? "ERROR" : "accepted");
        r.tick(1500);
        r.tick(1500);
        CHECK(r.motor.status().state==StepState::fault && r.io.masks.back()==0);
        r.command("STEPPER STEP REV 2","ERROR");
        r.command("LCD INIT","ERROR");
        r.io.low = r.io.disarm = true;
        r.command("RELEASE","OK");
        CHECK(!r.io.timer && !r.motor.status().failed());
    }
}
void continuous() {
    ++cases;
    Rig r;
    r.command("STEPPER HELP","RENEW");
    r.command("HOLD","ERROR");
    r.command("STEPPER RENEW","ERROR");
    r.command("CW 1","ERROR");
    r.command("LCD INIT","OK");
    r.command("CW","LCD DEINIT");
    r.command("LCD DEINIT","released");
    CHECK(!r.io.timer && r.io.masks.empty());
    r.command("cw","estimated RPM 9.77");
    r.command("HOLD","ERROR");
    r.command("STEPPER STEP FWD 5","busy");
    r.tick(1500);
    r.command("FAST","1250 us");
    r.tick(1500);
    r.command("STEPPER FAST","1000 us");
    r.tick(1250);
    r.command("FAST","1000 us");
    r.command("CCW","continuous CCW");
    r.tick(1000);
    r.command("CCW","running");
    r.tick(1000);
    CHECK(r.io.masks == std::vector<unsigned>{3,2,6,2,3});
    r.command("HOLD","energized");
    r.command("HOLD","holding");
    r.command("LCD INIT","ERROR");
    r.tick(1500000);
    r.command("STEPPER RENEW","OK");
    r.tick(1200000);
    CHECK(r.io.masks.size()==5);
    r.command("START","continuous CCW");
    r.tick(999);
    CHECK(r.io.masks.size()==5);
    r.tick(1);
    CHECK(r.io.masks.back()==1);
    for (int i=0; i<40; ++i) r.command("SLOW","OK");
    r.command("STATUS","10000 us");
    r.tick(1000);
    CHECK(r.io.masks.back()==9);
    r.command("NORMAL","1500 us");
    r.command("STOP","OK");
    CHECK(!r.io.timer && r.io.masks.back()==0);
    r.command("START","continuous CCW");
    r.tick(1500);
    CHECK(r.io.masks.back()==8);
    r.command("RELEASE","OK");
    r.command("START","running");
    r.terminal.interrupt();
    CHECK(!r.io.timer && r.io.masks.back()==0);

    ++cases;
    Rig longRun;
    longRun.command("CW","running");
    for (unsigned i=0; i<5000; ++i) {
        if (i%300==0) longRun.command("STEPPER RENEW","OK");
        longRun.tick(1500);
        CHECK(longRun.io.masks.back()==motor::phases[(i+1)%8]);
    }
    longRun.command("STATUS","phase commands 5000");
    longRun.tick(Stepper::leaseUs);
    longRun.command("STATUS","expired");
    longRun.command("STEPPER RENEW","ERROR");
    longRun.command("START","ERROR");
    CHECK(!longRun.io.timer && longRun.io.masks.back()==0);
    longRun.command("RELEASE","OK");
    longRun.command("STEPPER RENEW","ERROR");
    CHECK(!longRun.io.timer);

    ++cases;
    Rig late;
    late.command("CCW","running");
    late.tick(1500);
    late.command("HOLD","holding");
    late.io.time=Stepper::leaseUs;
    late.command("STEPPER RENEW","ERROR");
    late.command("STATUS","expired");
    CHECK(!late.io.timer && late.io.masks.back()==0);
    late.command("RELEASE","OK");
    late.command("STEPPER STEP FWD 1","accepted");
    for (auto cmd : {"HOLD","FAST","CW","START","STEPPER RENEW"}) late.command(cmd,"ERROR");
    late.tick(1500);
    late.tick(1500);
    late.command("STATUS","completed");

    ++cases;
    constexpr auto max=std::numeric_limits<unsigned>::max();
    CHECK(nextCount(max-1)==max && nextCount(max)==max);
    Rig fault;
    fault.io.arm=false;
    fault.command("CW","ERROR");
    CHECK(!fault.io.timer && fault.io.masks.back()==0);
    fault.io.arm=true;
    fault.command("RELEASE","OK");
    fault.command("START","running");
    fault.io.disarm=false;
    fault.tick(3000);
    fault.command("STATUS","fault");
    CHECK(fault.io.masks.back()==0);
    fault.io.disarm=true;
    fault.command("RELEASE","OK");
    fault.command("CW","running");
    fault.tick(3000);
    fault.command("STATUS","timeout");
    CHECK(!fault.io.timer && fault.io.masks.back()==0);
}
} // namespace

int main() {
    commands();
    cancellation();
    faults();
    continuous();
    std::cout << cases << " stepper cases, " << checks << " assertions, 0 failures\n";
}
