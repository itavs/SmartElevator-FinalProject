# Interactive hardware control center

**Tasks 10C.6 and 10D.6 are functionally complete for unloaded bench diagnostics.** The stepper firmware was deployed and tested. Tasks 10C.5 and 10D.5 are functionally complete for [independent servo diagnostics](SG90_DIAGNOSTICS.md#operator-confirmed-movement). The operator confirmed command tests and physical movement. Menu 2 and the closure inventory display historical evidence without probing the servo. Physical response to communication loss remains open. Calibration is deferred to assembly. [Bench verification](#bench-verification) distinguishes board responses from operator observations. Elevator motion remains denied. This milestone grants no permission for lifting, combined powered testing or unattended operation.

## Launch after approval

From the repository root, use the existing ESP-IDF v5.5.6 Python 3.12 environment with pySerial. No Arduino Core, PlatformIO, Qt or additional installation is required. Close other serial monitors first. Check the actual port. The native console uses UART0 with the CH343 bridge and 115200 8N1.

PowerShell:

```powershell
& "$HOME\esp\tools-v5.5.6\python_env\idf5.5_py3.12_env\Scripts\python.exe" -B .\tools\hardware_control.py --port COM7 --baud 115200
```

CMD:

```bat
"%USERPROFILE%\esp\tools-v5.5.6\python_env\idf5.5_py3.12_env\Scripts\python.exe" -B tools\hardware_control.py --port COM7 --baud 115200
```

Both flags are optional and default to the values shown. Use --help for offline usage. Port open confirms host access only. Check 8, PING, VERSION, SYSTEM STATUS and COMPONENTS first. A previous image may have the same Git version string. Confirm deployment by verified image hash and the STEPPER RENEW entry in firmware HELP before relying on lease behavior.

## Operator reference

Select a number and press Enter. Commands ignore case except LCD payloads. HELP prints the current menu. BACK returns to selection. EXIT, 0, EOF and Ctrl+C close the console. RECONNECT explicitly opens a new connection after failure. It returns to selection without replay. Leaving the stepper menu attempts STOP followed by RELEASE. Leaving the servo menu requests SERVO RELEASE, including on exit or keyboard interruption. Console exit elsewhere retains stepper cleanup. These writes cannot confirm isolation. If disconnected, check hardware before reconnecting.

| Menu | Commands and meanings |
|---|---|
| 1 Stepper | CW and CCW start or change nominal direction. START resumes the last continuous direction (initially CW). FAST shortens and SLOW lengthens the interval by 250 us. NORMAL resets to 1500 us. STATUS shows state, phase count, configuration and estimated RPM. |
| 1 Stepper controls | HOLD retains an already energized phase. STOP cancels and requests low. RELEASE requests low and clears a latch on successful cleanup. STEP FWD or STEP REV followed by count (1-256) and optional interval retains [bounded behavior](STEPPER_DIAGNOSTICS.md). |
| 2 Servo (bench tested) | INIT with no pulse, CLOSE 1000 us, CENTER 1500 us, OPEN 2000 us, TOGGLE from CLOSE to OPEN and otherwise to CLOSE, STATUS for commanded pulse only, STOP or RELEASE to stop PWM and release resources. GPIO4, 50 Hz, 14 bits. No automatic centering or door position evidence. |
| 3 LCD | PROBE checks ACK, INIT initializes, TEST alternates patterns, LINE1 text and LINE2 text write 1-16 printable ASCII characters, CLEAR blanks, BACKLIGHT ON or BACKLIGHT OFF requests light, STATUS inspects, DEINIT releases. One separator follows LINE1 or LINE2. Additional spaces are payload. |
| 4 Distance (temporarily unavailable) | PROBE, INIT, READ, START, STOP, INTERVAL ms (default 1000), LCD ON, LCD OFF, STATUS, DEINIT. Future continuous VL53L0X acquisition publishes samples independently of serial reporting and optional LCD refresh. Preserve mm and cm, timeout and out-of-range outcomes. The prototype's 20 ms budget, 200 ms timeout and 1-2000 mm window require driver verification. |
| 5 Magnetic (pending) | READ active-low GPIO11 contact with pull-up, START or STOP monitoring, STATUS. |
| 6 Weight (unavailable) | PROBE readiness, INIT, READ, TARE zero, CALIBRATE against reference, START or STOP reporting, STATUS, DEINIT. Both HX711 and load cell are absent. |
| 7 Seven segment (5161AS available, untested) | Reserved menu. All operations remain blocked. Wiring, pin mapping, resistors and physical operation are unverified. |
| 8 System | PING connection, VERSION build, SYSTEM STATUS authorization, SYSTEM INFO platform, MEMORY heap and terminal stack, UPTIME microseconds, COMPONENTS inventory, GPIO MAP reservations. |

The [menus](../tools/hardware_menus.py) reject unsupported operations locally. Extend a reserved menu only after its native driver and validation are approved. The stepper requires a released LCD registration. End LCD and stepper sessions before servo INIT. After a position acknowledgement the console renews servo PWM every 0.5 s. Missing renewal replies trigger a release request after 0.8 s. The firmware checks a separate 2 s lease. Release cannot confirm mechanical stopping. Keep peripherals physically isolated for individual tests. See the [electrical gates](ELECTRICAL_INTEGRATION.md).

Example inputs for separate future sessions, without implied results:

```text
8
PING
SYSTEM STATUS
BACK
3
INIT
LINE1 Lift A
LINE2 Floor -1
DEINIT
EXIT
```

```text
1
STATUS
CW
FAST
SLOW
NORMAL
HOLD
START
STOP
RELEASE
BACK
EXIT
```

Enter commands individually under supervision. Verify actual direction with the operator. Do not paste sequences or leave coils energized. HOLD is neither position feedback nor a brake.

## Protocol and failure handling

The [Python client](../tools/hardware_control.py) reads asynchronously while the operator types. It writes ASCII lines to one port, prefixes component commands with STEPPER, SERVO or LCD and sends system commands directly. Native HELP, STEPPER HELP and SERVO HELP list commands. No activation occurs on opening. Only the opt-in diagnostics firmware changes. The simulator, allocation protocol and physical controller do not participate.

The [state machine](../esp32/main/diagnostics/stepper.cpp) owns continuous stepping on ESP32. CW increases and CCW decreases the eight-phase index modulo eight, starting from cursor zero at boot. Speed changes keep the pending phase deadline and update subsequent spacing. Reversals take the adjacent phase at the next tick without a ramp. The counter saturates at the unsigned maximum independently of the phase cursor. Estimated RPM is 60000000 / (4096 x interval_us), based on nominal gearing and the selected 1000-10000 us interval. It does not measure speed, torque or travel. Bounded and continuous commands cannot take over one another.

An explicit continuous start grants two seconds. After a running response the host sends STEPPER RENEW approximately every 500 ms, including during HOLD. An acknowledgement is due within 800 ms or the client requests STOP and RELEASE. Renewals alone cannot start or revive a sequence. On expiration the timer requests low, stops and latches expired. A late renewal is rejected. Invalid serial framing cancels active work. Excessive callback delay, GPIO or timer failure can also stop progression. Inspect the hardware before clearing a fault. Restart requires an explicit command. A hung timer task or power fault can defeat software shutdown. Keep independent power isolation available.

## Software checks

Build the [three firmware configurations](COMPONENT_DIAGNOSTICS.md#build-selection) in separate fresh directories. Run the host CTest suites and, separately, `python -B tests/test_hardware_control.py -v` with Python 3.10 or newer. The [console tests](../tests/test_hardware_control.py) use simulated serial I/O. The [servo tests](../tests/servo_tests.cpp) exercise PWM requests and interlocks with simulated devices. The [phase tests](../tests/stepper_tests.cpp) inject a clock and output adapter. Neither measures an electrical signal.

## Bench verification

**Isolated ESP32-S3.** Application readback matched the 276,816-byte image identified below. The first 64 KiB, including the bootloader, partition table and NVS, remained unchanged. The 16 MiB board reported the configured 8 MiB image size. With no peripherals attached, startup reported idle and zero phase commands. Console checks covered all eight menus, unavailable-device rejection, system queries, continuous and bounded commands, both interval limits, BACK, EXIT and the SIGINT shutdown path. The count stayed fixed during HOLD and advanced after START.

Closing the serial link without STOP during rotation and separately during HOLD produced `expired` on reconnection. The count remained fixed and late renewal was rejected. The firmware requests low outputs on expiration. No voltages or shaft behavior were observed in these isolated tests. The last reported state was released with elevator motion denied. Free internal heap changed from 363,188 to 363,152 bytes and remained stable in subsequent samples. The terminal task stack watermark ended at 9,304 bytes. These observations cover the isolated session only.

**Manual hardware observations.** The operator confirmed the [unloaded motor checks and stop after abrupt console termination](STEPPER_DIAGNOSTICS.md#operator-confirmed-continuous-operation) and [10/10 LCD regression checks](LCD1602_DIAGNOSTICS.md#hardware-control-center-regression). These are separate functional observations. No manual session timestamps, raw serial transcripts or instrument readings are inferred.

**Status labels.** The motor menu records the operator-confirmed unloaded result. In the updated firmware, COMPONENTS identifies the LCD and stepper as `bench tested (operator history)`. The `driver present` label refers to software. Initialization, faults and enablement describe driver state. No live presence test or qualification follows from that history. The board used for the observations above still has the earlier labels. Use this record for the completed scope and the [remaining qualification limits](STEPPER_DIAGNOSTICS.md#qualification-limits) before planning further work.

## Offline build and software results

Closure regression passed 31/31 headless entries. During concurrent firmware builds, the first Qt run passed 34/35 entries. CTest stopped `qt_remote_tests` at the 30-second limit (30.36 seconds reported). After the builds, the same test passed alone in 24.91 seconds. The full rerun passed 35/35, including the remote test in 18.81 seconds (16 internal passes, no skips). The limit and code were unchanged. The cause of the initial timeout is unconfirmed.

Before the status corrections, both host configurations passed 19 command cases (71 checks) and 12 LCD cases (762 checks). The stepper suite passed 20 cases (16,861 checks), including 5,000 continuous phase writes with renewals. Eight Python tests passed separately. A host-only bridge between the client and C++ parser exercised renewal, direction change, a stationary count during HOLD, resume and expiration after simulated link loss. Both shell launch forms were checked offline with --help. The separate bench run exercised the interactive console.

| Closure build before label corrections (ESP-IDF v5.5.6) | Application bytes | Static D/IRAM bytes |
|---|---:|---:|
| Communication | 1,304,720 | 118,719 |
| Allocation diagnostic | 235,232 | 56,739 |
| Component Diagnostics | 276,816 | 64,091 |

The deployed Component Diagnostics application SHA-256 was `29bdccc280f97d055778126610f58ee9905a9547f20bf58abd72e40e644f457c`. The image checksum and validation hash passed offline. All three partition tables matched the bounded build. SDK header warnings and existing variadic macro warnings in the allocation modes remain. The closure regression used no hardware. Rebuilds can have different hashes from the deployed image. Closure builds passed image checksum and validation hash checks in all three modes. Symbol inspection found the stepper and LCD implementations only in Component Diagnostics and the allocation engine only in the other two modes.

### Status corrections before publication

Nine Python tests passed. In both headless and Qt builds, the affected command, LCD and stepper suites passed 81, 762 and 16,866 checks respectively. The corrected Component Diagnostics image built with ESP-IDF v5.5.6 (276,896 application bytes, 64,091 static D/IRAM bytes). Its image checksum, validation hash and partition table checks passed offline. The inventory and menu corrections do not change stepping or controller behavior. This label revision was not flashed. The measurements and operator observations above refer to the previously deployed build.
