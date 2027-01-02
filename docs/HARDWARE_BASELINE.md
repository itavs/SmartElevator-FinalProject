# Task 10A hardware baseline

**Approved and complete at the planning level.** The owner selected native ESP-IDF as the sole firmware platform. Hardware candidates are unqualified. This record assigns no new pins, sets no operational thresholds and authorizes no device access. See the [isolated build review](TASK10A_NATIVE_ESP_IDF_REVIEW.md), [requirements impact](HARDWARE_REQUIREMENTS_IMPACT.md) and [integration plan](PRE_MECHANICAL_INTEGRATION_PLAN.md).

## Evidence and scope

| Owner input | Engineering use | Boundary |
|---|---|---|
| pin_map_EPS.txt | Connections, common ground, supply assumptions and contact polarity | No electrical verification |
| step_motor.txt | Half-step order, direction and interval controls | No continuous rotation or automatic resume authority |
| servo_motor_door.txt | Pulse conversion and requested endpoints | No startup centering or proof of movement |
| led_screen_distance_sensor.txt | Shared bus and continuous ranging reference | Separate measurement deadlines from the one-second display example |
| control_mottor.py | Host console behavior, reconnect and serial assumptions | No compatible production command parser or permission to connect |
| SmartElevator_IDF_Preview.zip | Compile and link evidence for the original controller and synthetic bridge | Recorder and fixture remain isolated, no runtime evidence |

Keep ESP-IDF v5.5.6, ESP32-S3, C++17 and FreeRTOS. Preserve allocation_core, allocation_transport, Wi-Fi/TCP, diagnostic and communication modes, existing EX3 contracts and standalone operation. Arduino sketches inform behavior only. Neither Arduino Core nor PlatformIO is part of this design.

## Task 10G preliminary mechanical baseline

The owner reports an existing shaft and cabin with an SG90 mounted on the cabin roof. The remaining components have yet to be installed. Mounting alone establishes neither door position nor working linkage.

| Source | Quantity | Planning value |
|---|---|---|
| Owner, approximate | Shaft height, width, depth | 760 mm, 238 mm, 210 mm respectively |
| Owner, approximate | Cabin depth | 200 mm |
| Visual estimate only | Cabin width | 180-200 mm |
| Visual estimate only | Cabin height | 230-260 mm |
| Owner, nominal design | Floor labels and positions | 0 at 0 mm, 1 at 200 mm, 2 at 400 mm |
| Nominal design | Landing spacing and total travel | Two 200 mm intervals, 400 mm total |

This replaces the earlier five-landing physical assumption. The [non-operational template](../config/physical_elevator.template.json) records only the nominal floor map. Zero is a planning reference. Neither the sensor datum nor the starting floor has been established. The 400 mm span excludes stopping margins and cannot define travel limits. No dimension is a calibrated operational measurement or proof of clearance.

The owner retains control of mechanical design, component placement, lifting mechanism and assembly. Verify the actual cabin envelope including roof hardware, linkage and wiring throughout travel before approving clearances. Independent retention, limit protection and calibration remain open. Physical motion remains **DENIED**.

Retain an explicit configurable height for each floor, datum, orientation, travel bounds, tolerances, transmission, steps per unit, directional compensation, acceleration, payload, sensor transforms and calibration revision. No fixed gear ratio, lift geometry or capacity is selected. The [four-floor regression fixture](../examples/hybrid-config.json) and [mock profile](../config/physical_elevator.mock.json) stay unchanged. Earlier four-floor and geared DC motor proposals remain historical options, not constraints on the physical design.

## Owner-supplied electrical assumptions

