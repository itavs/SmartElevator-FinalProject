# Hybrid elevator demonstration scope

**Foundation proposal.** The miniature car has yet to be built. This document defines the intended scope for review. Detailed requirements and acceptance thresholds belong to [milestone 2](../ROADMAP.md).

## Objective and inherited evidence

Demonstrate online destination dispatch across two PC-simulated elevators and one physical miniature elevator interfacing with an ESP32-S3. Four floors are a provisional example. Floor positions and the number of floors must remain configurable.

The [inherited simulator](../README.md#available-today) already supports generated and imported requests, queue-aware ETD, nearest-source comparison, Qt visualization and restricted CSV export. Its objective is to minimize the sum of original call-to-destination times. Each clock stops when the car reaches the destination and the doors are open for alighting. A retry has a new request ID and retains the original passenger and clock. An incomplete cohort has no full score.

[EX3 hardware evidence](TASK11E_CLOSURE.md) covers allocation on ESP32-S3 over Wi-Fi/TCP. The [trace extension](ESP32_LIVE_TRACE.md) also captured real candidate calculations. All elevator mechanics in those runs were simulated. The earlier 480-byte minimum remaining main stack on an 8,192-byte stack and the later 4,464-byte observation on a 12,288-byte stack concern different firmware profiles. Combined control and allocation still need timing, stack and heap measurements.

## Proposed responsibilities

| Boundary | Responsibility in a future hybrid run |
|---|---|
| PC coordination | RunSession releases requests online. ServiceScheduler owns executable stop order. The PC retains trip identities, event history, synchronization and evaluation. |
| Dispatch | AllocationEndpoint routes released calls and permitted observations to the existing AllocationEngine. Its output selects one car. Preserve eligibility, capacity, tie-breaking and prediction semantics. |
| Virtual execution | SimulationEngine continues executing accepted plans and producing simulated state for virtual cars. |
| Physical execution | A separate execution boundary supports interchangeable mock and hardware adapters. A dedicated controller executes authorized travel and door operations, enforces interlocks and reports observations and faults. |
| Presentation | The GUI distinguishes commands, observed motion, confirmed service, stale state and faults. It displays evidence supplied by the responsible component. |

For example, a command to travel to a destination establishes intent. Arrival requires position evidence. Boarding requires its own approved evidence. Measured trip completion requires destination arrival and doors open sufficiently for alighting. Physical capacity is released after exit. Planned times, elapsed animation and missing telemetry cannot establish these facts. Confirmation rules for the model remain open.

## Development and hardware assumptions

Start with deterministic mock motor responses, distance, weight, door and limit measurements at configurable floor positions. Replay delayed, missing, implausible and conflicting readings alongside normal trips. Label every mock observation and keep it distinguishable from physical measurements through presentation and reporting.

The intended hardware direction uses the existing ESP32-S3 for allocation and control if timing and resource tests support both duties. Candidates include a geared DC motor with encoder, VL53L0X distance sensor, load cell with HX711 amplifier, magnetic door sensor, upper and lower mechanical limit switches, a suitable motor driver and a power source. Selection and calibration are pending.

The scope includes bidirectional travel, stopping at configured floors, distance and load measurement, door detection and synchronized hardware reporting to the PC. Simulated or actuated doors require a later decision. Standalone EX3 operation must remain available. Real passenger transport, deployment in a building, allocation redesign and changes to the class data formats are outside scope.

## Motion safety prerequisites

These are proposed engineering requirements for a miniature demonstration. Implementation and physical verification are pending.

- Inhibit starting and prevent continued movement on invalid position readings, an open door, a limit violation, unsafe overload or critical communication failure. Define and test the safe stopped and held state for each fault.
- Address mechanical protection against uncontrolled descent before powered lifting, including loss of power or drive. Review travel limits, load retention and controlled power isolation before motion trials.
- Require confirmed safe conditions and authorized recovery before motion resumes. A GUI command or a restored connection alone cannot establish safe conditions.

## Decisions still open

Resolve dimensions, spacing, drive and supply ratings, wiring and pin assignments, door mechanism, sensor calibration and load scaling. Specify mapping between virtual and physical time, command correlation, telemetry freshness, transition evidence, fault response and recovery. Determine how the model represents boarding and exit and how combined ESP32 workloads will be bounded. Existing public interfaces and wire formats remain the baseline.

## Proposed final acceptance criteria

1. Reproduce standalone local and remote EX3 scenarios with the existing objective, online boundary and [output limitations](OUTPUT_CSV.md).
2. Demonstrate the three-car fleet with one common dispatcher. Trace each released call to its assignment, authorized plan and confirmed service or explicit unfinished outcome.
3. Show synchronized virtual and measured state in the GUI. Identify the origin of every observation and demonstrate that commands alone cannot advance physical service.
4. Exercise the safety conditions first with deterministic mocks and then through approved controlled hardware checks. Record safe holding, recovery and resource evidence against agreed criteria.
5. Reproduce a documented hybrid run, separate simulated and physical results, and account for missing measurements and unresolved faults.
