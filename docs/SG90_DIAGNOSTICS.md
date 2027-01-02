# SG90 isolated diagnostics

**Tasks 10C.5 and 10D.5 are functionally complete for independent SG90 diagnostics.** Stages A and B used an isolated USB-only ESP32-S3. The operator subsequently confirmed physical servo movement through the Hardware Control Center. Elevator motion authorization stays **DENIED**. This is an unloaded component test with no door, car, passenger or allocation authority.

## Commands

Use [Hardware Control Center](HARDWARE_CONTROL.md) menu 2 after separate deployment approval. Raw UART commands use the prefix `SERVO ` at 115200 8N1. Menu HELP is local. UART `SERVO HELP` describes the firmware commands.

| Menu command | Effect |
|---|---|
| INIT | Claim the timer. Leave GPIO4 unrouted. Repeating INIT leaves the current state unchanged, including any active PWM. |
| CLOSE | Request 1000 us, 819 counts. |
| CENTER | Request 1500 us, 1229 counts. |
| OPEN | Request 2000 us, 1638 counts. |
| TOGGLE | Request OPEN after CLOSE. Otherwise request CLOSE, including after CENTER and on the first toggle. |
| STATUS | Report the driver state and active command if present. Physical door position is always unknown. |
| STOP or RELEASE | Request PWM shutdown and resource release. After success, another INIT is required. Repetition is harmless. |
| BACK or EXIT | Attempt release and leave the menu or console. Ctrl+C and EOF in this menu also attempt release. |

The Arduino reference supplies the endpoint convention. Startup centering is deliberately omitted. Neither boot, menu selection nor reconnect commands a position. Use explicit positions only after INIT. Arbitrary pulse widths and angles are unsupported. Even a confirmed command says nothing about travel, retention or end stops.

## Ownership and failure handling

Only the component image links this driver. The [template](../config/esp32_hardware.template.json) fixes GPIO4, low-speed LEDC timer 0 and channel 0. CMake checks the allocation and rejects duplicate device pins on GPIO4. One serialized UART task owns the private adapter. The backend rejects a second claim and checks pin reservations before routing. Exclusive timer and channel use is a build invariant. Recheck it before introducing other LEDC clients.

The timer runs at 50 Hz with 14-bit resolution. Round pulse microseconds times 16384 divided by 20000 to the nearest count. The first position command attaches the output. Later commands update duty. Release stops the channel with idle low, disconnects the pin, disables output with pull-down and pauses and deconfigures the timer. The IDF GPIO reservation helper is private to the pinned SDK. Review it when upgrading. No whole-peripheral reset is required.

End LCD and stepper use before INIT. An attached or faulted LCD and a running, holding or faulted stepper block initialization. A servo claim inhibits stepper starts and LCD transactions. A driver error attempts cleanup and latches the claim until a successful explicit release. If cleanup fails, treat output as unknown, isolate power and investigate. A stopped waveform provides no independent mechanical brake.

After the firmware acknowledges a position, the host sends `SERVO RENEW` every 500 ms. If a renewal reply is missing for 800 ms, the host requests release. Raw UART users without renewals get a bounded session. A new position or accepted renewal refreshes a 2 s lease. Status and INIT never refresh it. The terminal polls at about 50 ms during idle active output and checks expiry before dispatch. Interrupted input, framing errors and oversized lines request release. A disconnected host cannot confirm release. Task stalls and hardware faults can defeat software timing. No physical stopping deadline is established.

## Initial software verification

[Host tests](../tests/servo_tests.cpp) exercise pulse counts, ownership, interlocks, malformed input, expiry, fault recovery and lifecycle with fake peripherals. [Console tests](../tests/test_hardware_control.py) use a simulated serial port. Compilation and generated image checks provide no evidence of a physical waveform, actual shaft travel, supply capacity, runtime memory margin or loss-of-link stopping time.

