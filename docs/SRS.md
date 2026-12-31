# SmartElevator-FinalProject software requirements specification

**Task 2 · Approved and complete. Task 3 awaits explicit authorization.** This specification records project requirements and proposed acceptance checks. The [roadmap](../ROADMAP.md) defines milestone numbers. Detailed interfaces, communication design and controller transitions belong to later milestones. These criteria apply to a supervised miniature model only. Physical safety acceptance is pending component selection, mechanical review and controlled testing. No safety certification is claimed.

## Operating modes and evidence

- **Standalone EX3, implemented.** The PC simulates every car. Local ETD, nearest-source, comparison, remote ETD loopback and ESP32 LAN remain available independently of a miniature model. A physical allocator running a simulated building provides evidence of dispatch only.
- **Hybrid mock, planned.** Two simulated cars share the dispatcher with a third car whose motion and sensors are exercised by deterministic mock observations. Every mock result must carry its origin.
- **Hybrid physical, planned.** Two simulated cars share the dispatcher with a miniature car. The existing ESP32-S3 is intended to perform allocation and physical control subject to feasibility. Four floors are a provisional scenario. Floor count and positions are configurable.

The [scope](PROJECT_SCOPE.md) motivates hybrid behavior and safety. Inherited sources are the [objective](OPTIMIZATION_PROBLEM.md), [allocation method](ALLOCATION_METHOD.md), [Architecture A](HLD.md), [class contract status](CONTRACT_STATUS.md), [remote rules](REMOTE_EXECUTION.md) and [output eligibility](OUTPUT_CSV.md). Preserve A-01–A-05, H-01–H-04, D-01–D-05 and B-01–B-05. No additional academic obligations are inferred.

## Requirements and verification matrix

Each row defines one requirement and its acceptance test. The rationale identifies its source or engineering purpose. V identifiers group related checks. M is the planned milestone for the check. **Mandatory** means required for its applicable mode. **Proposed** needs an owner decision. A conditional requirement becomes applicable when its named option is selected. **Baseline** means existing standalone evidence only, subject to regression review at M9. **Pending** means no acceptance claimed. Any applicable TBD blocks a pass. A mock result cannot close a bench or model check.

Host means PC software including isolated peers. Mock means injected observations. Bench means controlled component or board tests. Model means the supervised physical demonstrator. Capture configuration, revision, scenario, source and ordered evidence with each result. Keep provisioning and raw device records private.

### Dispatch and passenger accounting

| ID | Requirement | Rationale | Priority | Scenario and method | Environment | Observable acceptance | M | Evidence | Status |
|---|---|---|---|---|---|---|---|---|---|
| FR-01 | Use one existing dispatcher for all three cars. | Architecture A | Mandatory | V01 source comparison and decision replay | Host | Zero changes to ETD or nearest-source scoring, prediction, eligibility, capacity rules or tie-breaking on identical inputs. | 9 | Baseline diff and allocation test decisions | Pending |
| FR-02 | Release each origin and destination online. | A-05 | Mandatory | V02 vary unreleased rows and replay ties | Host | Full configuration precedes requests. No early delivery or seed-based reconstruction. Equal times retain canonical ID order. Identical prefixes yield identical decisions under identical observations. | 9 | Release and allocator input logs | Pending |
| FR-03 | Keep executable stop order under PC control. | H-03 | Mandatory | V04 compare concurrent plans with execution | Mock | Every executed stop has a matching PC authorization in the accepted order. | 7 | Plans and stop history | Pending |
| FR-04 | Track every released attempt against its original passenger on the PC. | A-01, A-02 | Mandatory | V04 inject a full pickup and retry | Mock | Every release maps to one original. A failed pickup creates a fresh ID with the original clock. No accepted attempt changes car. | 7 | Registry and assignment history | Pending |
| FR-05 | Evaluate the fixed original cohort using original call-to-destination time. | A-03 | Mandatory | V02 complete a virtual trip and repeat with interruption | Host | Sum destination-open time minus original call once per passenger, including service after the last release. Withhold the full score for any unfinished original. | 9 | Independent sums and evaluation records | Baseline |
| FR-06 | Demonstrate service by all three cars in one documented run. | Hybrid objective | Mandatory | V15 repeat a fixed scenario | Model | Each car receives and completes at least one journey. All originals complete with zero manual assignments or overrides. | 12 | Scenario, decisions and service evidence by car | Pending |
| FR-07 | Require supporting evidence for boarding. | Passenger identity | Mandatory | V03 inject a load change without passenger confirmation, then valid boarding | Mock | Zero boardings from weight alone. Each accepted boarding matches one waiting trip under OD6. | 7 | Boarding evidence and registry | Pending |
| FR-08 | Confirm destination completion only at the assigned destination with doors open for alighting. | A-04 | Mandatory | V03 replay command, arrival and opening separately | Mock | No completion before both confirmations. Exactly one completion at the approved mapped instant. | 7 | Ordered confirmations and completion clock | Pending |
| FR-09 | Retain physical capacity until exit is confirmed. | A-04 | Mandatory | V15 delay exit after destination opening | Model | Occupied capacity persists through opening and is released exactly once on confirmed exit. | 12 | Load, exit evidence and occupancy | Pending |
| FR-10 | Preserve failed and incomplete outcomes. | C-02 and C-03 | Mandatory | V11 interrupt before arrival or service | Mock | Zero fabricated physical completions. Unsupported exports fail explicitly without a success file. | 9 | Fault log, journal and export result | Pending |

