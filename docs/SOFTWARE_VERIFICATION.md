# Task 9 software verification

**Task 9 complete at the software verification level.** Baseline `6c71d4b4b8b5fb6438f4a4490152d201f41536dd` plus the test changes described below. Scope follows the [SRS](SRS.md), [architecture](HYBRID_HLD.md), [interfaces](HYBRID_INTERFACES.md) and [project scope](PROJECT_SCOPE.md). All travel, sensors and service evidence are synthetic. Network peers were local software. See [physical readiness](PHYSICAL_READINESS.md) before considering any model work.

## Method and evidence key

Reviewed source ownership and the baseline diff, built independent Debug trees, ran CTest, checked individual Qt totals and compared repeat traces and typed records. References below identify executable test groups or source inspections. Run the named groups with CTest -V. Results apply to the stated fixtures.

- A — [allocation](../tests/allocation_tests.cpp), allocation_values_tests, allocation_integration_tests, allocation_harness. Exact and near ties, occupancy, capacity, queue costs and eligibility. Neither algorithm changed.
- S — [simulation_run_tests](../tests/simulation_run_tests.cpp), simulation_values_tests, physical_simulation_tests, incremental_tests, snapshot_tests, config_tests, generator and CLI reproducibility, request import and [restricted export](OUTPUT_CSV.md) suites. Physical simulation here means host physics.
- N — [endpoint_tests](../tests/endpoint_tests.cpp), transport_tests, remote_run_tests, remote_loopback_tests, qt_remote_tests. Real host sockets, scripted peers, cancellation and malformed/disconnected sessions. No device.
- C — [physical_controller_tests](../tests/physical_controller_tests.cpp), state-machine inputs and transition assertions. M — [mock_hardware_tests](../tests/mock_hardware_tests.cpp), timed stimuli and plant readings.
- H — [hybrid_tests](../tests/hybrid_tests.cpp), journal, registry, captures, controller and CLI replay. [Session](../src/hybrid_run.cpp) configures one LocalEndpoint, releases via ScenarioSource, submits to AllocationEndpoint and accepts only correlated replies before PC scheduling. No manual selection, virtual substitute or second allocator. Three-state batches bracket allocation. Post-plan queues append source and destination without changing position or load.
- Q — [qt_hybrid_tests](../tests/qt_hybrid_tests.cpp), qt_gui_tests and qt_trace_tests. Offscreen Qt exercises the same hybrid run with immutable display copies. [Task 8 manual acceptance](HYBRID_GUI.md) remains historical.

## Requirement dispositions

S = verified in software for the host or mock criterion. P = partially verified, with an outstanding measurement, decision or coverage gap. B = pending physical verification, no qualifying system test. **15 S, 28 P, 3 B**. No failed requirement identified in this scope. S never certifies physical behavior. The evidence column uses the key above. OD and T references identify dependencies, not approvals. Names and primary scenarios follow the SRS.

