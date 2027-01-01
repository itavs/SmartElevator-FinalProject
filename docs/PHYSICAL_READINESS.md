# Physical integration readiness after software verification

**Task 9 software verification complete. Physical readiness has not been established.** This record does not start Task 10 or authorize hardware access, powered travel or component selection. The [verification matrix](SOFTWARE_VERIFICATION.md) and [SRS](SRS.md) distinguish synthetic results from remaining obligations.

## Reusable software and missing interfaces

The PC can release calls online, obtain one decision per accepted attempt, schedule visits, retain the original passenger clock and display a mixed fleet. The [controller](PHYSICAL_CONTROLLER.md) consumes typed observations, work authority and watchdog ticks. [Mock devices](MOCK_HARDWARE.md) return synthetic evidence. The [hybrid GUI](HYBRID_GUI.md) distinguishes commands, observed state, unavailable readings and interrupted work. These provide test references for future adapters.

A physical path still needs approved profile activation, live identity and calibration checks, device acquisition, actuator feedback, independent protection, execution messaging, clock mapping and recovery reconciliation. The [execution specification](HYBRID_INTERFACES.md) is separate from the inherited allocation link. Neither stand-alone ESP32 allocation nor a mock observation proves a physical service fact. Keep raw measurements and provisioning private. Record profile revision, units, uncertainty, reference instrument, test conditions, acquisition/receipt clocks and redacted evidence for future reviews.

## Open decisions and measurement plan

All ten decisions remain open. All eight thresholds are TBD. Synthetic profile values, host timings and test timeouts are not acceptance limits.

| Decision | Required evidence before physical acceptance | Thresholds |
|---|---|---|
| OD1 Layout | Measure landing heights, spacing, usable stroke, car and guide clearance, end margins and repeatability in both directions. Verify coordinate origin and floor mapping independently. | T1 mm, T2 mm |
| OD2 Drive | Establish moving mass and payload, required torque and speed, transmission, supply voltage, startup/stall current, thermal limits, driver protection, wiring, enable polarity and optional encoder resolution/direction. | T1 mm, T2 ms/mm, T5 Hz/ms |
| OD3 Protection | Independently review descent prevention, load retention with drive power lost, supervised emergency stop, isolation and inhibited restoration. Require protected evidence of rest and drift under approved loads. | T2 ms/mm, T8 g/mm/s |
| OD4 Doors | Decide simulated, manual or actuated service. Define open-for-alighting and closed contacts, transitional behavior, interlocks and contradictory feedback tests. | T4 ms |
| OD5 Load | Establish tare, reference masses, range, uncertainty, overload trip points, scaling from g to logical kg and drift. Keep dispatch limits unchanged. | T3 g/kg |
| OD6 Passenger | Approve trip-specific entry and exit evidence. Distinguish destination opening from later capacity release. Reconcile delayed, duplicate and missing facts. Weight alone cannot identify a person. | T4 ms |
| OD7 Time | Agree alignment, ordering at ties, drift, loss of synchronization and pause semantics. Correlate visible updates to trusted timestamps. | T4 ms, T6 ms |
| OD8 Validity | Calibrate distance at each floor and between floors. Verify both limits, freshness by sensor, clock uncertainty, operation correlation, delayed frames, watchdog and stop response. Separate RTT from one-way delay. | T1 mm, T2 ms/mm, T4 ms |
| OD9 Faults | Decide fleet availability, draining or suspending unaffected work, assignment retention, reset, reconciliation and deliberate recovery. A stop request cannot certify rest. | T2 ms/mm, T4 ms, T8 g/mm/s |
| OD10 Deployment | Compare control timing, jitter, missed deadlines, queue peaks, traffic, stack and heap margins, resets and sustained load with diagnostics on and off. Reassess deployment if combined work fails. | T4 ms, T5 Hz/ms, T7 records, bytes/s, bytes and duration |

Historical [ESP32 allocation](TASK11E_CLOSURE.md) and [instrumented trace](ESP32_LIVE_TRACE.md) used different builds. The 480-byte and 4,464-byte minimum main stack margins are not interchangeable or a combined-controller budget. Wireless round trips do not measure allocator-only time. No board was contacted for this review.

## Proposed Task 10 entry gate

1. Owner reviews the software evidence, accepts documented gaps and explicitly authorizes mechanical planning separately.
2. Carry the decision register and measurement ownership forward. Identify which dimensions, loads, operating envelope, power limits and independent safeguards the design must establish.
3. Preserve standalone operation, accepted assignments and the distinction between observed and commanded state. Require a separate reviewed safety gate before any powered work.

Entry into planning would not qualify hardware or settle any OD or T item.