### Motion, sensing and synchronization

Keep the raw reading, its validation result and the derived state distinguishable. For each required signal inject absence, staleness, invalid range and disagreement with another observation where applicable. Unknown input cannot confirm service or authorize movement. Use the thresholds below once approved.

| ID | Requirement | Rationale | Priority | Scenario and method | Environment | Observable acceptance | M | Evidence | Status |
|---|---|---|---|---|---|---|---|---|---|
| FR-11 | Travel in both directions to authorized floors. | Model travel | Mandatory | V05 issue upward and downward trips | Model | Both directions reach their assigned targets within T1. No unrequested departure. | 11 | Orders and independent position trace | Pending |
| FR-12 | Confirm floor arrival from calibrated distance observations. | Actual position | Mandatory | V13 sweep floors and intermediate positions | Bench | Every configured floor is correctly identified within T1. Zero false arrivals between accepted floor zones. | 11 | Raw distances, validity and reference positions | Pending |
| FR-13 | Stop and hold at the target. | Stable service | Mandatory | V05 observe loaded dwell | Model | Motion ceases within T2 and position stays within T1 throughout dwell under approved loads. | 11 | Time and displacement trace | Pending |
| FR-14 | Provide validated weight observations. | Capacity | Mandatory | V06 compare known masses with readings | Bench | Error meets T3. Invalid samples never become a valid empty load. | 11 | Calibration and comparison log | Pending |
| FR-15 | Detect open, closed and unconfirmed door states. | Door safety | Mandatory | V07 exercise the sensor and disconnect it | Bench | Every known state matches the reference. Missing or conflicting evidence yields unconfirmed or fault. | 11 | Sensor and independent reference | Pending |
| FR-16 | Complete door service before proceeding to the next authorized stop. | Service sequence | Mandatory | V03 exercise two successive stops | Mock | Demonstrate stop, open, confirmed service and closure in order before departure. Missing closure blocks the next movement. | 7 | Ordered door and movement events | Pending |
| FR-17 | Check encoder feedback against observed travel if an encoder is selected. | Drive plausibility | Proposed | V13 compare direction and measured displacement | Bench | Direction agrees and deviation meets T1. Contradictions are flagged. | 11 | Encoder and reference traces | Pending |
| FR-18 | Detect both ends of permitted travel. | Travel envelope | Mandatory | V09 activate each limit independently | Bench | Each end is identified correctly. Contradictory signals are flagged. | 11 | Limit input and state history | Pending |
| FR-19 | Distinguish commands and observations in the GUI. | Operator awareness | Mandatory | V04 compare display against mixed service history | Mock | Every displayed car distinguishes commanded, observed, confirmed, unavailable and fault states as applicable. Data origin is visible. Animation never creates service facts. | 8 | Screens and synchronized event log | Pending |
| FR-20 | Correlate each hardware confirmation to its authorized operation. | Service integrity | Mandatory | V11 duplicate, delay and reorder confirmations | Mock | Zero wrong-trip or duplicate completions. Stale and contradictory confirmations cannot advance service. | 9 | Matched and rejected event history | Pending |
| FR-21 | Report observed physical state to the PC and GUI within approved bounds. | Synchronization | Mandatory | V15 compare time-aligned observations and display | Model | Updates meet T4 and T6. Expired observations are visibly unavailable or faulted. | 12 | Timestamped device, PC and display records | Pending |
| FR-22 | Surface critical connection loss explicitly. | Remote execution | Mandatory | V10 interrupt communication during a trip | Mock | Fault appears by T4 with outstanding work identified. No silent local substitution or inferred arrival. | 9 | Connection and passenger histories | Pending |
| FR-23 | Support an entire journey on the mock-controlled car. | Hardware independence | Mandatory | V03 run from release through exit | Mock | One assigned trip reaches its destination and exits with each service fact backed by labeled mock evidence. | 7 | Trip history and sensor script | Pending |
| FR-24 | Support concurrent virtual and mock service. | Fleet coordination | Mandatory | V04 overlap trips on both types of car | Mock | Overlapping service intervals retain distinct identities and reconcile to one cohort on the agreed time basis. | 7 | Cross-car timeline and evaluation | Pending |
| FR-25 | Require physical evidence for every physical service fact. | Evidence integrity | Mandatory | V15 reconcile nominal service and withheld confirmations | Model | Every arrival, boarding, destination and exit matches approved evidence. Zero false completions with missing confirmations. | 12 | Observation-to-trip audit | Pending |

