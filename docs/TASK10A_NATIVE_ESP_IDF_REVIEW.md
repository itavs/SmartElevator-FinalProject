# Task 10A — Native ESP-IDF integration review

**Completed Task 10A review.** Evidence covers offline review and compile checks only. No production adoption, provisioning, hardware qualification, powered operation or Task 10B work is implied.

## Decision and scope

Use the existing [ESP32 project](../esp32/README.md) exclusively: ESP-IDF v5.5.6, ESP32-S3, C++17, FreeRTOS, allocation_core and allocation_transport, Wi-Fi/TCP, diagnostic and communication branches. Keep exceptions enabled and RTTI disabled as required by the shared code. No Arduino Core, PlatformIO or second firmware framework. Preserve the [allocation protocol](TRANSPORT_PROTOCOL.md), PC scheduling, passenger evidence, algorithms and [physical controller](PHYSICAL_CONTROLLER.md). The [execution interfaces](HYBRID_INTERFACES.md) remain a separate design.

**Recommendation:** retain the preview as an isolated test candidate. Do not integrate its fixture directly. It connects the real controller to a synthetic recorder. It does not connect an authorized physical visit to a measured device outcome.

Reviewed the five owner-supplied reference files and all entries in SmartElevator_IDF_Preview.zip (SHA-256 `6e91a7d110d8e2a8a9a2a3ef4968f9c8a4513c4f69c72deff58e011486399cf9`). The references are behavioral and electrical inputs. The archive, patch, test binary, SDK configuration, logs and build products remain outside version control.

## Owner pin contract and native equivalents

| Reference | Required mapping | IDF path and review |
|---|---|---|
| pin_map_EPS.txt and step_motor.txt | ULN2003 IN1 through IN4 on GPIO 5, 6, 7, 8 respectively | esp_driver_gpio, driver/gpio.h. Keep IN1 as bit 0. Half-step masks 1, 3, 2, 6, 4, 12, 8, 9 match the sketch. Advancing from index 0 requests 3 forward or 9 reverse. |
| servo_motor_door.txt | GPIO 4, 50 Hz, 14 bits. CLOSE 1000, CENTER 1500, OPEN 2000 microseconds | esp_driver_ledc, driver/ledc.h. Low-speed timer 0 and channel 0 are candidate reservations. Rounded duty counts 819, 1229, 1638 respectively. No automatic centering. |
| led_screen_distance_sensor.txt | I2C0 SDA 17, SCL 18, 100 kHz, 7-bit LCD1602 PCF8574T 0x27 and VL53L0X 0x29 | Replace Wire with esp_driver_i2c, driver/i2c_master.h. One bus, two device handles. Confirm identity and configuration beyond ACK. |
| pin_map_EPS.txt | Optional passive two-wire reed on GPIO 11, pull-up, active low to ground | GPIO input with qualification and debounce. LOW means contact closed. Map contact to door state only after calibration. A single inactive input cannot distinguish all door positions and wiring failure. Preview reserves the pin only. |
| control_mottor.py and HWCDC sketches | Host serial reference, 115200, configurable port | Existing UART0 console and optional native USB Serial/JTAG are distinct paths. esp_driver_usb_serial_jtag for explicit USB I/O or the appropriate IDF console/VFS. Native USB uses GPIO 19/20. Do not infer the port from COM6 or a previous USB-UART session. |

HX711 and seven-segment GPIO remain unassigned. No pin for XSHUT or sensor interrupt is assumed. The supplied map describes common ground, external 5 V actuator supplies and a shared 3.3 V bus. These are unqualified assumptions. Check actual motor, driver, servo and regulator ratings, startup/stall demand, module logic thresholds, backpack supply and pull-up rails, effective parallel resistance, grounding and reset states before authorizing any wiring. A 3.3 V label alone cannot establish LCD contrast, backpack operation or breakout compatibility. No power or pin-level tests occurred.

### Dependency assessment

