# Hybrid fleet integration

**Task 7 · Approved and complete for software-only hybrid execution.** The [scope](PROJECT_SCOPE.md), [SRS](SRS.md),
[architecture](HYBRID_HLD.md) and [interfaces](HYBRID_INTERFACES.md) remain the design basis.
This demonstrates concurrent service with synthetic observations. It provides no physical evidence.

## Task 10E.1 execution boundary

**Host software only.** [ExecutionProvider](../src/hybrid_execution.hpp) is a private C++17 interface. The public run entry still validates the mock profile and constructs one [MockCar](../src/hybrid_car.cpp). The [session](../src/hybrid_run.cpp) borrows a provider for the run. There is no hardware selection or additional authority. Physical motion remains DENIED.

| Responsibility | Owner and contract |
|---|---|
| Allocation and scheduling | The existing local allocation endpoint selects a car. ServiceScheduler appends visits. The coordinator owns the plan, including removal of a failed pickup's paired destination and advancement on confirmed closure. |
| Submission | At a provider-eligible boundary the PC issues only the head Visit. It freezes boot, session, profile, operation, visit, revision, target and exclusive expiry. Later appends do not replace that identity. |
| Progress | submit may report submitted, received or accepted. A subsequent poll can advance that acknowledgment. The mock accepts synchronously after controller dispatch. Pending leaves work outstanding without resubmission. No acknowledgment contains service facts. |
| Local execution | The existing controller and synthetic devices remain inside MockCar. Its validated observations drive the current visit. Its capacity epoch, state projection and display remain available without granting the GUI authority. |
| Evidence | poll returns a visit-correlated batch of domain facts only after the provider validates execution. The coordinator checks acceptance, identity, head, target, time and stop/open prerequisites. It suppresses identical phase evidence within the active visit. A conflict or unknown visit fails the run. |
| Passenger accounting | Only the existing journal, registry and evaluator apply service credit. Destination opening with the onboard passenger and later exit remain distinct. Receipt cannot move the scoring clock. |
| Interruption | A provider error or operator cancellation interrupts the run and stops allocation. The mock preserves its original fault or reports interruption. Outstanding work remains visible. No automatic replacement, simulated success or complete objective is issued. |

The PC wakes at the earliest provider boundary, virtual event or original release. The provider must advance its next wake even when pending. Watchdog failures take priority. Otherwise virtual events precede service facts at that instant. The provider supplies occurrence time in the shared test clock. The coordinator stamps observation time when consuming the batch. Only facts known by the evaluation cutoff count. The ordinary mock retains zero delivery delay. The delayed fixture holds back a service batch until the next poll.