### Non-functional requirements

| ID | Requirement | Rationale | Priority | Scenario and method | Environment | Observable acceptance | M | Evidence | Status |
|---|---|---|---|---|---|---|---|---|---|
| NFR-01 | Preserve standalone EX3 functionality and external formats. | Compatibility | Mandatory | V01 run existing suites and compare contracts | Host | All applicable checks pass across CLI, GUI, generation, import, restricted export, local policies, comparison and remote ETD. Zero incompatible JSON, CSV or allocation protocol changes. | 9 | CTest logs and contract diff | Baseline |
| NFR-02 | Reproduce mock histories under identical inputs. | Repeatability | Mandatory | V04 repeat a fixed script, seed and clock | Mock | Ordered releases, choices, confirmations, faults and virtual outcomes match exactly. | 9 | Paired event histories | Pending |
| NFR-03 | Keep dispatch independent of hardware execution. | H-02, H-03 | Mandatory | V01 inspect dependencies and replay identical inputs | Host | Allocator builds without controller or sensor libraries. No allocation override by the execution path. | 9 | Dependency review and replay | Pending |
| NFR-04 | Bound communication work and retained state. | Resource limits | Mandatory | V10 saturate traffic and exhaust admission budgets | Mock | T7 holds. Excess work is reported explicitly without losing accepted decisions. | 9 | Queue peaks and rejection evidence | Pending |
| NFR-05 | Keep the GUI responsive under concurrent updates. | Usability | Mandatory | V04 time operator actions during peak mock load | Mock | Display and control response meet T6 without blocking fault visibility. | 9 | Timed action and display capture | Pending |
| NFR-06 | Establish ESP32-S3 feasibility before combining allocation and control in the model. | Shared board risk | Mandatory | V14 stress simultaneous dispatch, telemetry and control | Bench | All T4, T5 and T7 limits hold with diagnostics enabled and disabled. No missed safety deadlines or unexpected resets. | 11 | Timing, memory and reset logs | Pending |
| NFR-07 | Make faults diagnosable. | Traceability | Mandatory | V11 inspect fault records | Mock | Every injected fault identifies source, time, affected car, reason and affected operation when known. Evidence gaps are explicit. | 9 | Injection list matched to diagnostics | Pending |
| NFR-08 | Configure floor count and positions independently of algorithm code. | Maintainability | Mandatory | V13 repeat mock calibration with two layouts | Mock | Different counts and spacings produce correct floor mappings using configuration changes alone. | 6 | Layouts and expected floor sequences | Pending |
| NFR-09 | Restrict operation to approved local network settings. | Privacy | Mandatory | V01 inspect listeners and invalid binds | Host | Loopback remains default. Explicit approved private binding works. Public and wildcard binds are rejected. | 9 | Endpoint tests and binding records | Baseline |
| NFR-10 | Protect confidential configuration and evidence. | Privacy | Mandatory | V14 inspect release contents and reports | Bench | Zero credentials, private provisioning files or raw device identifiers in material intended for publication. | 11 | Redacted inventory and review record | Pending |

