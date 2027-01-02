#pragma once
#include "smartelevator/physical_controller.hpp"
#include "diagnostics/lcd1602.hpp"
#include "diagnostics/servo.hpp"
#include "diagnostics/stepper.hpp"

namespace smartelevator::physical {

// Diagnostic status is not a sensor sample. No position, pulse or step counter
// can cross this interface as evidence of travel, retention or door state.
struct DriverStatus {
    Millis sampled;
    diagnostics::StepState motor;
    diagnostics::ServoState servo;
    bool displayReady, displayFault;
};

#ifndef SMART_ELEVATOR_INHIBITED_BENCH
// Serialized driver owner only. Stepper::status may take a lock.
DriverStatus captureDrivers(Millis beforeRead, diagnostics::Stepper&,
                            const diagnostics::Servo&, const diagnostics::Lcd1602&);
#ifdef ESP_PLATFORM
DriverStatus captureNativeDrivers(Millis beforeRead);
#endif
#endif

enum class Block { none, missingDriver, staleDriver, driverFault, driverBusy,
                   deniedCommand, missingObservation, expiredObservation };
struct Decision {
    Transition controller;
    Block block;
    // Proposed display text only. There is deliberately no output sink.
    const char* displayLine() const;
    static constexpr bool outputsEnabled = false;
};

// Own the controller from inhibited startup. No way to inject an enabled
// controller or route an Enable event to it. Single control-task owner.
class InhibitedAdapter {
public:
    InhibitedAdapter(Profile profile, Id boot);
    Decision process(Millis now, const std::optional<DriverStatus>& drivers, const Event& event);
private:
    Millis freshness_, link_;
    Controller controller_;
};
} // namespace smartelevator::physical
