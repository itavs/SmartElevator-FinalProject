# Isolated 28BYJ-48 and ULN2003 diagnostics

**Tasks 10C.6 and 10D.6 are functionally complete for unloaded bench diagnostics.** The [interactive control center](HARDWARE_CONTROL.md) extends the bounded protocol below with continuous operation. See the [manual observations](#operator-confirmed-continuous-operation) and [qualification limits](#qualification-limits). The owner moved this independent increment ahead of the postponed ranging work. The VL53L0X is temporarily unavailable during soldering. Its 10C.3 implementation, 10D.3 bench check and dependent shared-bus testing are deferred. Keep I2C0, SDA 17, SCL 18 and address 0x29 reserved. No ranging, mechanical model, floor estimate or passenger evidence is involved here.

## Scope and isolation

The target is an unloaded 5 VDC 28BYJ-48 with ULN2003. The [inhibited wiring template](../config/esp32_hardware.template.json) remains non-operational. The [build projection](../esp32/main/diagnostics/inventory.cmake) checks the existing IN1 through IN4 reservations (GPIO 5, 6, 7, 8 in order), half-step masks and interval settings. No GPIO is configured and no phase timer runs on startup. Only an explicit accepted STEP, CW, CCW or START can start a sequence. The serial console never authorizes elevator movement. This mode has no allocation, controller, simulator or automatic resume path.

The [terminal](../esp32/main/diagnostics/commands.cpp) requires an inactive, unregistered and fault-free LCD driver before accepting a step request. Use LCD DEINIT to release an existing registration. LCD STATUS is read-only. Other LCD commands are rejected during a sequence or latched stepper fault. This software exclusion cannot establish physical disconnection. Combined powered testing is outside scope.

## Bounded commands and shared controls

These are protocol descriptions for review. No bench operation is authorized. Use the existing Component Diagnostics console, one ASCII command per line. Keywords are case-insensitive.

| Command | Behavior |
|---|---|
| `STEPPER STEP FWD <count> [interval_us]` | Accept one finite forward half-step sequence |
| `STEPPER STEP REV <count> [interval_us]` | Accept the reverse sequence, beginning on the same single coil |
| `STEPPER STATUS` | Report state, direction, phase commands sent/requested, interval, unknown position and denied elevator motion |
| `STEPPER STOP` | Cancel pending steps and request all coils low immediately on dispatch. Retain any fault |
| `STEPPER RELEASE` | Cancel and request low. Clear a latch only after successful software cleanup |
| `STOP`, `RELEASE`, `STATUS` | Short forms of the three controls above |

Counts are 1–256 half-step commands. The optional interval is 1,000–10,000 microseconds in increments of 250, default 1,500 for each request. Each field accepts one to five unsigned decimal digits. Bounded runs reject invalid counts, signs, extra fields, out-of-range intervals, busy starts and live reversals. Continuous mode supports direction changes. Bounded STEP does not support hold, indefinite runs, stored routes or queued reversals. Acknowledgement means accepted, not completed. Check STATUS for the outcome. Completion means output writes succeeded for the requested sequence and release. Neither a phase command nor a low request proves movement, shaft position, rest or isolation.

## Timing and failures

The [portable state machine](../esp32/main/diagnostics/stepper.cpp) follows the owner reference masks 1, 3, 2, 6, 4, 12, 8, 9 with IN1 as the low bit. Reverse traverses the ring backwards. Both bounded directions start with 1. Each bounded run starts independently after release. Continuous commands use a separate phase cursor from the count and advance from the last commanded phase. No mechanical continuity is assumed. Normal adjacent patterns differ in one bit. The final phase gets its dwell before release.

The [native adapter](../esp32/main/diagnostics/idf_stepper.cpp) uses the ESP-IDF esp_timer task and a static FreeRTOS mutex. Its periodic 250 microsecond check runs only during an active sequence. The callback skips a busy lock and rechecks the monotonic clock on the next visit. It does no UART formatting or I2C work. The console and callback serialize phase writes, stop and status snapshots. The callback emits at most one phase, and schedules the next deadline from the actual write. There are no catch-up bursts. This is a diagnostic alternative to the candidate GPTimer. Jitter and effective speed remain unmeasured.

For bounded STEP, a backwards clock, a full interval of lateness or the overall deadline of (count + 1) times the interval plus 250 ms causes timeout and a low request. The maximum configured deadline is 2.82 seconds. These count and margin limits are software choices, not measured motor limits. Cancellation does not depend on another step request. UART errors, interrupted input and overlong or invalid bytes cancel a running sequence. A silent USB disconnect may be invisible to UART. The finite sequence still expires if the timer task runs. Timer starvation, stalls and power faults require independent hardware safeguards.

Output or timer failure latches a fault. Cleanup attempts every output low even on a partial failure. Check isolation before any recovery. RELEASE leaves configured pins low and retains reusable timer resources. It is not a physical power disconnect. No automatic retry, ramp, mechanical braking, independent retention or travel conversion is implemented. Do not use this mode with a suspended load.

## Verification boundary

Use the [three firmware builds](COMPONENT_DIAGNOSTICS.md#build-selection) with fresh c6- directories. Only Component Diagnostics includes the stepper sources. The [host tests](../tests/stepper_tests.cpp) use an injected clock, phase recorder, timer and LCD transport. They check both sequences, bounds, no startup activity, LCD exclusion, cancellation, deadlines, recovery and injected faults. They cannot qualify real GPIO behavior.

Further 10D.6 testing requires separate owner approval and the [electrical gates](ELECTRICAL_INTEGRATION.md). Confirm the motor variant and driver, isolation and independent cut-off, input bias through reset, current budget and clamp paths. Qualify signals first with the motor disconnected. Separately review unloaded operation, direction, timing and missed phases, temperature, stop and release. Command counts cannot establish shaft travel or position.

## Earlier bounded build verification

Fresh ESP-IDF v5.5.6 builds passed for communication, allocation diagnostics and component diagnostics. Link inspection found the LCD and stepper adapters only in component diagnostics. Its application image was 274,032 bytes with 64,083 bytes of static DIRAM, increases of 11,024 and 1,340 bytes over the LCD build respectively. These figures do not measure runtime memory use.

Fresh CTest runs passed 31/31 headless and 35/35 with Qt. The stepper suite passed 16 cases with 1,344 assertions. These are software results for the earlier bounded build.

## Earlier 10D.6 observations

The isolated board booted the bounded image after application-only deployment and readback. Without peripherals, FWD and REV counts, interval selection, active STOP and RELEASE, invalid command rejection and repeated operation passed at firmware level. The owner subsequently confirmed the ULN2003 LED sequence with the motor disconnected. With the unloaded motor, the initial 64-command trial showed no clear rotation. At 256 phase commands and 10000 us, the owner observed rotation in both directions and approximate return. The existing 5Vin arrangement was operator-confirmed. Current capacity, signal levels, exact displacement and operation under load were not measured.

## Operator-confirmed continuous operation

The operator reported the following functional passes using the Hardware Control Center with the unloaded 28BYJ-48 and ULN2003. These observations supplement the [isolated firmware checks](HARDWARE_CONTROL.md#bench-verification).

| Check | Operator observation |
|---|---|
| ULN2003 indicators | Correct driver LED sequence |
| CW and CCW | Continuous rotation in both directions and direction changes during operation |
| FAST, SLOW and NORMAL | Speed adjustment and return to the normal setting worked |
| HOLD and START | Progression paused and resumed |
| STOP and RELEASE | Stop and release controls worked |
| STATUS and EXIT | Status display and console exit worked |
| Abrupt host termination | The motor physically stopped after the console was terminated without an explicit STOP command |

The abrupt termination test is distinct from graceful EXIT. The nominal two-second firmware lease is a software setting. No exact interval from communication loss to shaft stop was measured.

## Qualification limits

Supply current, long-duration thermal behavior, precise electrical timing, mechanical speed and exact communication-loss stopping latency remain unmeasured. The operator observations establish neither calibrated shaft position nor measured coil de-energization. HOLD energizes a phase and provides no independent mechanical retention guarantee. Loaded operation, independent mechanical retention and integrated physical elevator operation remain unqualified. Elevator motion authorization stays DENIED.