### Supervised miniature-model safety

For each applicable inhibition condition, check before departure and during motion. Require zero prohibited starts. During movement require a controlled stop within T2 and continued safe holding within T8. Stopping the motor alone cannot demonstrate restraint of the load. Exercise faults first with mocks at M9. Bench and model checks require approved safeguards, independent containment and supervision. No powered lifting precedes acceptance of mechanical protection. The matrix gives the final required environment for each check.

| ID | Requirement | Rationale | Priority | Scenario and method | Environment | Observable acceptance | M | Evidence | Status |
|---|---|---|---|---|---|---|---|---|---|
| SAF-01 | Inhibit motion with an open or unconfirmed door. | Door interlock | Mandatory | V07 simulate open, missing and conflicting states | Model | Each condition blocks starting or causes stop and hold. | 11 | Door, drive and position trace | Pending |
| SAF-02 | Inhibit motion on missing, invalid or stale required position data. | Position uncertainty | Mandatory | V08 interrupt, corrupt and age readings | Model | No movement starts on invalid data. Loss of validity during travel triggers stop and hold within approved bounds. | 11 | Sample ages and stop trace | Pending |
| SAF-03 | Enforce upper and lower travel limits. | Overtravel | Mandatory | V09 exercise both end conditions | Model | No drive beyond an active limit. Recorded stopping displacement stays inside the protected envelope. | 11 | Independent travel record | Pending |
| SAF-04 | Inhibit motion on unsafe overload or unknown required load. | Load retention | Mandatory | V06 inject unsafe and unavailable load readings | Model | All unsafe cases block departure or trigger stop and hold. | 11 | Reference loads, injected signals and motion log | Pending |
| SAF-05 | Stop and hold on critical communication loss. | Loss of authority | Mandatory | V10 interrupt the control link | Model | Loss is detected within T4. Stop and hold occur without waiting for a PC instruction. | 12 | Independent position and link timeline | Pending |
| SAF-06 | Inhibit motion when required sensors disagree. | Contradictory evidence | Mandatory | V11 inject incompatible position and limit observations | Model | Conflict is visible, motion inhibited and no arrival confirmed. | 11 | Fault and motion records | Pending |
| SAF-07 | Prevent unexpected movement without current authorization. | Command integrity | Mandatory | V11 replay stale orders and restart the controller | Model | Zero departures on boot, expired, duplicate or mismatched commands. | 12 | Command history and movement trace | Pending |
| SAF-08 | Require deliberate recovery after a fault. | Restart risk | Mandatory | V12 restore link and issue a GUI command before authorized recovery | Model | Neither action alone resumes motion. Only restored safe conditions, explicit recovery and fresh authorization permit departure. | 12 | Recovery sequence and drive state | Pending |
| SAF-09 | Prevent uncontrolled descent mechanically during power or drive loss. | Gravity | Mandatory | V16 review design and verify retention on a restrained fixture before lifting | Bench | Independent protection retains the approved test load within T8 with drive power absent. | 11 | Mechanical review and measured holding record | Pending |
| SAF-10 | Provide an emergency stop under supervisor control. | Emergency intervention | Mandatory | V16 exercise the stop during controlled travel | Model | Motion stops within T2, load remains held and releasing the stop alone causes zero restarts. | 11 | Stop timing and displacement record | Pending |
| SAF-11 | Permit controlled isolation of drive power. | Safe intervention | Mandatory | V16 verify isolation and restoration on a protected fixture | Bench | Drive energy is isolated under the approved procedure, retention persists and restoration initiates no movement. | 11 | Isolation check and independent holding evidence | Pending |

## Measurement register

All limits below are **TBD**. M numbers assign responsibility for setting or confirming bounds. Approve applicable bounds and test conditions before judging a result. Record load, direction, sampling, clock uncertainty and worst observed values. An unresolved bound leaves its dependent acceptance pending.