| ID | Requirement | Scenario | Method and evidence | Observed result | Status | Outstanding check or dependency |
|---|---|---|---|---|---|---|
| FR-01 | Use one existing dispatcher for all three cars. | V01 | A,H fleet | Single endpoint selected all cars, scoring diff empty | S | Retest real observations OD9 |
| FR-02 | Release each origin and destination online. | V02 | H future_demand | Ordered A/B/C and unchanged early journal | S | Check clock mapping OD7 |
| FR-03 | Keep executable stop order under PC control. | V04 | H fleet | Paired queues and ordered visits 0,2,2,3 | S | Audit actuator correlation OD8 |
| FR-04 | Track every released attempt against its original passenger on the PC. | V04 | H capacity | Retry1 failed, Retry2 kept trip and clock | S | Confirm identity OD6 |
| FR-05 | Evaluate the fixed original cohort using original call-to-destination time. | V02 | H verifyTrips, S standalone | Independent sums match, interrupted score absent | S | Map physical arrival OD7 |
| FR-06 | Demonstrate service by all three cars in one documented run. | V15 | H fleet | All three served five originals | P | Repeat on model OD1 T1 |
| FR-07 | Require supporting evidence for boarding. | V03 | H verifyTrips | Ordered pickup and boarding, synthetic passenger | P | Approve identity signal OD6 |
| FR-08 | Confirm destination completion only at the assigned destination with doors open for alighting. | V03 | H verifyTrips | Confirmed stop then open before destination credit | P | Establish door evidence and mapped instant OD4 OD7 |
| FR-09 | Retain physical capacity until exit is confirmed. | V15 | Q sharedTimelineAndExit | Occupied at 10.67, released by 10.87 | P | Confirm exit independently OD6 |
| FR-10 | Preserve failed and incomplete outcomes. | V11 | H interrupts, S output | Incomplete retained, standalone unsupported export rejected | S | Recheck physical logs OD9 |
| FR-11 | Travel in both directions to authorized floors. | V05 | H varied_motion | Both directions served assigned floors | P | Verify clearance OD1 T1 |
| FR-12 | Confirm floor arrival from calibrated distance observations. | V13 | M overshoot | No false success on skipped target | P | Calibrate distance OD1 T1 |
| FR-13 | Stop and hold at the target. | V05 | C arrival, M hold | Hold evidence required after stop | P | Measure drift and braking OD3 T1 T2 T8 |
| FR-14 | Provide validated weight observations. | V06 | C load, M overload | Unsafe or unknown load inhibited | P | Calibrate mass OD5 T3 |
| FR-15 | Detect open, closed and unconfirmed door states. | V07 | C doorCycle, M unexpected door | Door state gates service and travel | P | Test contacts OD4 T4 |
| FR-16 | Complete door service before proceeding to the next authorized stop. | V03 | H varied_motion | Both synthetic modes closed before further travel | S | Recheck mechanism OD4 |
| FR-17 | Check encoder feedback against observed travel if an encoder is selected. | V13 | C encoder, M disagreement | Missing or contradictory required feedback faulted | P | Decide encoder and calibrate OD2 T1 |
| FR-18 | Detect both ends of permitted travel. | V09 | M upper/lower | Each switch and conflict detected | P | Verify placement OD1 T1 |
| FR-19 | Distinguish commands and observations in the GUI. | V04 | Q faultsAndEvidence | Fault, last valid and unavailable differentiated | S | Validate sensor provenance OD8 |
| FR-20 | Correlate each hardware confirmation to its authorized operation. | V11 | H duplicate, C identity | Replay did not repeat credit, mismatched work rejected | P | Test reordered device receipts OD6 OD8 |
| FR-21 | Report observed physical state to the PC and GUI within approved bounds. | V15 | Q extendedFleet | UI callbacks and fault visibility observed | P | Qualify acquisition and display OD7 OD8 T4 T6 |
| FR-22 | Surface critical connection loss explicitly. | V10 | H interrupts, Q faultsAndEvidence | Timeout retained assigned work | P | Measure link deadline OD8 OD9 T4 |
| FR-23 | Support an entire journey on the mock-controlled car. | V03 | H fleet | Mock A reached destination and exited | S | Recheck hardware OD6 |
| FR-24 | Support concurrent virtual and mock service. | V04 | H fleet, Q concurrentMotionAndCancellation | Concurrent motion and distinct trip histories | S | Map physical clock OD7 |
| FR-25 | Require physical evidence for every physical service fact. | V15 | H missing_exit | No inferred exit from opening | P | Validate all service sources OD4 OD6 |
| NFR-01 | Preserve standalone EX3 functionality and external formats. | V01 | A,S,N,Q | Standalone modes and format suites passed | S | Recheck board compatibility OD10 |
| NFR-02 | Reproduce mock histories under identical inputs. | V04 | H observer_replay | Deterministic trace and state comparisons passed | S | Reassess distributed ordering OD7 |
| NFR-03 | Keep dispatch independent of hardware execution. | V01 | A,H source inspection | Portable core independent of controller | S | Preserve separation OD10 |
| NFR-04 | Bound communication work and retained state. | V10 | H limits, M bounded history | Attempt overflow explicit with work retained | P | Measure real buffers OD10 T7 |
| NFR-05 | Keep the GUI responsive under concurrent updates. | V04 | Q extendedFleet | Timer progressed, sampled frames only | P | Establish lag threshold OD7 T6 |
| NFR-06 | Establish ESP32-S3 feasibility before combining allocation and control in the model. | V14 | N host peers | No combined deployment evidence | B | Run combined load OD10 T4 T5 T7 |
| NFR-07 | Make faults diagnosable. | V11 | H interrupts, Q faultsAndEvidence | Reason, interrupted visit and last sample visible | P | Qualify all diagnostic paths OD8 T4 |
| NFR-08 | Configure floor count and positions independently of algorithm code. | V13 | H profiles, M layouts | Alternate floor sets and spacing passed | S | Calibrate installation OD1 T1 |
| NFR-09 | Restrict operation to approved local network settings. | V01 | N hostOnlyLanSession | Loopback, private bind and invalid-address checks passed | S | Restrict future deployment OD10 |
| NFR-10 | Protect confidential configuration and evidence. | V14 | Git inventory and changed-file review | No private artifacts introduced | P | Review actual provisioning and release OD10 |
| SAF-01 | Inhibit motion with an open or unconfirmed door. | V07 | C departure, M unexpected door | Blocked start or requested stop | P | Verify interlock OD4 T2 |
| SAF-02 | Inhibit motion on missing, invalid or stale required position data. | V08 | H interrupts, C position | Invalid observations inhibited | P | Measure response OD8 T2 T4 |
| SAF-03 | Enforce upper and lower travel limits. | V09 | M upper/lower | Triggered inhibition | P | Check displacement OD1 T1 T2 |
| SAF-04 | Inhibit motion on unsafe overload or unknown required load. | V06 | C load, M overload | Load guards prevented motion | P | Verify trip points OD5 T3 |
| SAF-05 | Stop and hold on critical communication loss. | V10 | H link_loss, C watchdogs | Independent expiry requested stop | P | Measure rest and hold OD8 T2 T4 T8 |
| SAF-06 | Inhibit motion when required sensors disagree. | V11 | M contradictory, C encoder | Disagreement blocked progress | P | Test sensor conflicts OD8 T1 |
| SAF-07 | Prevent unexpected movement without current authorization. | V11 | C identity, restart | No stale or duplicate drive | P | Prove hardware enable isolation OD3 OD8 |
| SAF-08 | Require deliberate recovery after a fault. | V12 | C watchdogs, M recovery | Fresh authority required after recovery | P | Approve reconciliation OD9 |
| SAF-09 | Prevent uncontrolled descent mechanically during power or drive loss. | V16 | Scope inspection | No mechanical retention evidence | B | Independent loss-of-power test OD3 T8 |
| SAF-10 | Provide an emergency stop under supervisor control. | V16 | H emergency, C watchdogs | Latched inhibit and no automatic resume | P | Verify supervised stop OD3 T2 T8 |
| SAF-11 | Permit controlled isolation of drive power. | V16 | Scope inspection | No physical isolation tested | B | Verify isolation and safe restoration OD3 T8 |