- Replace micros/millis with monotonic esp_timer_get_time and explicit unit conversion. FreeRTOS queues or task notifications replace polling loops. Use deadline-based periodic wakeups for noncritical tasks. Evaluate esp_driver_gptimer for bounded phase scheduling with measured jitter. No timer interrupt should format logs, block, allocate, process TCP or access I2C.
- Replace Arduino String and serial polling, if a maintenance console is later authorized, with bounded line framing, length rejection, validated ranges and explicit session authority. Use the IDF log component for rate-limited diagnostics. Python threading and pyserial remain host concerns. The script reconnects automatically, sets DTR and RTS on opening, accepts arbitrary text and lacks correlated replies, expiry or confirmed stop on exit. It has no matching parser in the preview and cannot serve as a physical controller client. Never import indefinite rotation, START, TOGGLE or reconnect as motion authority.
- LiquidCrystal_I2C needs a native LCD1602 command layer and PCF8574T adapter. Confirm expander bit mapping, enable timing, backlight polarity, initialization and row padding. A small reviewed in-project adapter could avoid a third-party library. The SDK bus alone cannot drive this text display.
- VL53L0X.h needs a native ranging driver. Evaluate [STSW-IMG005](https://www.st.com/en/embedded-software/stsw-img005.html) with an IDF bus/time port or a reviewed compatible component after license, dependency, timing, memory and error-path review. Require identity, calibration, data-ready, quality, range status, timeouts and acquisition timestamps. Neither peripheral driver is supplied by the preview. No new package is needed for the compile checks. No dependency was installed.
- The sketch reads and refreshes together every second despite continuous ranging, a requested 20 ms budget and 200 ms timeout. Neither the budget nor its 0 and 2000 mm filters establish physical validity. The sketch's estimated RPM assumes 4096 steps per revolution. Neither that value nor the five-floor 150 mm synthetic fixture sets model geometry, direction, travel limits or steps per mm.

## Review findings before adoption

| Priority | Source in candidate | Finding and required change |
|---|---|---|
| Blocking for physical use | include/bench.hpp Recorder::tick and Bridge::process | One step at most per controller event, integer ms input multiplied by 1000, last time reset to the current event. The 1500 microsecond default and 250 microsecond increments cannot be delivered faithfully this way. With no event there is no watchdog progress. Replays or rejected commands can coincide with a tick. Separate authorized phase deadlines from command delivery, monitor missed deadlines, inhibit on invalid time and never burst late steps. |
| Blocking for physical use | Recorder::accept and inhibit | Holding is asserted on a request, including a same-floor stop that may have no energized phase. Zero mask on inhibit and retaining a prior phase on hold do not prove safe retention. A conversion overflow only locks the recorder and leaves the returned controller transition unchanged. Propagate failures, independently confirm rest and retention, require fresh recovery and reconcile phase after reset. |
| Blocking for physical use | idf_bench.cpp Fixture::write_phase | Four sequential pin writes do not ensure an atomic phase. Arbitrary allowed masks can skip order. The invalid-mask path tries zero without latching the fixture unavailable. A failed normal write ignores rollback failure. Establish exclusive ownership, explicit output gating, partial-failure handling, latched faults and independently reviewed stop/hold behavior before connecting loads. |
| High | Fixture::command_servo and disable_pwm | The helper accepts every whole microsecond from 1000 through 2000. Restrict the application to the three approved commands. Failed updates may leave an old command active. Validate position by independent evidence, detect timeouts and define resource release and fault handling. Stopping PWM is not door confirmation. |
| High | idf_bench.cpp Bus | Begin, attach, probe and end only. Probe can wait 50 ms. No ranging, LCD transfer, arbitration, removal tracking or stuck-bus recovery. Remove each attached device before deleting the bus. Bound retries and transaction duration and preserve unavailable samples. |
| High | bench.cpp and enable-bench.patch | Synthetic inputs supply link, protection, load, movement, limits and held state. No physical acquisition, execution transport, periodic control or output supervision. A failed test returns before the original branch. Keep test opt-in, isolated and free of actuator I/O. Never substitute synthetic facts into an operational profile. |
| Medium | component CMake and include/idf_bench.hpp | The public wrapper exposes I2C and LEDC headers while dependencies are private. Existing main includes only bench.hpp. Hide device headers behind private implementation or propagate required dependencies explicitly. Use conditional declared IDF component dependencies for consumers and keep driver registration separate from portable tests. |
| Medium | bench_tests/check.cpp | Four synthetic paths cover an upward visit with replay, missing door, watchdog interruption and emergency. The host check also examines bounds and duty conversion. Missing cases include reverse phase cycles, wrong phase, same-floor hold, invalid increments, jitter, restart, lost feedback, bus errors and partial driver failure. Compile success does not exercise assertions. |

## Proposed responsibility boundaries

Logical responsibilities may share tasks only after timing and ownership verification. No core affinity, scheduling priorities or control periods are approved here.

| Owner | Work and isolation |
|---|---|
| Allocation | Keep the shared engine and ordered allocation session. Consume only permitted online inputs. No GPIO, sensor waits, new routes or changes to dispatch eligibility. |
| Physical controller | One owner processes correlated visits, independent ticks and coherent observations. Validate boot, session, profile, operation, visit, plan revision and expiry. PC retains stop order and passenger authority. |
| Step scheduling | Single phase owner consumes bounded, expiring direction and rate requests. Cancel stale work on inhibit. Check deadline loss and direction reversal. Step count is commanded travel only. |
| Servo | Single LEDC writer gates authorized open/close and separately permitted center, reports driver outcome, waits for independent contact evidence outside the timing path. |
| Acquisition | A bus owner prioritizes scheduled ranging and bounded read-ready transactions. Keep separate sample ages for distance, weight, limits and contacts. Assemble coherent observations using conservative age, never restamp an old value as fresh. |
| Display | Independent slower refresh consumes latest labeled values. Coalesce changed characters into short bounded transfers on the shared bus and defer display work when sensing is due. Show missing/stale explicitly. |
| Communication | Keep current allocation Wi-Fi/TCP lifecycle. Isolate connection setup, socket waits and decoding from control. Route future execution work separately with bounded queues, correlation and independent heartbeat. |
| Diagnostics | Offload formatting and logging. Bound volume, count losses and protect sensitive data. Serial disconnect does not grant resumption. |
| Fault monitoring | Check clock, watchdogs, queue pressure, actuator faults and interlocks independently of allocation, sensor delivery and LCD. Preserve accepted work and report unavailable evidence. Require deliberate reconciliation before recovery. |

The current [controller](../include/smartelevator/physical_controller.hpp) requires valid motion, position, weight, limits, protection, emergency, holding, link and door evidence plus conditional encoder agreement. The supplied components cannot furnish all of them. No mapping from PWM to confirmed angle, distance to passenger identity or missing feedback to a safe default is permitted. Follow the [readiness register](PHYSICAL_READINESS.md). OD1–OD10 and T1–T8 remain open, including controller deployment, calibrated profiles, independent retention, emergency isolation, passenger evidence, clock mapping, fault policy and combined resource qualification.

## Offline evaluation method

- Starting point: SmartElevator-FinalProject main at `6c71d4b4b8b5fb6438f4a4490152d201f41536dd`. The five pending Task 9 paths did not participate in the firmware build. No change to the original EX3 repository.
- Exported only esp32, src, include and third_party/nlohmann_json from HEAD into ignored build/t10a. Unpacked the candidate there and checked the patch without using the repository index. The only patched paths inside the copy were esp32/CMakeLists.txt, esp32/main/CMakeLists.txt and esp32/main/main.cpp. The new component registers bench.cpp, idf_bench.cpp and the actual src/physical_controller.cpp. No alternate controller or allocation engine was introduced.
- Host compilation and link of bench_tests/check.cpp, bench.cpp and the original controller succeeded with GCC C++17, no RTTI, libstdc++ assertions and warnings as errors. The supplied shell script also runs its binary, so it was not invoked. No host self-test result is claimed.
- Used the existing [SDK activation](../esp32/README.md#reproduce-the-windows-firmware-build) with Python 3.12.10 and ESP-IDF v5.5.6. Component downloads disabled. Each variant used a separate build directory and fresh SDKCONFIG. No provisioned settings were loaded. The ON flag does not replace CONFIG_SMART_ELEVATOR_DIAGNOSTIC. If enabled it calls self_test before the selected original branch, so a provisioned communication build could still start networking after success.
- For reproduction in a fresh isolated copy, invoke the SDK's idf.py with `-C esp32 -B <absolute-build> -D IDF_TARGET=esp32s3 -D SDKCONFIG=<absolute-build>/sdkconfig -D SMART_ELEVATOR_BENCH_SELFTEST=<OFF-or-ON> build`. Only for the diagnostic variant seed its fresh sdkconfig with `CONFIG_SMART_ELEVATOR_DIAGNOSTIC=y`. Inspect compile_commands.json, the generated configuration, linker map, ELF symbols and application partition check. No flash or monitor step.
- Reference settings: 8 MB software layout, DIO 80 MHz, factory application at 0x10000 with 1,536,000 bytes, PSRAM disabled, 12,288-byte main stack, 100 Hz FreeRTOS tick. A 10 ms tick cannot pace the reference 1.5 ms step interval. UART0 at 115200 is primary, USB Serial/JTAG is configured for secondary output. Interactive USB input needs a deliberate console or driver choice.

## Compile and link results

All three ESP32-S3 builds linked offline. Sizes are actual padded application files, in bytes.

| Copied application branch | Self-test | Binary | Partition free | ELF evidence |
|---|---|---:|---:|---|
| Default communication | OFF | 1,304,736 | 231,264 | AllocationEngine::allocate and serveAllocator, no bench or controller |
| Communication | ON | 1,313,344 | 222,656 | Same allocation and transport symbols plus self_test and Controller::process |
| Allocation diagnostic | ON | 243,728 | 1,292,272 | AllocationEngine::allocate, embedded_fixture::exercise, self_test and Controller::process, no serveAllocator |

The OFF build uses the patched copy with the option disabled. No byte-identity claim against an earlier release. Both communication size reports show 118,719 bytes of static DIRAM. The 8,608-byte binary increase excludes actual hardware execution. Compile databases show 12 project C++ translation units with OFF and 15 with ON, including idf_bench.cpp. The final standard flag is C++17. The linker retained no Fixture or Bus methods in any application. Native wrappers compiled into the optional component archive but their calls were not exercised or required by the final link. Add a controlled link test for those interfaces before adoption.

Warnings include SDK header extensions, designated initializers and empty variadic logging arguments, including the candidate's ESP_LOG calls. Prefer explicit format arguments in future code. No build settings were weakened to suppress them. No test binary was executed, no firmware booted and no board, network session, heap, stack margin, scheduling jitter, GPIO level or real safety response was evaluated.

## Reference checks

ESP-IDF v5.5.6 [I2C master](https://docs.espressif.com/projects/esp-idf/en/v5.5.6/esp32s3/api-reference/peripherals/i2c.html), [LEDC](https://docs.espressif.com/projects/esp-idf/en/v5.5.6/esp32s3/api-reference/peripherals/ledc.html), [ESP Timer](https://docs.espressif.com/projects/esp-idf/en/v5.5.6/esp32s3/api-reference/system/esp_timer.html) and [GPTimer](https://docs.espressif.com/projects/esp-idf/en/v5.5.6/esp32s3/api-reference/peripherals/gptimer.html). Also checked the installed SDK's docs/en/api-guides/usb-serial-jtag-console.rst, ESP32-S3 soc_caps.h and usb_pins.h, driver headers and single-app large partition CSV.

**Review gate:** owner approval required for implementation, dependency selection and any hardware activity. No physical release or electrical qualification is recommended on compile evidence.