During initial software review the headless suite passed 32/32 and the Qt-enabled suite passed 36/36. Both include 75 servo checks, 81 diagnostic command assertions, 762 LCD assertions and 16,866 stepper assertions. The Python console suite passed all 13 tests. These runs did not open a physical serial port.

### Initial offline build review

The initial conditional LEDC dependency omitted the driver header during ESP-IDF dependency expansion. The corrected build declares dependencies up front and selects the SG90 sources only for component diagnostics. Offline checks found valid image checksums and validation hashes for all three ESP32-S3 builds with ESP-IDF v5.5.6. The partition tables matched the prior component build. Symbol inspection found the servo implementation only in the component image and the allocation engine only in the two allocation images.

| Configuration | Application binary bytes | Static D/IRAM bytes |
|---|---:|---:|
| Communication | 1,304,720 | 118,719 |
| Allocation diagnostic | 235,232 | 56,739 |
| Component diagnostics | 290,096 | 65,207 |

Against the [prior label revision](HARDWARE_CONTROL.md), component diagnostics grew by 13,200 binary bytes and 1,116 static D/IRAM bytes. The smallest application partition has 81% free in this build. The application file SHA-256 for the image deployed in stage A is `11e143ac74ced3a7070105487a2f512ca6cf3fdcf44df76bf10d431c6e32aec5`. Recheck the actual binary before any approved deployment as build metadata can change.

## Task 10D.5 isolated results

The approved 290,096-byte application above was written at 0x10000 on an isolated ESP32-S3 revision 0.2. Readback matched the application byte for byte. The first 64 KiB (bootloader, partition table, NVS and PHY) and all bytes after the application through 0x5FFFF matched the pre-write read, including the final 720 bytes of the last affected sector. The remaining flash was outside the erase/write range. Both recovery backups matched their recorded digests. The expected boot warning reported 16 MiB physical flash with an 8 MiB image header. No unexpected resets, watchdog events or brownouts were seen.

The actual UART and scripted Control Center sessions showed released startup, silent menu entry, rejection before INIT, readiness without a commanded pulse, repeated INIT and RELEASE, all three requests, reference toggling, STOP, HELP and release on BACK, EXIT and injected KeyboardInterrupt. Seven renewal replies were captured. After abrupt port closure without STOP or RELEASE, a passive listener captured local expiry and release. A stale renewal was rejected. Reconnection did not reactivate PWM.

Servo ownership blocked stepper start and LCD INIT and PROBE without changing the servo request. Active stepper operation blocked servo INIT. Unavailable menus remained blocked. The reverse case with an attached LCD has host test coverage only. The final state was servo and stepper released, LCD inactive, motion denied and port closed.

| UART sample | Free internal bytes | Minimum free bytes | Largest block bytes | Terminal stack watermark bytes |
|---|---:|---:|---:|---:|
| Startup | 362108 | 362108 | 303104 | 9840 |
| Before repeated cycles | 361940 | 361940 | 303104 | 9472 |
| After 100 INIT, position and RELEASE cycles | 361940 | 361940 | 303104 | 9472 |

The initial 168-byte difference did not grow across the sampled cycles. No long-duration or electrical qualification is implied.

## Operator-confirmed movement

The operator confirmed successful SG90 command tests and observed physical movement through menu 2 of the Hardware Control Center. This is a separate observation from the USB-only lifecycle and lease tests. No per-command angle, measured PWM trace, current reading, thermal data or physical disconnect response was supplied. The inventory records historical bench evidence only. A command acknowledgement never establishes actual door position.

The owner deferred physical positioning and independent calibration of CLOSE, CENTER and OPEN until elevator assembly. Servo mounting, horn orientation, door linkage geometry and independent door-position feedback remain open. Verify actual travel, electrical PWM, supply current, long-duration thermal behavior and physical response to communication loss separately before relying on the assembly.

## Angular targets and future calibration

| Command | Intended absolute angle | Relative to CENTER | Provisional microseconds |
|---|---:|---:|---:|
| CLOSE | 0 degrees | -90 degrees | 1000 |
| CENTER | 90 degrees | 0 degrees | 1500 |
| OPEN | 180 degrees | +90 degrees | 2000 |

