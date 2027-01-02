#include "commands.hpp"
#include "servo.hpp"
#include "stepper.hpp"
#include "lcd1602.hpp"
#include <cstdlib>
#include <iostream>
#include <string>

using namespace diagnostics;
namespace {
int checks = 0;
void check(bool ok, int line) {
    if (!ok) {
        std::cerr << "Servo check failed at line " << line << '\n';
        std::exit(1);
    }
    ++checks;
}
#define CHECK(expr) check((expr), __LINE__)

struct Fake final : ServoPwm {
    bool timerOk = true, writeOk = true, stopOk = true;
    unsigned timers = 0, writes = 0, stops = 0, duty = 0;
    std::int64_t time = 100;
    bool initTimer() override { ++timers; return timerOk; }
    bool write(unsigned value) override { ++writes; duty = value; return writeOk; }
    bool shutdown() override { ++stops; return stopOk; }
    std::int64_t nowUs() const override { return time; }
};

void lifecycle() {
    CHECK(sg90::gpio == 4 && sg90::hz == 50 && sg90::bits == 14);
    CHECK(sg90::timer == 0 && sg90::channel == 0);
    CHECK(servoDuty(1000) == 819 && servoDuty(1500) == 1229 && servoDuty(2000) == 1638);
    Fake io;
    Servo s(io), other(io);
    CHECK(!s.command(ServoPosition::open) && !s.renew());
    CHECK(io.timers == 0 && io.writes == 0 && io.stops == 0);
    CHECK(s.init() && s.init() && !other.init());
    CHECK(io.timers == 1 && io.writes == 0 && !s.renew());
    CHECK(s.command(ServoPosition::toggle) && io.duty == 819);
    CHECK(s.command(ServoPosition::toggle) && io.duty == 1638);
    CHECK(s.command(ServoPosition::toggle) && io.duty == 819);
    CHECK(s.command(ServoPosition::center) && io.duty == 1229);
    CHECK(s.init() && io.writes == 4 && s.pulse() == 1500);
    CHECK(s.command(ServoPosition::toggle) && s.pulse() == 1000);
    CHECK(s.release() && s.release() && io.stops == 1 && !s.pulse());
    CHECK(other.init() && other.release());
    CHECK(s.init() && io.writes == 5 && s.command(ServoPosition::open));
    io.time += Servo::leaseUs - 1;
    CHECK(s.renew());
    io.time += Servo::leaseUs - 1;
    CHECK(!s.poll());
    ++io.time;
    CHECK(!s.renew() && !s.reserved() && !s.command(ServoPosition::open));
    CHECK(s.init() && s.command(ServoPosition::close));
    --io.time;
    CHECK(s.poll() && !s.reserved());
}

void faults() {
    Fake io;
    Servo s(io), other(io);
    io.timerOk = false;
    CHECK(!s.init() && s.state() == ServoState::fault && io.writes == 0);
    CHECK(!s.init() && !other.init() && s.release());
    io.timerOk = true;
    io.writeOk = false;
    CHECK(s.init() && !s.command(ServoPosition::close));
    CHECK(s.state() == ServoState::fault && !s.renew() && !s.pulse());
    CHECK(s.release());
    io.writeOk = true;
    CHECK(s.init() && s.command(ServoPosition::center));
    io.stopOk = false;
    io.time += Servo::leaseUs;
    CHECK(s.poll() && s.state() == ServoState::fault);
    CHECK(!s.release() && !s.init() && !other.init() && !s.command(ServoPosition::toggle));
    io.stopOk = true;
    CHECK(s.release() && other.init());
}

std::string output;
void capture(const char* line) { output += line; output += '\n'; }
struct Motor final : StepIo {
    std::int64_t now() override { return 100; }
    bool prepare() override { return true; }
    bool drive(unsigned) override { return true; }
    bool startTimer() override { return true; }
    bool stopTimer() override { return true; }
    void lock() override {}
    void unlock() override {}
};

struct Display final : I2cTransport {
    Result start() override { return Result::ok; }
    Result stop() override { return Result::ok; }
    Result add(std::uint8_t, void*& token) override { token = this; return Result::ok; }
    Result remove(void*) override { return Result::ok; }
    Result probe(std::uint8_t, int) override { return Result::ok; }
    Result write(void*, const std::uint8_t*, std::size_t, int) override { return Result::ok; }
    void delayUs(unsigned) override {}
};

void parser() {
    Fake io;
    Servo s(io);
    Motor motor;
    Stepper stepper(motor);
    Display display;
    I2cBus bus(display);
    Lcd1602 lcd(bus);
    Terminal terminal(capture, [] { return SystemInfo{}; }, &lcd, &stepper, &s);
    auto send = [&](std::string line, std::string expected) {
        output.clear();
        for (char c : line + "\n") terminal.receive(c);
        if (output.find(expected) == std::string::npos) std::cerr << line << " -> " << output;
        CHECK(output.find(expected) != std::string::npos);
    };
    send("components", "servo SG90 | bench tested (operator history) | driver present | not initialized | not verified live | disabled");
    CHECK(lcd.init() == Result::ok);
    send("servo init", "LCD DEINIT required");
    CHECK(lcd.deinit() == Result::ok);
    CHECK(stepper.control(Control::cw));
    send("servo init", "release stepper first");
    CHECK(stepper.stop(true) && io.timers == 0);
    send("servo help", "TOGGLE");
    send("servo status", "released");
    send("servo open", "INIT required");
    send(" servo  init ", "no pulse");
    send("servo init", "unchanged");
    send("stepper cw", "SERVO RELEASE required");
    send("lcd init", "SERVO RELEASE required");
    CHECK(!stepper.status().running() && !lcd.attached());
    send("servo open 1", "ERROR");
    send("servo 2000", "ERROR");
    CHECK(io.writes == 0);
    send("servo center", "1500 us");
    send("SERVO STATUS", "door position unknown");
    send("system status", "Motion authorization: DENIED");
    send("servo close", "1000 us");
    send("servo toggle", "2000 us");
    send("servo renew", "OK servo renewed");
    send("servo stop", "released");
    send("servo release", "released");
    for (auto invalid : {std::string(81, 'x'), std::string(1, '\x03')}) {
        send("servo init", "no pulse");
        send("servo open", "2000 us");
        send(invalid, "ERROR");
        CHECK(!s.reserved());
    }
    send("servo init", "no pulse");
    send("servo open", "2000 us");
    terminal.interrupt();
    CHECK(!s.reserved());
    terminal.receive('\n');
    send("servo init", "no pulse");
    send("servo open", "2000 us");
    io.time += Servo::leaseUs;
    send("servo open", "expired");
    CHECK(!s.reserved());
    io.timerOk = false;
    send("servo init", "ERROR servo initialization failed");
    send("components", "faulted | output unknown");
    send("servo release", "released");
    send("PING", "PONG");
}
} // namespace

int main() {
    lifecycle();
    faults();
    parser();
    std::cout << checks << " servo checks passed\n";
}