| Key | Quantity and units | Measurement method | Prerequisite | Threshold and milestone |
|---|---|---|---|---|
| T1 | Position error, arrival tolerance, encoder deviation and travel clearance (mm) | Compare repeated measurements at marked heights in both directions with an independent reference | Selected sensor, geometry and encoder decision | TBD M10 design, M11 calibration |
| T2 | Maximum fault-to-rest time (ms) and stopping distance (mm) | Correlate injected fault onset, detection and independently observed rest at approved loads | Protected travel envelope, drive and instrumentation | TBD M10 design, M11 verification |
| T3 | Physical load capacity (g), error (g), mapped load (kg) and overload threshold (g) | Compare readings with reference masses and check the approved scaling at boundaries | Load path, sensor and mapping | TBD M10 capacity, M11 calibration |
| T4 | Sample age, telemetry timeout, fault detection and communication delay (ms) | Delay or suppress reports and time detection. Measure one-way delay only with aligned clocks. Record RTT separately. | Clock mapping, required signals and traffic profile | TBD M4 design, M9 mock checks, M11 bench confirmation |
| T5 | Control frequency (Hz), deadline and jitter (ms) | Trace control intervals and worst delays under concurrent allocation and diagnostics | Controller workload, board and timing budget | TBD M4 target, M11 qualification |
| T6 | GUI response, display lag and permitted clock skew (ms) | Compare timed inputs and confirmed observations with visible updates on a common time basis | Agreed time mapping and representative UI load | TBD M8 targets, M9 mock and M12 physical verification |
| T7 | Queue depth (records), traffic (bytes/s), minimum stack and heap margins (bytes), sustained run duration (s) | Measure queue peaks, throughput, stack watermarks, free heap and largest block over the approved workload | Message budget, workload and board profile | TBD M4 budgets, M9 mock limits, M11 board verification |
| T8 | Holding load (g), allowable drift (mm) and hold duration (s) | Independently measure retained displacement on a protected fixture with and without power | Approved mechanical restraint and isolation review | TBD M10 design, M11 qualification |

## Open decisions

| Decision | Owner review milestones | Required resolution |
|---|---|---|
| OD1 | M2, M10 | Confirm demonstration layouts, dimensions, floor count, positions and travel envelope. |
| OD2 | M10 | Select motor, encoder option, driver and supply against the load and travel requirements. |
| OD3 | M10–11 | Approve lifting, independent holding, emergency stop and isolation provisions before powered lifting. |
| OD4 | M2, M10–11 | Choose simulated, manual or actuated door service and define acceptable confirmation. A sensor detects state and provides no actuation. |
| OD5 | M4, M11 | Define weight scaling and overload handling without changing dispatch capacity rules. |
| OD6 | M2, M4 | Approve passenger identity, boarding and exit evidence for the model. Weight alone cannot identify a passenger. |
| OD7 | M3–4 | Resolve physical-to-virtual time mapping, pauses, clock drift and equal-time ordering. |
| OD8 | M4, M11 | Decide freshness, validity, correlation and timeouts for each measurement. |
| OD9 | M3–5 | Define availability, pending assignments, fault containment and recovery without silently reallocating or changing eligibility. |
| OD10 | M3, M11 | Assess shared ESP32-S3 feasibility. Escalate a failed resource or timing gate before changing deployment. |

## Evidence boundary and acceptance gate

The [Task 1 record](../ROADMAP.md#task-1-baseline-verification) reports 25/25 headless and 28/28 Qt-enabled CTest entries, with the former included in the latter. Existing tests relevant to V01 include `allocation_tests`, `endpoint_tests`, `transport_tests`, `request_import_cli_tests`, `output_csv_tests`, `qt_gui_tests` and `qt_remote_tests`. For V02, `allocation_integration_tests`, `simulation_run_tests` and `simulation_values_tests` provide release, service and cohort evidence. Additional checks specified here are planned. No general ETD advantage is assumed.

[EX3 measurements](TASK11E_CLOSURE.md) and [trace measurements](ESP32_LIVE_TRACE.md) cover prior workloads only. The 480-byte and 4,464-byte minimum main stack margins belong to different builds. Historical heap, wireless round trips and instrumented allocation-call timing cannot establish control deadlines or combined workload headroom.

Physical acceptance requires all applicable mandatory rows to pass with evidence, all dependent thresholds resolved and any conditional checks explicitly dispositioned. The owner approved this specification. M3 requires separate authorization. No hybrid implementation or physical validation is claimed here.
