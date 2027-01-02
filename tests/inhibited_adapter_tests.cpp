#include "inhibited_adapter.hpp"
#include <iostream>
#include <stdexcept>

using namespace diagnostics;
using namespace smartelevator::physical;
namespace {
void check(bool ok) {
    if (!ok) throw std::runtime_error("Inhibition invariant failed");
}

// A driver status capture may take a mutex. All other I/O is forbidden.
struct Spy final : StepIo, ServoPwm, I2cTransport {
    unsigned locks{}, calls{};
    void lock() override { ++locks; }
    void unlock() override { --locks; }
    bool prepare() override { ++calls; return false; }
    bool drive(unsigned) override { return prepare(); }
    bool startTimer() override { return prepare(); }
    bool stopTimer() override { return prepare(); }
    bool initTimer() override { return prepare(); }
    bool write(unsigned) override { return prepare(); }
    bool shutdown() override { return prepare(); }
    std::int64_t now() override { ++calls; return 0; }
    std::int64_t nowUs() const override { throw std::runtime_error("Unexpected PWM access"); }
    Result start() override { ++calls; return Result::io; }
    Result stop() override { return start(); }
    Result add(std::uint8_t, void*&) override { return start(); }
    Result remove(void*) override { return start(); }
    Result probe(std::uint8_t, int) override { return start(); }
    Result write(void*, const std::uint8_t*, std::size_t, int) override { return start(); }
    void delayUs(unsigned) override { ++calls; }
};

Profile profile() {
    return {7, {{0,0},{1,40}}, 0, -60, 200, 2, 100, 20, 10, false, true};
}

// Explicitly synthetic host fixture, never a fallback in the adapter.
Observation sample() {
    Observation s{};
    s.position_mm = {Quality::valid, 0};
    s.load_g = {Quality::valid, 20};
    s.motion = {Quality::valid, Motion::rest};
    s.door = {Quality::valid, Door::closed};
    s.upper = s.lower = s.emergency = {Quality::valid, false};
    s.protected_drive = s.link = s.held = {Quality::valid, true};
    s.encoder_consistent = {Quality::not_applicable, false};
    return s;
}
void blocked(Decision d, Block reason) {
    check(d.controller.after == State::fault && d.block == reason &&
          d.controller.action == Action::stop_and_inhibit && !d.outputsEnabled);
    check(std::string_view(d.displayLine()) == "FAULT / DENIED");
}
} // namespace

int main() {
    static_assert(!Decision::outputsEnabled);
    Spy spy;
    Stepper motor(spy);
    Servo servo(spy);
    I2cBus bus(spy);
    Lcd1602 lcd(bus);
    const auto idle = captureDrivers(0, motor, servo, lcd);
    check(!idle.displayReady && !idle.displayFault && spy.locks == 0);
    auto once = [](std::optional<DriverStatus> d, Event event, Millis now = 0) {
        InhibitedAdapter adapter(profile(), 1);
        return adapter.process(now, d, event);
    };
    blocked(once({}, sample()), Block::missingDriver);
    blocked(once(idle, Tick{}), Block::missingObservation);
    blocked(once(idle, sample(), 20), Block::staleDriver);
    auto status = idle;
    status.sampled = 1;
    blocked(once(status, sample()), Block::staleDriver);
    for (auto state : {StepState::running, StepState::holding, StepState::fault,
                       StepState::timeout, StepState::expired}) {
        status = idle;
        status.motor = state;
        blocked(once(status, sample()), state == StepState::running || state == StepState::holding ?
                Block::driverBusy : Block::driverFault);
    }
    status = idle;
    status.servo = ServoState::active;
    blocked(once(status, sample()), Block::driverBusy);
    status.servo = ServoState::fault;
    blocked(once(status, sample()), Block::driverFault);
    status = idle;
    status.displayFault = true;
    blocked(once(status, sample()), Block::driverFault);
    status = idle;
    status.motor = StepState::completed;
    auto missing = sample();
    missing.position_mm = {};
    check(once(status, missing).controller.reason == Reason::position);
    missing = sample();
    missing.door = {};
    check(once(idle, missing).controller.reason == Reason::door);
    missing = sample();
    missing.load_g = {};
    check(once(idle, missing).controller.reason == Reason::load);
    missing = sample();
    missing.position_mm.quality = Quality::stale;
    check(once(idle, missing).controller.reason == Reason::position);
    check(once(idle, Observation{}).controller.after == State::fault);
    InhibitedAdapter adapter(profile(),1);
    auto ok = adapter.process(0, idle, sample());
    check(ok.controller.after == State::inhibited && ok.controller.action == Action::inhibit);
    check(adapter.process(9, idle, Tick{}).controller.after == State::inhibited);
    blocked(adapter.process(10, idle, Tick{}), Block::expiredObservation);
    Context ctx{1,1,7};
    Visit visit{ctx,1,1,1,1,100};
    for (Event command : {Event{Enable{ctx,true,true}},Event{visit},Event{Open{visit}},
                          Event{ServiceRelease{visit}}}) {
        InhibitedAdapter denied(profile(),1);
        denied.process(0,idle,sample());
        blocked(denied.process(1,idle,command), Block::deniedCommand);
        check(denied.process(2,idle,sample()).controller.after == State::fault);
    }
    check(once({}, Interrupt{}).controller.reason == Reason::interruption);
    check(once({}, Restart{2}).controller.reason == Reason::restart);
    check(spy.locks == 0 && spy.calls == 0);
    std::cout << "Adapter inhibition checks passed, zero driver I/O calls\n";
}