## Scenario coverage

The preceding rows identify the SRS criteria for each V case. Coverage below separates exercised paths from work still needed.

| Case | Software evidence | Gap |
|---|---|---|
| V01 | A S N Q, both policies, comparison, formats and loopback | No new board trial |
| V02 | H future_demand and verifyTrips, S incomplete | Distributed clocks |
| V03 | H fleet, varied_motion and missing_exit, M stalled door | Independent boarding evidence |
| V04 | H fleet, capacity and replay, Q pacing and shutdown | Display latency threshold |
| V05 | H reverse trip, M hold and overshoot | Loaded travel and braking |
| V06 | C unknown/nonfinite load, M overload | Scale calibration |
| V07 | C unconfirmed and M unexpected door | Physical contact loss |
| V08 | H stale despite normal traffic | Device freshness |
| V09 | C and M upper, lower and conflict | Stopping displacement |
| V10 | H watchdog and exhaustion separately, N disconnect | Combined link loss under load |
| V11 | H duplicates, missing exit and expiry, C conflict | Distributed confirmation ordering |
| V12 | C watchdogs, M recovery | Physical reset sequence |
| V13 | H profiles, M nonuniform layout, C encoder | Calibration |
| V14 | Git inventory and host resource observations only | Combined board qualification |
| V15 | H three-car journey, Q exit timing | Physical service evidence and lag |
| V16 | H emergency and C inhibit only | Independent protection and isolation |

### Interface walkthroughs