This is an in-process extension point. A future adapter would have to validate raw observations and translate them into these domain facts, map clocks, enforce bounded replay and handle lost acknowledgments and restart under the [execution specification](HYBRID_INTERFACES.md#separate-execution-communication). PC passenger identifiers are internal. No provider object or journal record is a wire message. The current single active visit, same numeric operation and visit counters, mock time grid, horizon and whole-run interruption are host conventions. OD7 and OD9 remain open. No transport, safety policy, hardware activation or combined workload qualification is included.

### Task 10E.1 verification

Before changing the coordinator, the existing hybrid suite passed 1,158 checks on
`d6f9e6bd8ad903def5dab9566b573c2c2f124db0`. For the example inputs below, each final
Windows build reproduced the matching baseline CLI standard output byte for byte with
`--trace`, including event order, decisions, timestamps and final status.

| Scenario | ETD bytes | Nearest bytes | Result for each policy |
| --- | ---: | ---: | --- |
| Normal | 6,086 | 6,090 | 5/5 exited, end 36.07 s, total call-to-destination time 55.235 s |
| Emergency | 2,410 | 2,414 | Interrupted at 0.43 s, 3 released unfinished, 2 unreleased, no complete score |

Both normal runs assigned A and E to MockCar, B and D to Pine and C to Cedar.
These are fixture outcomes, not a ranking of the algorithms.

The [execution boundary tests](../tests/hybrid_execution_tests.cpp) exercise eight
cases per policy. They delay acknowledgment and evidence, cancel after acceptance
alone, inject a provider failure, reject the wrong boot identity or visit, reject
premature evidence or missing door evidence, and replay a destination batch.
Delayed completion counts only after delivery and uses occurrence time for scoring.
Replaying the same facts within the active visit earns no second service credit.

Final Windows CTest results were 33/33 headless and 37/37 with Qt, including
1,158 existing hybrid checks and all 16 new cases in each build. The initial Qt
configuration had 36 passing entries. Regenerating CMake registered the new suite
for the full run. These checks exercise host software only.

## Reproduce

From the repository root in PowerShell with CMake, Ninja and a C++17 GCC kit on PATH
([Windows setup](../README.md#build-and-run-on-windows)):

```powershell
cmake -S . -B build/task7-headless -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_COMPILER=g++ -DSMART_ELEVATOR_BUILD_GUI=OFF
cmake --build build/task7-headless --parallel 4
ctest --test-dir build/task7-headless -R "^hybrid(_execution)?_tests$" --output-on-failure
$files = 'examples/hybrid-config.json','config/physical_elevator.mock.json','examples/hybrid-requests.csv'
$demo = '.\build\task7-headless\simulate_hybrid.exe'
& $demo @files etd normal --trace
& $demo @files etd emergency --trace
& $demo @files nearest normal --trace
& $demo @files nearest emergency --trace
```

The [CLI](../tools/simulate_hybrid.cpp) reads the [logical configuration](../examples/hybrid-config.json),
[synthetic profile](../config/physical_elevator.mock.json) and [ordered calls](../examples/hybrid-requests.csv).
Exit 0 means complete, 2 means incomplete (expected for this emergency), 1 indicates a usage or input error.
The emergency script interrupts the first observed mock travel. It cannot trigger if no mock travel occurs.
Omit `--trace` for decisions and totals only. The optional human-readable diagnostic first lists journal
facts in seconds, with PC, virtual or mock provenance, then controller transitions in milliseconds keyed
by attempt, operation, visit and accepted revision. Capture times can precede command times.
No hybrid output.csv is generated. [C-02 and C-03](OUTPUT_CSV.md) remain unchanged.

## Execution and time

- The [session](../src/hybrid_run.cpp) loads one ScenarioSource and one original TripRegistry.
  It configures one synchronous LocalEndpoint through AllocationEndpoint with the full three-car building
  and seed. Only released attempts and permitted ElevatorState batches reach the unchanged allocator.
  No remote handshake, network, GUI, fallback, second evaluator or manual assignment is involved.
- The existing SimulationEngine gets a private configuration copy excluding the named mock car.
  The existing ServiceScheduler appends one pickup/destination pair per decision on either path.
  Virtual execution, standalone RunSession and both allocation policies are unchanged.
- The [mock adapter](../src/hybrid_car.cpp) owns one [controller](PHYSICAL_CONTROLLER.md) and the
  [Task 6 devices and plant](MOCK_HARDWARE.md). A fresh, isolated instance uses boot/session 1/1.
  After an initial frame and supervisor enable, only the head visit crosses the controller boundary.
  Each operation binds the profile revision, consecutive operation and visit IDs, plan revision,
  target and exclusive run expiry. Appends preserve active authority. PC identity stays outside the controller.
- Advance to the earliest virtual fact, observation/watchdog boundary or original release. No sleeps.
  On a tick the plant advances under the prior intent, then the controller checks the old watchdogs
  before accepting a frame. Inhibition takes priority. Otherwise publish due virtual facts in engine
  order, then controller facts in causal order. Start eligible mock work on a grid boundary.
  Expose one canonical original at a time, then eligible retries by original index. Each synchronous
  response, binding, plan acceptance and post-plan capture finishes before another decision.
  Drain new same-time effects before advancing. Orders accepted between ticks wait for the next tick.
- Initial, pre-request and post-acceptance captures use one PC time. Mock acquisition remains separately
  recorded. At 1.005 s the latest validated frame was acquired at 1.000 s. Project observed travel to
  the last passed logical floor in the observed direction, respecting the last secured landing.
  A passed floor does not complete a stop. Preserve ordered visits, repeats, occupancy and mapped load.
  Stale or unavailable evidence cannot be replaced with a prediction. For this synchronous mock,
  service occurrence and receipt coincide. Distributed clock alignment remains open.

The standalone RunSession owns a virtual-only event loop, so the hybrid session repeats a
small part of PC orchestration: release sequencing, endpoint checks, capacity-epoch retry
admission and terminal handling. Keep these in sync when changing standalone conventions.
The hybrid adapter tracks only authorized work, entry reservation and the onboard attempt.
The scheduler still builds pairs, the controller governs local actions and the registry owns
passenger credit. A single journal sequence precedes registry application and final evaluation.

## Compatibility and evidence

The existing loader now retains the validated elevator label and kg per gram for fleet use.
The logical schema and mock profile are unchanged. Select by identity regardless of array order.
Require exactly three cars, matching served labels, matching start and at least two mock landings.
Each adjacent height gap must equal the numeric floor gap times the same pitch, with relative
tolerance 1e-10 for rate conversion. Check acceleration against that pitch too. The example maps
100 mm per floor, 20 mm/s and 40 mm/s² to 0.2 floors/s and 0.4 floors/s². Skipped labels can
produce unequal gaps. Reject incompatible geometry. Nominal prediction does not model the plant's
instantaneous stop, sampled motion or landing tolerance.

Manual door delays must align to positive whole ticks, actuated feedback takes one tick.
This fixture uses 10 ms frames, 100 ms opening and closing, and 200 ms transfers.
Use the inherited per-original service sample, rounded up to a frame with at least one fresh frame.
The logical capacity must fit the mapped envelope. A boardable mass must round-trip exactly.
Here 70 kg maps to 70 synthetic grams under the 200 g limit. No calibration is implied.

1. Check immutable visit lineage and target. Only the controller drives the plant. Require confirmed
   rest and holding within the target zone before recording a stop and authorizing opening.
2. Require fresh open evidence. Reserve entry only if capacity permits. At the assigned destination
   require the matching onboard attempt before recording destination completion at opening.
3. The PC triggers the particular head passenger's synthetic transfer after service time. Confirm its
   expected mass and open contact before boarding credit or physical exit. Weight alone identifies nobody.
   Release capacity on exit. Permit closure explicitly and wait for verified closure before removing the head.
4. Merge both sources into a single consecutive physical evidence sequence. Journal each fact before
   applying it to the one registry. Reject duplicate credit at the adapter using the one immutable
   confirmation per tick convention. This provides no distributed replay guarantee.
5. On pickup refusal preserve the attempt and remove its unserved destination. Reserve a fresh retry
   ID without collisions and retain the original clock. Consume currently available compatible car/exit
   epochs on retry release to prevent spinning. Fixed assignments never migrate.

## Observed host results

Both policies independently produced the following decisions and times for this fixture.
The agreement does not establish equivalent performance on other inputs.

| Original | Release (s) | Car | Path | Destination open (s) | Exit (s) |
|---|---|---|---|---|---|
| A | 0 | MockCar | Mock | 10.67 | 10.87 |
| B | 0 | Pine | Virtual | 6.00 | 6.20 |
| C | 0 | Cedar | Virtual | 16.00 | 16.20 |
| D | 1.005 | Pine | Virtual | 17.80 | 18.00 |
| E | 30 | MockCar | Mock | 35.77 | 35.97 |

All five exited, zero unfinished. Final closure was at 36.070 s. Virtual travel started at 0.400 s,
mock travel was observed at 0.420 s and D arrived during both. B exited during A's travel.
Mock secured stops were 0, 2, 2, 3. The [tests](../tests/hybrid_tests.cpp) independently sum
destination time less original call from passenger records and check the inherited Evaluator.
The contributions 10.670 + 6.000 + 16.000 + 16.795 + 5.770 give **55.235 passenger-seconds**.

In the emergency run A had boarded at 0.310 s. The controller inhibited at 0.430 s during
operation 2 toward floor 2. A, B and C retained their assignments. D and E remained unreleased.
Zero of five completed. No full score was issued. On a critical fault the provisional policy ends
the run, retains the interrupted operation and registry, stops dispatch and permits no automatic
recovery, replacement or reassignment. Recovery would need reconciliation and fresh authority.

## Verification and limits

Fresh Windows Ninja Debug trees with GCC 16.2.0 passed 28/28 headless and 31/31 Qt-enabled
CTest entries (the latter includes headless). Both ran 39 controller cases, 32 mock cases and
539 hybrid assertions. The inherited remote GUI group passed 16/16 without skips on a host-only
network. These GUI regressions exercise the existing application. The new path is headless.
A separate GCC build of the hybrid tests and integration sources with library assertions,
conversion and shadow warnings and warnings as errors passed all 539 assertions. The CLI passed
the same strict syntax checks. During development an assertion exposed a read after the controller
cleared a faulted observation. The final handler preserves the first fault without that access.
Two CLI invocations per policy and script produced byte-identical full traces within each pair.

The original 492 count measured executed assertions, including repeated checks in loops.
The final suite has **one** hybrid CTest entry with **seven** named cases and **33** distinct
input variants, counting policy changes and invalid admissions separately and excluding replay.
A separate decimal sum of the CSV calls and destination-open trace reproduced 55.235 s within
1e-10 s for both policies. The four CLI combinations are additional demonstrations.

| Named case | Variants | Task 7 scenario categories and checks |
|---|---|---|
| fleet_etd | 2 | 1 shared fleet, 2 service per car, 3 concurrency, 4 mid-travel call, 5 paired captures, 6 multiple mock riders, 7 correlated visits, 8 repeated floor, 9 tied releases, 18 complete replay |
| fleet_nearest | 2 | Same fleet and prefix with the baseline, including 5 and 18 |
| interrupts | 9 | 11 duplicate credit prevention, 12 missing/stale/contradictory readings, 13 link loss, 14 emergency, 15 incomplete evaluation, 19 fault replay |
| capacity | 4 | 10 refusal, retry in either direction, spent epochs and exit timing |
| profiles | 10 | 16 rejected configurations, 17 alternate building |
| rounding | 2 | 7 transfer at seven ticks and just above seven ticks |
| limits | 4 | 15 active expiry, off-grid retry exhaustion and two admission rejections |

Category 20 is covered by the inherited CTest entries, outside the hybrid executable.
These fixtures do not exhaust every input or prove distributed recovery. No real network
fault is injected into the hybrid path. Replay checks apply within this host build.

Additional fixed test variants use the same building unless specified:

- With Pine also at 0 and MockCar limited to 60 kg, Retry1 calls at 125 ms for 0 to 2.
  ETD assigns MockCar, then Pine on Retry2 after refusal. Nearest exhausts opportunities
  with Retry3 pending. Reversing the capacity restriction and naming the virtual car Alpha
  exercises a virtual refusal followed by mock service.
- Calls at 10.700 and 10.880 s bracket A's exit. Duplicate confirmations preserve the objective.
  Withholding A's exit after destination completion keeps capacity occupied and suppresses the total.
- Missing and stale position frames, heartbeat loss (520 ms, or 517 ms for a 97 ms deadline),
  emergency at a simultaneous release, replay and suffix independence are exercised.
  An alternate layout serves -1, 0 and 2 at 0, 100 and 300 mm with the mock car second.
  Nine incompatible input variants are rejected.

Host bounds are one synthetic hour (exclusive), 256 total attempts including retries, 256-byte
request and car IDs, 512 planned visits and 16,384 journal records. The admission limits bound
initial and paired allocation captures to 513. Retain controller changes and failures instead of
every tick. Visits advance through a finite sequence of phases, and even stalled travel is
bounded by the exclusive deadline. Each retry consumes a new capacity opportunity or waits.
An original at the horizon or a 257th original fails admission. Expiry during active work
or exhaustion on a retry with 256 attempts terminates without a score. The latter fixture
interrupts at 105 ms between frames and preserves the accepted work. Its inhibit command
does not certify rest. Diagnostics count unreleased originals separately from released
passengers still awaiting destination completion. The [report](../include/smartelevator/hybrid_run.hpp) exposes the journal, controller
evidence, batches, outstanding mock plan and registry for inspection. The [hybrid GUI](HYBRID_GUI.md) presents synthetic execution separately from commands.

All OD1–OD10 and T1–T8 in the [SRS](SRS.md) remain open. In particular this single-process
clock and stop-on-fault choice do not settle OD7 or OD9. The [10F.1 TCP bench](../esp32/README.md#task-10f1-execution-tcp-bench) shares
the command-only VisitPort with ExecutionProvider. It verifies receipt and rejection
over host loopback without supplying observations or joining the simulator event loop.
Live board transport, hybrid remote allocation, calibration, mechanical retention,
physical safety and combined ESP32-S3 feasibility remain unverified. Tasks 10E and 10F remain open.