- 28BYJ-48 through ULN2003, IN1 to IN4 on GPIO **5, 6, 7, 8** in that order. External 5 V driver supply and common ground are reference assumptions. Confirm winding variant, driver input compatibility, losses, current, reset behavior and supply limits before any bench approval.
- SG90 signal on **GPIO 4**, 3.3 V logic, external 5 V supply subject to exact model ratings and common ground. LEDC low speed at **50 Hz, 14 bits**. Commands 1000, 1500 and 2000 microseconds correspond to counts 819, 1229 and 1638. The original reference labels the endpoints 0 and 90 degrees. The later [project targets](SG90_DIAGNOSTICS.md#angular-targets-and-future-calibration) supersede those labels for assembly planning and remain unmeasured. Verify direction, travel, clearance, signal thresholds and stall demand independently.
- Shared I2C master at **100 kHz**, SDA **17**, SCL **18**, LCD1602 with PCF8574T **0x27**, CJVL53L0XV2 with VL53L0X **0x29**, both 7-bit. The map assumes 3.3 V module supply and bus logic, common ground, XSHUT and GPIO1 unconnected. Verify each breakout's supply, onboard regulation, pull-up rail, combined resistance, rise time, LCD logic and contrast. Do not assume a 5 V backpack is directly compatible.
- Optional passive two-wire reed on **GPIO 11** to ground, internal pull-up, active low. Contact open reads HIGH and contact closed reads LOW. No external supply or resistor is assumed for the passive contact. Contact closure alone does not establish door orientation.
- HX711, seven-segment display and status LED GPIO remain unassigned. No limit, protection or emergency inputs have been allocated here. USB Serial/JTAG uses GPIO 19/20. The sketches' HWCDC COM6 at 115200 is a host example. The current build uses UART0 at 115200 with secondary USB output. No fixed host port or new control channel is approved.

## Future adapter readiness

These are responsibility boundaries for later implementation. All real outputs must remain inhibited on startup. Validate profile and ownership first, report readiness per device and require explicit activation. Each observation needs source, acquisition time, quality and calibration identity. Report driver errors separately from measured outcomes. A device marked absent cannot supply a required fact.

| Device and maturity | Owner and proposed interface | Initialization and diagnostic evidence | Invalid state and calibration gate |
|---|---|---|---|
| 28BYJ-48 / ULN2003, recorder and GPIO wrapper only | Phase owner accepts bounded motion authority, cancellation and inhibit. Reports issued phase and deadline misses. | Verify output gate and phase mapping while inhibited. Report write and timing failures. | Latch partial write, expired work or unknown phase. Confirm direction, step conversion, reversal, ramp and independent retention. |
| SG90, PWM wrapper only | Servo owner accepts authorized pulses and reports command status. | Reserve LEDC resources without unsolicited movement. Record requested pulse and driver status. | Reject other pulses. Expire missing feedback. Calibrate allowed endpoints and contact mapping. |
| VL53L0X, bus wrapper only | Range service requests ready samples from the bus owner and publishes distance and status. | Identify device, check initialization and calibration, record range status, age and timeout count. | Missing, implausible or stale range inhibits required motion. Verify datum, floor zones and uncertainty against an independent reference. |
| LCD1602 / PCF8574T, bus wrapper only | Display service submits small changed regions to the bus owner. | Verify backpack mapping, initialization, contrast and backlight. Count NACKs and dropped refreshes. | Degrade display on failure. Never block sensing or turn old values into current readings. |
| HX711 / load cell, interface pending | Load service publishes raw and calibrated mass with quality. | Verify part, gain, data readiness and tare. Record saturation, drift and sample age. | Reject missing, stale or uncalibrated data. Establish reference masses, capacity scaling and overload threshold. |
| Seven-segment, optional presentation | Indicator owner renders the latest confirmed floor or unknown state. | Identify driver, polarity, digit count, current budget and refresh method. Count update failures. | Blank or indicate unknown on invalid data. No position authority. |
| Reed, optional contact | Input owner reports timestamped contact and stability. | Verify passive type, polarity, mounting and debounce. Track bounce and contradictory transitions. | Treat ambiguous or missing evidence as unconfirmed. Determine complementary evidence for both endpoints. |
| Status LEDs, optional presentation | Indicator owner consumes controller and fault summaries. | Verify polarity, current limits and startup indication. Report unavailable channels. | Suppress misleading status. No LED can acknowledge a fault or authorize motion. |

## Firmware capacity

The [preview record](TASK10A_NATIVE_ESP_IDF_REVIEW.md#compile-and-link-results) is compile-only evidence. Existing binaries were checked again by file length. The board is the owner-identified N16R8 with 16 MiB Flash and 8 MiB PSRAM. The current 8 MiB Flash setting, DIO 80 MHz and large single-app layout are unchanged. The application slot starts at 0x10000.

| Build | Application bytes | Free in 1,536,000-byte slot |
|---|---:|---:|
| Communication, preview disabled | 1,304,736 | 231,264 |
| Communication, synthetic check enabled | 1,313,344 | 222,656 |
| Diagnostic, synthetic check enabled | 243,728 | 1,292,272 |

The 8,608-byte communication delta excludes unreferenced hardware wrappers removed by the linker. The diagnostic size cannot predict combined deployment.

| Resource | Evidence and decision |
|---|---|
| Flash and partition | Total storage includes bootloader, table and data. Increasing the configured Flash size alone does not enlarge an application slot. |
| Internal RAM | Both communication builds report 118,719 bytes static DIRAM. This is not a runtime free-memory measurement. |
| Heap | Measure minimum free internal heap, largest suitable block, allocation failures and fragmentation under combined traffic. |
| Task stacks | Main stack configured at 12,288 bytes. Historical minima of 480 and 4,464 bytes belong to different allocation builds. Measure each task again, including worst-case diagnostics and errors. |
| PSRAM | Disabled. A future review may consider noncritical bulk storage after validating board mode and cache restrictions. Keep deadline-sensitive state and ISR data in suitable internal memory. PSRAM cannot expand the app slot. |

**Expansion choices for later review.** Retain the present layout until a fully linked image and growth budget justify migration. A larger single factory slot could fit within the existing 8 MiB range subject to actual data-region checks. If more storage is required, evaluate an explicit 16 MiB Flash configuration with a reviewed custom layout. If rollback becomes a requirement, compare two independently sized OTA slots and OTA metadata. The installed two-OTA large example has 1,700 KiB per slot, giving 427,456 bytes of arithmetic margin per slot for the preview communication image. It changes the data layout and is not a drop-in update. OTA is not required by this review.

Before any migration, compare actual and proposed offsets, preserve NVS and other data, verify alignment, bootloader compatibility, rollback and recovery, and obtain separate backup and write approval. No table or SDK setting was changed. See the ESP-IDF v5.5.6 [partition guide](https://docs.espressif.com/projects/esp-idf/en/v5.5.6/esp32s3/api-guides/partition-tables.html) and [external RAM constraints](https://docs.espressif.com/projects/esp-idf/en/v5.5.6/esp32s3/api-guides/external-ram.html).
