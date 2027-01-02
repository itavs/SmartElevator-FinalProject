# Task 10B — Hardware configuration and incremental verification

**Task 10B approved and complete for planning only.** No firmware integration, component tests or wiring have been performed in this milestone. The [hardware baseline](HARDWARE_BASELINE.md), [SRS impact](HARDWARE_REQUIREMENTS_IMPACT.md) and [native review](TASK10A_NATIVE_ESP_IDF_REVIEW.md) remain the design basis. See the [GPIO ledger](ESP32_GPIO_MAP.md), [electrical plan](ELECTRICAL_INTEGRATION.md) and [pre-mechanical plan](PRE_MECHANICAL_INTEGRATION_PLAN.md).

## Single source and authority

The [hardware template](../config/esp32_hardware.template.json) is a separate, versioned planning artifact for bindings. It is neither an EX3 SimulationConfig nor a replacement for the six groups of the [physical profile](HYBRID_INTERFACES.md). The separate filename avoids changing either existing loader. A future approved physical revision could resolve execution.bindings to an immutable, validated hardware record by identifier, revision and digest. Do not add those keys to the present service contract. Only the hardware record owns pin and peripheral numbers. The documents show derived views for review.

Keep elevator identity, floor map, transmission, load capacity, protection thresholds and calibration values outside the wiring template. The [Task 10G baseline](HARDWARE_BASELINE.md#task-10g-preliminary-mechanical-baseline) supplies the [physical template](../config/physical_elevator.template.json) revision 2 with nominal positions of 0, 200 and 400 mm for floors 0, 1 and 2. The template remains unverified and non-operational. Cabin dimensions require confirmation. Mass, drum or other lifting mechanism, step conversion, final mounting, retention, protection and calibration remain open. Keep the [four-floor fixture](../examples/hybrid-config.json) and [synthetic bindings](../config/physical_elevator.mock.json) unchanged.

| Profile element | Interpretation |
|---|---|
| kind, version, revision | Template-only type, format 1.0, revision 1. Never accepted for runtime operation, even if renamed or edited. |
| board and firmware | Confirmed target and approved platform. Unknown carrier details and mux claims remain null. |
| resources and devices | Central owner references and fixed or proposed bindings. Unspecified availability is null. Only the previously confirmed board is marked confirmed. |
| optional | A true flag makes this implementation dispensable. Omission of the flag describes a baseline candidate, not a universal prerequisite for every diagnostic. |
| availability | Confirmed means owner or photographic evidence of possession only. Unavailable explicitly excludes the load cell and HX711. Null requires matching photographs or separate owner confirmation. Prototype source, pin lists and successful builds do not prove possession. |
| enabled | False for all candidate devices. Optional, present, selected and verified are independent concepts. |
| activation | Global denies for operation, hardware, outputs and motion. Unverified calibration and electrical status. No evidence reference. |
| requiredForPhysicalService | Null entries are unresolved mandatory functions. They block operational readiness regardless of optional device choices. They do not authorize simulated replacements. |

There is no runtime reader or enforcement implementation here. Static checks establish the supplied file's contents only. A future build step should reject duplicate or unknown keys, wrong types, nonfinite values, incompatible versions and unresolved required fields. Cross-check pad masks, reserved functions, address uniqueness, actual board evidence, peripheral budgets and feature dependencies. Reject the template kind unconditionally. A separately reviewed diagnostic artifact could generate a read-only C++17 binding table and build-time checks for its selected capabilities. Verify profile and binary identity before admission. No raw runtime GPIO remapping or credentials in the profile. A file alone never grants motion authority.

## Resource and timing plan

Native ESP-IDF v5.5.6, FreeRTOS and C++17 only. Preserve allocation_core, allocation_transport, Wi-Fi/TCP and both inherited entry modes. Do not introduce Arduino Core or PlatformIO.

| Resource | Proposed owner and constraints |
|---|---|
| GPTimer | One dynamically allocated phase timer, candidate 1 MHz resolution. Check actual clock, interrupt support and availability. No busy waiting or dependence on 100 Hz task ticks. |
| Step sequence | GPIO 5–8, IN1 as low bit. Masks 1, 3, 2, 6, 4, 12, 8, 9. Default 1500 us, 1000–10000 us in 250 us steps. Bound each request by time and step count. Expiry and fault outrank pulses. No burst catch-up or live reversal. |
| LEDC | Low-speed timer 0 and channel 0 proposed exclusively for GPIO 4. 50 Hz, 14 bits, close/center/open 1000/1500/2000 us. No startup movement. Confirm door separately. |
| I2C0 | One owner for SDA 17 and SCL 18, 100 kHz. LCD address 39 (0x27), distance 41 (0x29). Independent acquisition and display schedules. Finite transactions, ready checks, priority for measurement and deferrable LCD chunks. |
| Other GPIO | Dedicated load acquisition, contact and protection inputs and indicator outputs per ledger. Verify conditional debug pins before any activation. |
| UART0 and USB Serial/JTAG | Retain UART0 at 115200 and secondary USB output by default. Choose exactly one verified interactive console later. Check bridge reset lines and exclusive RX ownership. Secondary output alone is not an interactive parser. |
| Logging and network | Bound queues, defer formatting, preserve fault records and flag drops. No serial commands on allocation TCP. Do not allow socket waits or logs to delay controller ticks or fresh readings. |

Control, pulse generation, distance, weight, servo, display, communications and diagnostics retain independent deadlines. Review resource conflicts with trace logging and network tasks under load. The [capacity record](HARDWARE_BASELINE.md#firmware-capacity) separates physical Flash, the 1,536,000-byte application slot and static DIRAM. The synthetic communication build leaves 222,656 bytes before integration of live drivers. Check internal heap, largest free block and stack watermarks per task separately. PSRAM is disabled and cannot increase application Flash. No partition or SDK configuration changes.

## Future component diagnostics mode

Plan a distinct native diagnostics entry mode for a future authorized build. A single image should allow repeated selection of individually approved routines from a serial terminal without reflashing between tests. Preserve existing application defaults. Component mode must not start allocation, service scheduling, production execution or a network command listener. Use a separately authorized integration mode for the simulator stage.

Start inhibited with an inventory, firmware identity, current permissions and explicit unavailable states. Allow status, test selection, bounded execution, cancellation and retrieval of results. Reject unknown or oversized input, repeated live requests, arbitrary pin writes and unqualified devices. Require deliberate per-test authorization, fixture safeguards and exclusive ownership. Enforce local timeout and cancellation independently of the terminal. Stop on disconnect, restart or fault, invalidate stale authority and never resume automatically. An auxiliary button, terminal command or watchdog cannot replace independent protection.

Attach identity, configuration revision, firmware build, test identifier, timestamps, observations, quality, expected bounds, actual outcome, faults and owner confirmation to each record. Use pass, fail, blocked, unavailable and not run distinctly. Never report an absent device as passed. No synthetic measurement may enter physical evidence. A wiring, firmware or calibration change invalidates affected acceptance until rechecked.

## Incremental acceptance gates for 10C–10F

Implement and verify each confirmed component separately before combining it. This table preserves the original planning criteria. The [component records](COMPONENT_DIAGNOSTICS.md#incremental-gates) track individual verification. The owner advanced the stepper ahead of ranging and servo work. The [SG90 functional record](SG90_DIAGNOSTICS.md#operator-confirmed-movement) now covers commands and observed movement. The frozen template remains inhibited. Its null availability is a planning snapshot. Keep 1000/1500/2000 us as defaults and defer independent center and endpoint calibration to assembly. The electrical and travel criteria below remain open. Functional completion of 10C.6 and 10D.6 does not qualify the proposed ramp, electrical timing or integrated operation. Powered tests require separate advance approval. Before **each combined powered test**, require passing individual records for every participant, matching configuration, bench protections and explicit owner confirmation. Failure or missing prerequisites block the affected combination only. Combined results cannot retroactively qualify an individual component.

| Order | Future check | Independent acceptance evidence |
|---|---|---|
| 1 | Board startup and serial | Confirm correct image, console identity, inhibited outputs, invalid command rejection, cancel, disconnect and restart without motion. |
| 2 | LCD1602 alone | Verify address and mapping, both rows, padded replacement, backlight and bounded NACK handling. No distance dependency. |
| 3 | VL53L0X alone | Verify identity, reference readings, status and age, missing target and timeout. Require an approved test tolerance before declaring accuracy. |
| 4 | Shared LCD and range | After 2 and 3 and owner confirmation, show fresh data with independent rates. Delay or disconnect display and verify bounded acquisition or explicit invalidation. |
| 5 | SG90 alone | On approved unloaded fixture, verify PWM and independently observed travel for each permitted command, cancellation and no startup centering. No door-service credit. |
| 6 | 28BYJ-48 and ULN2003 | Check driver signals independently before coupling. Require owner confirmation for the motor/driver pairing. Verify actual unloaded direction, bounded phase counts, timing, ramp, abort and inhibit without suspended load. |
| 7 | Each available status LED | Verify channel identity, polarity, off state, individual indications and fault behavior. |
| 8 | Combined electronics | Include only individually accepted participants. Check cross-talk, supply stability, resets, bus stalls, timing, memory and fault containment. Document exclusions. |
| 9 | Simulator Wi-Fi | Verify communication separately with outputs inhibited before combining. Confirm protocol compatibility, decision correlation and explicit loss without fallback. No production authority in component diagnostics. |
| 10 | Integrated unloaded demonstration | With separate approval and accepted participants, reconcile software events with real component observations, exercise abort and prove no unintended restart. No suspended lift or physical passenger completion claim. |

Optional branches enter **before** joining a combined test. The owner now has a 5161AS. The template retains its provisional family and pin reservations. Wiring, package mapping, resistors and operation remain unverified. For the digit verify polarity, each segment, blanking, floor glyphs and optional DP separately. For reed verify contact transitions, bounce and ambiguous disconnect. Test each end input independently and then conflict behavior. Check emergency auxiliary feedback separately from independent intervention. If the currently unavailable HX711 and load cell arrive, qualify amplifier readiness, timeout and invalid readings, then the approved cell pairing with tare, reference loads and overload handling. Their absence does not block LCD, ranging, serial, indicator or separately safeguarded unloaded diagnostics. It does block physical service requiring valid load.

Task 10C would first establish the inhibited serial mode, then add narrowly scoped native adapters with negative tests. Task 10D would collect individual bench evidence. Verify each component before enabling integration of its code path. Task 10E would measure the accepted combined subset and workload limits. Task 10F would qualify communication and the unloaded demonstration. Mechanical design stays deferred to 10G. This plan grants no implementation or hardware permission.

## Static review record

The planning check parsed the JSON with duplicate-key rejection and compared 23 distinct GPIO assignments with the ledger and installed ESP32-S3 SDK masks. Both I2C devices refer to the same two bus pins and use different addresses. Direction, reserved pads, opt-in conditions, PWM conversion, timing units, contact polarity, the ten display terminals and all ten acceptance stages were checked. Nine in-memory mutations were rejected by the temporary review checks: enabled motion, enabled reed, duplicate pad, PSRAM pad, duplicate address, false weight availability, changed PWM resolution, wrong step interval and enabled component console. These checks exercise document constraints only. At the time of the Task 10B review there was no runtime validator or working diagnostics mode. See the [subsequent component records](COMPONENT_DIAGNOSTICS.md#incremental-gates) for current status. The five diagrams received structural checks only. Electrical behavior, polarity, board routing and readiness still require separate evidence.