Numbers follow [Task 4](HYBRID_INTERFACES.md#planned-contract-walkthroughs). These are local analogues of proposed interactions. No execution transport was added.

| Case | Evidence and boundary |
|---|---|
| 1 Readiness | H initial batch and C inhibited start. Device negotiation pending. |
| 2 Mock journey | H fleet, capacity and missing_exit distinguish completion, retained occupancy and exit. No arbitrary remote delay tested. |
| 3 Overlap | H fleet and capacity exercise concurrency and refusal separately. No distributed merge. |
| 4 Duplicate command | C identity and M duplicate motion prevent repeat drive. Lost ACK/status exchange untested. |
| 5 Bad confirmation | H duplicate and C serviceGuards. No wire-level stale exit injection. |
| 6 Missing position | H interrupts and Q faultsAndEvidence. No independent physical rest proof. |
| 7 Link loss | H link_loss preserves work, Q shows timeout. No hybrid export or OD9 alternative tested. |
| 8 Restart | C restart, M recovery require new authority. No device reboot or GUI resume protocol. |
| 9 Rejected activation | M badProfiles, H profiles, Q profilesAndGeometry reject template and incompatible inputs. Live capabilities pending. |
| 10 Replacement | H profiles changes layout between runs. Live revision replacement and isolation pending. |

## Fault matrix

F = expect the fleet to interrupt, retain assignments and work, withhold the cohort score and avoid fallback or recovery. In the reference travel fault A stays aboard, B/C remain assigned to their cars and D/E unreleased. I = expect stop and inhibit, never infer rest from the request. Component rows have no coordinator, passengers or GUI under test. For those rows the future integration expectation is F on critical failure, no invented service and a visible fault. Actual observations below are limited to the named level. OD9 remains provisional.

| Injected case and starting state | Expected controller / fleet / passenger | GUI expectation | Observed evidence | Physical follow-up |
|---|---|---|---|---|
| Emergency on first moving sample | I / F | Emergency, no current value | H Q 430 ms, visit 2 retained, last valid 420 ms | T2 T8 |
| Missing position during motion | I / F | Missing | H Q 430 ms, no arrival | T4 T2 |
| Stale position during motion | I / F | Stale | H Q 430 ms despite traffic | T4 |
| Invalid position on travel | I / F | Invalid | H position fault, Q no current reading | T1 |
| Contradictory position in transit | I / F | Contradictory | H Q quality retained, no credit | T1 T4 |
| Suppressed link in transit | I / F | Link timeout | H Q timeout, H 520 ms and alternate 517 ms | T4 T2 |
| Door opens during motion | I | Component | M unexpected door tripped | OD4 T2 |
| Overload before departure | Inhibit start | Component | M overload blocked, C unknown and nonfinite also rejected | T3 |
| Either limit or both while moving | I | Component | C M individual and conflicting trips | T1 T2 |
| Suppress frames after stop request | No confirmed rest | Component | M remains stopping during gap, C late evidence faults | T2 |
| Remove hold confirmation | I, withhold service | Component | M no holding confirmation and C arrival fault | T8 |
| Suppress exit after destination opening | Keep work, no inferred exit or full score | Incomplete | H one destination with no exit, Q missing-exit script | OD6 |
| Replay confirmation during service | Ignore duplicate, single credit | Complete once | H counted duplicates, unchanged objective, Q completion | OD8 |
| Expire active visit at horizon | I / F | Not injected in UI | H 3600 s, two visits pending, C expiry | OD8 T4 |
| Restart in motion with old authority | Inhibit, require fresh context | Component | C restart and M restart retained incomplete work | OD3 OD9 |
| Attempt 257 during active pickup refusal | I / F, retain failed attempt | Not injected in UI | H 105 ms, 256 attempts, 513 captures, no rest reading | T7 |
| Lose protection while moving | I | Component | M protection lost, C inhibit | OD3 T8 |
| Encoder contradicts travel | I | Component | C M disagreement tripped | OD2 T1 |
| Skip target samples in motion | I, no arrival | Component | M raw plant passed 100 mm to 102 mm, no auto-stop | T1 T2 |
| Restore heartbeat after timeout | No automatic movement | Component | C watchdogs and M recovery require deliberate authority | OD9 |

Mock drive follows controller actions. Ideal simulated stopping and holding cannot establish inertia, load retention, braking distance or safety. The [mock evidence](MOCK_HARDWARE.md) includes history exhaustion without silent eviction. C-02 and C-03 remain open for unsupported output cases. No hybrid CSV writer is implied.

## Regression and determinism

Windows 11 x64, Intel Core 7 240H, UCRT64 GCC 16.2.0, CMake 4.3.1, Ninja 1.13.2, Qt 6.11.2. Two fresh Debug trees with libstdc++ assertions and strict warnings. GCC syntax check of the extended test also passed with warnings as errors. GCC did not resolve libasan.a or libubsan.a. No sanitizer result claimed.

| Final group | Passed | Failed | Skipped | Unit |
|---|---:|---:|---:|---|
| Headless | 28 | 0 | 0 | CTest entries |
| Qt including headless | 32 | 0 | 0 | CTest entries |
| C | 39 | 0 | 0 | named cases |
| M | 32 | 0 | 0 | named cases |
| H | 10 | 0 | 0 | named cases, 1,158 checks |
| Hybrid GUI | 13 | 0 | 0 | QtTest including setup and cleanup, 11 named |
| Standalone GUI | 11 | 0 | 0 | QtTest including setup and cleanup |
| Trace GUI | 5 | 0 | 0 | QtTest including setup and cleanup |
| Remote GUI | 16 | 0 | 0 | QtTest including setup and cleanup |

Groups overlap. The initial Qt CTest run passed but the remote binary skipped six internal cases without a selected interface. The final run selected an assigned VirtualBox host-only IPv4 and ran all six. Separate text reports checked the other three Qt groups. Offscreen plugin size-hint warnings do not verify native scaling.

- Standalone physical_demo (host only), 20 originals, both 20 exits with 40 stops and zero failures. ETD ended at 144.500081 s with 1224.579853 passenger-seconds, nearest at 185.391341 s with 1451.856923 passenger-seconds. This is one fixture, not a general ranking. The two-process loopback completed two passengers. Absent, malformed and disconnected peers did not trigger local substitution.
- Hybrid normal, both policies: 5/5 destinations and exits, A/E on MockCar, B/D on Pine and C on Cedar. D arrived during travel. Visits included consecutive floor 2 service. Final time 36.070 s, independently summed original call to destination-open times 55.235 passenger-seconds. H also recomputes after refusal, including a successful retry on another car and a separate exhausted path with a pending attempt and no score.
- Emergency, both policies: 0.430 s, three released and assigned unfinished, two unreleased, zero destinations, no objective. For each policy and script the entire CLI trace matched byte for byte across two headless runs and one Qt-build CLI run. No cross-platform, distributed or wall-clock determinism claim.
- H retained seven baseline groups (33 documented variants, 539 checks). Three additions exercise 31 run calls: observer_replay compares two policies and four scripts at no observer, every boundary and every 37th boundary (24 calls), future_demand changes ID, time and route of the last request and compares every journal field before 30 s (4), varied_motion tests two accepted door modes and one rejection (3). Replay checks the entire formatted trace plus typed transition actions, reasons, outcomes, passenger clocks and terminal delivery. These comparisons do not serialize every private sensor value. PC collision avoidance reserves original IDs, so identical retry ID strings are not promised for suffixes colliding with generated IDs. No future route or time is submitted.
- H varied_motion places the mock third at 80 mm pitch, 32 mm/s and 64 mm/s² with synthetic travel both ways. Initial multi-tick actuator input correctly failed admission. It is now a negative test alongside the supported one-tick actuator and manual positive cases. H and Q also exercise -1, 0 and 2, changed identity and position, and the four-floor default. M rejects malformed JSON, calibration and selector changes and the physical template. H rejects incompatible geometry, capacity conversion, motion and timing. No production defect requiring correction was found.
- Q covers all nine scripts, Stop, Reset, shutdown, pending terminal retention, rapid cycles and the two policies. ETD at 1x, 4x, 20x and unpaced matched headless assignments, trip stages, journal count, end time and objective. One protected latest-value slot, approximately 25 ms refresh and separate terminal delivery permit skipped intermediate views. No Hybrid Physical, pause or single-step. Cancellation waits for existing work boundaries.

## Host load observations

Three separate process launches per row. CLI ETD normal with trace redirected to disk. Elapsed includes startup and output, measured by Python perf_counter until process exit with roughly 1 ms polling. PeakWorkingSetSize from Windows GetProcessMemoryInfo sampled while alive gives observed high-water readings in KiB, possibly missing a final increase. It includes shared resident pages and is not heap or a hard bound. GUI timing is the in-test elapsed timer, not process startup. No controlled CPU isolation.

| Input | Attempts / exited / unfinished | Virtual s | Journal rows | Elapsed ms | Observed peak KiB |
|---|---|---:|---:|---|---|
| First call only | 1 / 1 / 0 | 10.970 | 16 | 27.8, 15.4, 11.9 | 6808, 6804, 6752 |
| Reference | 5 / 5 / 0 | 36.070 | 81 | 13.7, 14.6, 16.2 | 6796, 6596, 6804 |
| R000–R255 | 256 / 256 / 0 | 2050.940 | 4351 | 180.2, 166.0, 213.2 | 9176, 9120, 9464 |
| Q extendedFleet | 256 / 256 / 0 | 2050.940 | 4351 | 225, 285, 239 | 42376, 42384, 42368 |

Q recorded 18, 24 and 15 callbacks on a 10 ms timer. This demonstrates progress, not maximum display lag, guaranteed frame rate, real-time service or ESP32 performance.

H limits and source review confirm the exclusive 3600 s horizon, 256 attempts including retries, 512 planned visits, 16,384 journal rows, 256-byte car/request IDs and at most 513 initial/paired captures. Endpoint limits are three cars, 512 queue entries, 256 history entries, 16 MiB text and 1,000,000 floor entries. The display samples at most 32 floor labels. Active expiry and retry exhaustion were injected. The 256-call run is not journal saturation. S tests smaller evidence and plan budgets, M tests its own separate history ceiling. No independent saturation claim for every bound.

## Reproduce

Use the [Windows kit](../README.md#build-and-run-on-windows) with CMake, Ninja and the UCRT64 bin directory on PATH. Select only the assigned address of an isolated host-only adapter using [remote test guidance](REMOTE_EXECUTION.md). This command expects exactly one such IPv4. Use fresh ignored paths.

~~~powershell
$adapter = @(Get-NetAdapter | Where-Object InterfaceDescription -Like 'VirtualBox Host-Only*')
if ($adapter.Count -ne 1) { throw 'Select a single isolated host-only adapter' }
$ip = @(Get-NetIPAddress -InterfaceIndex $adapter[0].ifIndex -AddressFamily IPv4)
if ($ip.Count -ne 1) { throw 'Verify host-only IPv4' }
$env:SMART_ELEVATOR_TEST_PRIVATE_IPV4 = $ip[0].IPAddress
foreach ($mode in 'OFF','ON') {
    $b = "build/task9-$mode"
    cmake -S . -B $b -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_PREFIX_PATH=C:/msys64/ucrt64 "-DSMART_ELEVATOR_BUILD_GUI=$mode" "-DCMAKE_CXX_FLAGS=-D_GLIBCXX_ASSERTIONS -Wall -Wextra -Wpedantic"
    cmake --build $b -j 6
    ctest --test-dir $b --output-on-failure
}
g++ -std=c++17 -Wall -Wextra -Wpedantic -Werror -D_GLIBCXX_ASSERTIONS -Iinclude -fsyntax-only tests/hybrid_tests.cpp
Get-Content build/task9-ON/qt_remote_result.txt -Tail 3
foreach ($n in 'qt_hybrid_tests','qt_gui_tests','qt_trace_tests') {
    & "build/task9-ON/$n.exe" -platform offscreen -o "build/task9-ON/$n.txt,txt" | Out-Null
    Get-Content "build/task9-ON/$n.txt" -Tail 3
}
$inputs = 'examples/hybrid-config.json','config/physical_elevator.mock.json','examples/hybrid-requests.csv'
foreach ($policy in 'etd','nearest') {
    foreach ($script in 'normal','emergency') {
        foreach ($id in 'OFF','OFF','ON') {
            & "build/task9-$id/simulate_hybrid.exe" @inputs $policy $script --trace
        }
    }
}
~~~

Expect CLI exit 0 for normal and 2 for emergency. Compare raw stdout for identical arguments using subprocess capture in binary mode. For load replay use the same CSV header and first row alone or rows R000 to R255 with time_s = 8 times the zero-based index, src 0 and dst 1. Run qt_hybrid_tests with the extendedFleet selector and a separate -o text file three times. Local CTest records are under each build's Testing/Temporary directory. Generated logs and timing inputs are outside the submission.
