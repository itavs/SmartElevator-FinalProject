#include "inhibited_adapter.hpp"
#include <utility>

namespace smartelevator::physical {
using namespace diagnostics;

#ifndef SMART_ELEVATOR_INHIBITED_BENCH
DriverStatus captureDrivers(Millis beforeRead, Stepper& motor, const Servo& servo, const Lcd1602& lcd) {
    return {beforeRead, motor.status().state, servo.state(), lcd.ready(), lcd.fault()};
}

#ifdef ESP_PLATFORM
DriverStatus captureNativeDrivers(Millis beforeRead) {
    static Lcd1602 display(sharedBus());
    return captureDrivers(beforeRead, benchStepper(), benchServo(), display);
}
#endif
#endif

const char* Decision::displayLine() const {
    return controller.after == State::fault ? "FAULT / DENIED" : "MOTION DENIED";
}

InhibitedAdapter::InhibitedAdapter(Profile profile, Id boot)
    : freshness_(profile.freshness_ms), link_(profile.link_ms), controller_(std::move(profile), boot) {}

Decision InhibitedAdapter::process(Millis now, const std::optional<DriverStatus>& drivers,
                                   const Event& event) {
    // No polling, bus transactions, timer calls, allocation or driver locks here.
    auto inhibit = [&](Block reason) -> Decision {
        return {controller_.process(now, Interrupt{}), reason};
    };
    if (std::holds_alternative<Interrupt>(event) || std::holds_alternative<Restart>(event))
        return {controller_.process(now, event), Block::none};
    if (!std::holds_alternative<Observation>(event) && !std::holds_alternative<Tick>(event))
        return inhibit(Block::deniedCommand);
    if (!drivers) return inhibit(Block::missingDriver);
    const auto& d = *drivers;
    if (d.sampled > now || now - d.sampled >= freshness_) return inhibit(Block::staleDriver);
    if (d.displayFault || d.servo == ServoState::fault || d.motor == StepState::fault ||
        d.motor == StepState::expired || d.motor == StepState::timeout)
        return inhibit(Block::driverFault);
    if (d.servo != ServoState::released ||
        (d.motor != StepState::idle && d.motor != StepState::released &&
         d.motor != StepState::completed && d.motor != StepState::stopped))
        return inhibit(Block::driverBusy);

    // A tick never refreshes an acquisition. Check expiry even in inhibited
    // state, where the controller deliberately skips its active watchdog.
    if (std::holds_alternative<Tick>(event)) {
        const auto& sample = controller_.observation();
        if (!sample) return inhibit(Block::missingObservation);
        if (sample->acquired_ms > now || sample->heartbeat_ms > now ||
            now - sample->acquired_ms >= freshness_ || now - sample->heartbeat_ms >= link_)
            return inhibit(Block::expiredObservation);
    }
    // The existing controller validates every quality field and owns fault latching.
    return {controller_.process(now, event), Block::none};
}
} // namespace smartelevator::physical