The 180-degree span is a design target. No angle has been measured. The deployed image has fixed setpoints and cannot sweep or calibrate over UART. For separately approved future builds, adjust devices.servo.pulseUs.close, center and open independently in the hardware template. The updated build check requires integer microseconds with 1000 <= close < center < open <= 2000. Eleven isolated configuration checks covered independent changes, a narrow span, malformed values, range and ordering. Default settings produced an identical header. The build-time calibration check was updated after deployment. The board retained the same firmware. No calibration commands were added.

At the assembly stage, start at CENTER with an unloaded, unobstructed shaft. Measure neutral first. Approach each side separately in small approved increments using reviewed narrower settings rather than jumping to either default endpoint. Each changed configuration requires a reviewed build and separate deployment approval. Record the actual angle and pulse independently. Stop before contact, binding or abnormal current. If safe travel falls short, record the achieved span without widening the envelope or forcing the mechanism. Defer TOGGLE until both endpoints are verified.

## Closure build and evidence boundary

All three fresh ESP-IDF v5.5.6 closure builds passed offline image validation and retained the static D/IRAM figures in the initial table. The communication and allocation diagnostic binary sizes were unchanged. Only Component Diagnostics linked the servo driver. SDK header warnings and existing variadic macro warnings in the allocation modes remain.

The closure Component Diagnostics image was built offline and was **not flashed**. Its application SHA-256 is `7fe7fc6a09f4ab2bb8a2d66cd6e5a5794be353d4c1323f6b3c165c7344589d19`. It occupies 290,128 binary bytes, 32 more than the stage A build, with the same 65,207 static D/IRAM bytes. Checksums and partition compatibility were checked offline. The generated servo settings are byte-identical. The final inventory records operator-confirmed servo bench history and an available but untested 5161AS. Its wiring, pin mapping, resistors and operation remain unverified. The deployed image retains both earlier labels.

Fresh closure runs passed 32/32 headless and 36/36 Qt-enabled CTest entries, including all 16 remote GUI cases with no skips. Both builds passed the dedicated servo (75 checks), stepper (16,866), LCD (762) and terminal (81) suites. All 14 Python console tests and 11 isolated configuration checks passed. These are offline results. No serial connection or hardware operation was used for closure.

The updated console shows the relative targets and distinguishes historical movement from live detection. The build checks accept independently configurable setpoints within the existing limits. No default pulse, runtime servo command or authorization changed at closure. The isolated UART measurements apply to the deployed image only.

## Verification procedure and outstanding checks

The historical plan below is retained for repeatability. Only the isolated results and subsequent operator observations above are established. Instrumented checks and mechanical calibration remain open.

1. Obtain separate deployment authorization. With only USB connected, verify board identity, security, backups, bootloader, partition layout and approved component image hash following the [deployment gates](COMPONENT_DIAGNOSTICS.md). Require verified readback before testing.
2. Still isolated, check boot, HELP, SYSTEM STATUS, COMPONENTS, MEMORY and SERVO STATUS. Require release at startup, motion denied, no automatic centering, no position before INIT and no replay on reconnect. Exercise repeated INIT and RELEASE.
3. After instrument approval and without a motor, observe GPIO4 at startup and INIT. Check the period and all three widths independently, then verify release on STOP, menu exit and loss of renewals. Record measured timing separately from command acknowledgements.
4. Require owner confirmation and the [electrical checks](ELECTRICAL_INTEGRATION.md#servo) before connecting an unloaded SG90. Verify actual supply and signal compatibility, a common reference and independent power isolation. Keep other components disconnected. With clearance confirmed, start at CENTER and authorize endpoints individually before TOGGLE. Stop for unexpected motion, obstruction, heating, resets or abnormal current.
5. Compare visual observations with command logs, repeat release and reinitialization, record heap and stack readings and check reconnection without replay. Finish released and isolated. Keep logs private. None of these checks authorizes loaded or integrated operation.
