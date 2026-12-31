# Deterministic mock hardware and single-car scenarios

**Task 6 · Approved and complete for single-car host scenarios. Task 7 awaits explicit owner authorization.** This component exercises the actual [Task 5 controller](PHYSICAL_CONTROLLER.md) with synthetic observations on a host. A closed visit describes one controller operation. It gives no passenger credit. There is no fleet, physical device, firmware change, execution network or GUI integration.

## Reproduce the two demonstrations

From the repository root use the [existing Windows toolchain](../README.md#build-and-run-on-windows). The two commands write synthetic logs into an ignored build directory. Use fresh output names to preserve earlier captures.

```powershell
cmake -S . -B build/task6-headless -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_COMPILER=g++
cmake --build build/task6-headless --target mock_journey mock_hardware_tests physical_controller_tests
$profile = 'config/physical_elevator.mock.json'
.\build\task6-headless\mock_journey.exe $profile normal > build/task6-headless/normal.txt
.\build\task6-headless\mock_journey.exe $profile emergency > build/task6-headless/emergency.txt
ctest --test-dir build/task6-headless -R '^(mock_hardware|physical_controller)_tests$' -V
```

The [CLI](../tools/mock_journey.cpp) selects the more distant endpoint from the configured start, choosing the higher one on a tie. Travel demonstrations need at least two served floors. A zero exit means the requested demonstration produced its expected outcome, including an explicitly incomplete emergency visit. Usage errors return 2. Rejected input or an unexpected demonstration result returns 1.

## Roles and ownership

| Boundary | Responsibility |
|---|---|
| [Config loader](../src/mock_config.cpp) | Validate the synthetic subset and copy normalized geometry, limits, sensor requirements and timing into the existing typed Profile and mock-only parameters. |
| [Plant and Devices](../src/mock_hardware.cpp) | Keep raw synthetic position, speed, motion, holding, mass and contact state. Apply controller actions and produce coherent sensor frames. |
| [Runner](../src/mock_scenario.cpp) | Own one clock, one controller, the devices and ordered evidence. Inject scripted authority and observations through the public [controller interface](../include/smartelevator/physical_controller.hpp). |
| [Controller](../src/physical_controller.cpp) | Sole authority for authorization, action requests, interlocks, stop confirmation, door sequencing, latch and deliberate recovery. |
| [Scenario tests](../tests/mock_hardware_tests.cpp) | Supply explicit work, transfer and fault stimuli through the [mock interface](../include/smartelevator/mock_hardware.hpp). Inspect raw state, observations, transitions and pending work. |

### Configuration boundary

Only the [synthetic example](../config/physical_elevator.mock.json) and compatible mock variants are admitted. The [physical template](../config/physical_elevator.template.json) is rejected. The loader uses the vendored JSON dependency with a 64 KiB input bound, a depth bound of eight, closed objects, duplicate-key rejection and exact integer IDs. All 56 [profile paths](HYBRID_INTERFACES.md#profile-proposal-10) are required as keys in this subset, with null for unused options. The floor item keys recur for each landing. No real adapter is available.

| Group | Used in execution | Additional admission checks or explicit limits |
|---|---|---|
| meta | Profile label and positive revision | Version 1.0, mock mode, synthetic origin and calibration, null evidence reference, restricted labels, exact capability set. Elevator label is checked only. Use public synthetic labels. |
| geometry | Ordered integer labels, nonuniform mm positions, configured start, bounds and tolerance | Up-positive mock datum, non-overlapping zones, stopping and drift clearance, finite span. No EX3 building is loaded. |
| drive | Positive maximum mm/s and acceleration in mm/s², optional encoder requirement | Fixed mock adapter, synthetic motor and driver references, mock lift and positive polarity. Optional mock-encoder requires encoder capability and positive counts/mm. Consistency is injected without pulse simulation. |
| sensors | Normalized distance and grams, manual or actuated contacts, age ceiling | Exact synthetic calibration and limit labels. Actuated mode requires mock-actuator and actuation capability. Positive kg/g conversion is checked for finite mapped maximum only. No passenger mass accounting. |
| safety | Maximum model load and synthetic protection inputs | Required inhibition set and exact synthetic protection references. Check hold capacity, drift, stop displacement and durations. No dynamics of braking, creep, isolation or independent restraint are qualified. |
| execution | Telemetry period and heartbeat expiry in integer ms | Mock deployment, bindings, endpoint, protocol and correlation labels only. Acknowledgment duration is positive and below link expiry. No network. Period must be below both age limits, at most 60,000 ms and compatible with stop and hold intervals. |

These are host fixture constraints. The loader requires a full-speed step no larger than the arrival tolerance or stop distance. Positive acceleration must yield a representable first step. Extremely small steps, long routes or incompatible fixture values may still exhaust the bounded run. No conversion from a physical profile is attempted.

## Motion and event order

1. Only a controller up or down action enables travel and selects the authorized visit target. Each explicit step increases speed by acceleration times elapsed seconds, capped at configured speed. Displacement uses the updated speed times the interval. Only the travel envelope bounds position. The drive has no target coordinate. It continues through a missed landing until a controller action stops it. At an envelope boundary the end switch reports the restriction on the next available sample.
2. Advance the plant under the previous action and advance synthetic time by the configured period, shortened to the first outstanding freshness, heartbeat or authorization deadline. Send Tick before publishing a replacement sample. A watchdog trip ends that step and applies stop and inhibition immediately in the model.
3. Otherwise apply pending actuator intent and explicit stimuli, acquire one coherent frame unless suppressed, then process it through Controller. Commands at this time follow in caller order. Record input, raw state and transition before applying each action. Reject direct frame or tick injection through the script command entry. Never retry rejected work automatically.
4. A stop or inhibit request immediately cancels velocity and sets the ideal synthetic holding indicator in the plant. This models instantaneous actuator response, with no coasting, braking or mechanical retention calculation. The triggering observation stays unchanged. Only a later valid frame can establish verified holding in Controller. Lost holding feedback can therefore disagree with raw state. Inhibition also clears pending door intent.
5. Manual contacts require external events. An actuator request changes the contact at the next available device step unless blocked. Neither mode enters service without a confirmed observation. Explicit mass changes persist. Only ServiceRelease authorizes closure. No weight change identifies a passenger.
6. A suppressed frame leaves controller evidence unchanged. A stale frame retains the cached values and original timestamps with stale position quality. Link progress may freeze while acquisition continues. Independent physical sensor timestamps would require a reviewed alignment boundary before constructing coherent frames.

## Scenario catalog

The following groups cover 32 named cases. Each check uses software evidence only. Test names and exact assertions are in the scenario tests.

| Cases | Expected observations and disposition |
|---|---|
| 1–5 | Upward manual visit, downward visit with mass removal, actuated contacts, consecutive same-floor visits and a three-floor map at −20, 0 and 73 mm. Verify action direction, later stop confirmation, blocked door, explicit release and closed visit. |
| 6–7 | Excess mass and an open contact prevent departure without pending work or displacement. |
| 8–18 | Unexpected opening, missing and stale position, contradictory limits, each end switch, emergency intervention, invalid range, contradictory position, reversed motion report and lost protection. Stop and inhibit, preserve incomplete work and refuse renewed motion. |
| 19–20 | Frozen heartbeat trips at a synthetic 95 ms deadline between samples. Duplicate travel has no action and conflicting target reuse is rejected. |
| 21–23 | Withhold hold confirmation then suppress frames. Restart in transit. Interrupt before movement and require explicit reconciliation plus a fresh session before new travel. |
| 24–25 | Reject template, missing fields, malformed JSON and incompatible variants. Compare complete normalized histories for both demonstrations byte by byte. |
| 26–28 | Reject inconsistent selected encoder, bound history without eviction and expire visit authority between frames. |
| 29–32 | Vary speed and acceleration via JSON, miss a target during a frame gap, suppress all post-stop evidence and stall manual opening to the history limit. |

The overshoot test advances 1 mm per sample toward 100 mm with a 1 mm tolerance. Three suppressed frames after 98 mm leave the plant moving at 101 mm. The next valid observation at 102 mm causes a position fault and inhibition with work still pending. Separate tests distinguish lost holding feedback from absence of any later sample. Duplicate door commands emit no second actuation. Renewed heartbeat alone cannot clear a fault. Invalid inputs include duplicate keys, unsupported bindings, nonfinite tokens and numeric overflow.

### Trace interpretation

The CLI identifies the scenario, synthetic profile, revision and period. Each row gives synthetic milliseconds, source, controller transition, action, outcome, reason, injection and pending operation (zero means none). Raw values list mm, grams, motion, held, door and speed in mm/s. Motion codes 0/1/2 mean rest/up/down and door codes mean closed/transitional/open. Work lists boot/session/profile/operation/visit/revision, floor and expiry. Frame fields give acquisition and heartbeat times plus value/quality pairs. Only valid measurements can support service. Compare raw state with reported evidence to see injected failures. The footer reports final state, pending work, fault count, last fault and disposition. A scenario label and result wrap the driver trace.

A 16,384-record ceiling bounds each run. Retained storage grows linearly up to that limit. Formatting also materializes the full text and temporary copies. The CLI travel loop consumes at least one record per iteration and exits on a state change or explicit budget error. A stalled scenario cannot grow the history indefinitely. Budget exhaustion aborts the host script, without certifying a stop. A step reserves room for both tick and frame. Excess work fails explicitly without evicting early evidence. Normalization uses ordered records, classic locale and 17-digit floating-point output. Repeatability applies to identical scripts, configuration and toolchain. No guarantee of identical bytes across arbitrary floating-point environments is implied. The reviewed Windows CLI produced 802,850 bytes for normal travel and 1,993 for emergency intervention. These verbose host diagnostics are unsuitable as an operational memory budget. Future integration needs separate bounded admission, fault retention and backpressure without discarding required service evidence.

For the supplied synthetic profile the normal demo requests upward travel at 10 ms, observes motion at 20 ms, requests stop at 15,160 ms, confirms holding at 15,170 ms and closes the visit at 15,200 ms. The emergency demo trips at 30 ms and retains operation 1. These simulated times are neither measured latency nor safety limits.

## Evidence boundary and next gate

**Task 6 host verification.** The initial Windows Ninja Debug builds used fresh directories with GCC 16.2.0 and CMake 4.3.1. After the review changes both configurations were rebuilt and passed 27/27 headless and 30/30 Qt-enabled CTest entries with zero failed or skipped entries. Both include 39 controller cases and 32 mock cases after final review (28 initially). The Qt remote group passed 16/16 with software peers. A separate strict warning build with standard-library assertions passed the mock cases. An additional CLI check loaded a temporary three-floor JSON file at −20, 0 and 73 mm with 50 mm/s speed and 100 mm/s² acceleration. Both upward and downward visits closed within the configured tolerance. Each CLI demonstration matched five additional headless executions and the Qt build's CLI byte for byte after both builds were updated.

This exercises configurable layouts under NFR-08 and deterministic controller histories relevant to NFR-02 in the [SRS](SRS.md). Fleet replay, passenger identity, distributed timing and physical safety acceptance remain separate. Future Task 7 work would supply authorized head visits and correlated service release from PC coordination, preserve the mock origin and reconcile observed facts with the PC journal. No integration is present. OD1–OD10 and T1–T8 remain open. Real retention, physical stopping, calibration, hardware suitability and ESP32 resource feasibility are unverified.
