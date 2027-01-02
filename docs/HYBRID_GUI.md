# Hybrid Mock in the simulation console

**Task 8 · Approved and complete for software-only hybrid GUI integration.** This is a software demonstration.
There is no direct motor control or physical execution mode. The [architecture](HYBRID_HLD.md),
[execution interfaces](HYBRID_INTERFACES.md) and [Task 7 hybrid contract](HYBRID_INTEGRATION.md)
continue to govern assignments and service.

## Run on Windows

Use the [existing Windows kit](../README.md#build-and-run-on-windows) with CMake 3.22+,
Ninja, GCC and Qt 6 Widgets, Network and Test. From the repository root in PowerShell:

```powershell
$env:Path = "C:\msys64\ucrt64\bin;$env:Path"
cmake -S . -B build/task8-gui -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_COMPILER=g++ -DCMAKE_PREFIX_PATH=C:/msys64/ucrt64 -DSMART_ELEVATOR_BUILD_GUI=ON
cmake --build build/task8-gui --parallel 4
& .\build\task8-gui\elevator_gui.exe
```

1. In the header, switch **Standalone · Virtual fleet** to **Hybrid Mock · Synthetic fleet**.
   Standalone still defaults to Compare both. Its local ETD, nearest, comparison, remote loopback
   and remote ESP32 LAN choices all execute virtual cars. An ESP32 allocator does not operate a lift.
2. Choose **Queue-aware ETD** or **Nearest source**. Hybrid offers one local policy per run.
   Remote allocation, simultaneous comparison, generated demand and physical profiles are excluded.
3. **Scenario files** shows the three paths. The build copies the [logical building](../examples/hybrid-config.json),
   [synthetic profile](../config/physical_elevator.mock.json) and [CSV](../examples/hybrid-requests.csv)
   beside the executable in their respective subdirectories. Browse to substitute compatible files.
   The existing GUI importer and mock parser read the inputs on the worker. Task 7 checks compatibility
   before releasing calls. Validation errors reopen the file controls. Passenger mass is 70 kg.
   The non-operational physical template is rejected.
4. Choose **Normal**, **4x** and **Start run**. Inspect Controller, Visits and Passengers.
   Repeat with **Emergency** at 1x to see the first moving mock visit interrupted.
   A motion fault script requires actual mock travel. Missing exit requires destination service.
   No script assigns an elevator or guarantees that a particular car will travel.

## Reading the display

- The existing BuildingView shows a single building. Every lane has a persistent execution label.
  The virtual engine supplies its current position and phase. The mock position uses validated
  millimeters, the first landing and the checked pitch from the nominal model. The label tracks the
  last passed logical floor. A crossing does not establish arrival. The mock cabin follows sampled
  position without extrapolation. The latest allocation highlights the selected car and endpoints.
  The floor axis samples up to 32 configured labels. Drag to pan and use Ctrl + wheel to zoom.
- **Controller** separates the last requested action and timestamp from observed motion, verified
  rest and hold, open/closed contact, travel limits, protection, emergency, encoder, link progress,
  acquisition time, observation age, synthetic grams, mapped kg and operation/visit target.
  Values have units and provenance. Valid, missing, invalid, stale, contradictory and not-applicable
  readings remain distinct. An unavailable reading cannot be interpreted as zero.
- **Visits** lists the active or next head, ordered stops including repeats, door state, assignments
  and destination completions by car. **Passengers** preserves original and attempt IDs, route,
  assignment and lifecycle, including failed pickup and subsequent retry. Scroll for long queues.
  Only attempts already created by the coordinator are listed. Counts of unreleased originals are
  presentation data and never go to the allocator.
- The objective comes from the inherited Evaluator and is shown only for a complete run. Released
  unfinished counts originals without destination evidence. At destination counts cumulative
  completions, including passengers who have since exited. Exit and capacity release follow separately.
  A dash means no full score is available.

## Execution boundary and controls

The optional [observer](../include/smartelevator/hybrid_view.hpp) on [hybrid::run](../src/hybrid_run.cpp)
avoids a second event loop. The headless caller supplies no observer. After due work has settled,
before the next existing time advance, the worker may request a snapshot and wait or cancel.
An unconditional final snapshot follows evaluation. No refresh advances logical time. The observer
never passes data to the allocation engine. The [adapter](../src/hybrid_car.cpp) retains the last
accepted observation even when the controller clears its sample. Failed frames are kept separate.

[HybridPane](../src/pc_gui/hybrid_pane.cpp) owns one per-run worker thread. It copies the input
selection and establishes the caller's floating-point environment. A single protected slot replaces
older display samples with immutable values. The main thread polls every 25 ms. Brief phases can be
skipped on screen, especially unpaced. Journal facts, assignments and the final outcome remain
authoritative. A new job cannot receive the previous job's samples.

- 1x, 4x and 20x request pacing of the whole synthetic run. Unpaced removes waiting.
  These are playback choices, not wall-clock guarantees. Select before starting.
- Stop wakes the pacing wait and requests termination at a coordination boundary.
  Reset cancels, joins and clears the run. If completion or a critical fault reached the
  worker slot before the next poll, Reset presents that unseen result first. A second Reset
  dismisses it. Operator cancellation itself does not require a second Reset.
  Closing and window destruction join the worker before disposing of the controls. Cancellation cannot
  interrupt an individual file read or an already executing same-time batch.
- Hybrid has no pause, resume or single-step control. The live quiescence and resumption conditions
  remain open. Standalone controls are unchanged.
- Emergency, link loss, missing, invalid, stale and contradictory position scripts exercise the
  existing devices and controller. Duplicate confirmation and missing exit exercise the evidence path.
  On fault the display hides the unconfirmed cabin, preserves the last valid position with age,
  distinguishes an inhibition request from rest and shows interrupted work. Reset starts no movement.
  There is no automatic recovery, reassignment or fallback.

The worker owns the simulation, not the Qt widgets. Each view copies car and passenger
values, including the last accepted frame and any rejected sample. The building holds an
aliasing shared pointer to the same immutable view. The worker publishes at most once per
25 ms of host time during playback, plus the terminal view. One mutex protects cancellation
and the replaceable slot. The GUI joins before reading final errors or deleting the worker.
The worker does not queue per-event UI callbacks. A late Stop cannot overwrite a completed
or faulted terminal view.

A refresh scans the bounded journal and attempt records, evaluates the observed cohort and
copies at most three car displays, 32 labels, 512 stops and 256 attempt rows. The journal
remains on the worker with a 16,384-record limit. The controller monitor uses a fixed set of
rows. Refresh cost grows with history, even though intermediate frames do not accumulate.

## Owner-reported Windows acceptance

The owner reported all eleven manual checks passed on the reviewed Windows dashboard.
This is separate from automated offscreen verification. The reviewer did not observe
the owner's session independently.

1. Select Hybrid Mock and load the default scenario.
2. Run ETD at 1x.
3. Inspect the controller and synthetic sensors.
4. Switch among Controller, Visits and Passengers.
5. Verify 5/5 completions and 55.235 passenger-seconds.
6. Inspect emergency fault presentation.
7. Inspect missing-position presentation.
8. Stop and reset an active run.
9. Start another run after a fault.
10. Exercise the inherited Compare both mode.
11. Resize the window and check readability.

## Automated verification

On Windows 11 with GCC 16.2.0, Ninja, CMake 4.3.1 and Qt 6.11.2, fresh Debug trees
passed 28/28 headless and 32/32 Qt-enabled CTest entries, zero failed or skipped.
The latter includes the former. Both ran the existing 39 controller cases, 32 mock cases
and 7 hybrid cases (33 variants, 539 assertions). Remote GUI reported 16 passes, no failures
or skips with the host-only interface. No physical board was used.

The [hybrid Qt test](../tests/qt_hybrid_tests.cpp) is one CTest entry with eleven named cases.
Qt reports thirteen passes including setup and cleanup. The final verbose run without screenshots
recorded 230 assertion calls (154 QVERIFY and 76 QCOMPARE). Optional captures add checks.
The following 37 execution or validation invocations include repeats and reference runs.
The script selector covers nine distinct scenarios with normal operation included.

| Case | Invocations | Task 8 coverage |
|---|---|---|
| standaloneAndControls | 0 | 1 modes and initial selection, settings and compact width |
| policiesAndPacing | 2 | 2–3 start and provenance, 8–10 both policies and expected results |
| sharedTimelineAndExit | 6 | 10, 17–18 both headless references and both snapshot frequencies per policy |
| concurrentMotionAndCancellation | 3 | 11–12 movement and commands, 19 stop, reset and restart |
| faultsAndEvidence | 8 | 13–16 sensor quality, emergency, timeout, duplicate confirmation and missing exit |
| profilesAndGeometry | 3 | 4–7 renamed second car, unequal gaps, mismatch and physical template |
| originalAndRetry | 1 | Failed pickup, new attempt and one original passenger |
| allPlaybackRates | 5 | Headless ETD reference and four complete GUI rates |
| rapidControlsAndPendingResults | 7 | Five rapid start/stop/reset cycles and two terminal-before-poll cases |
| extendedFleet | 1 | Unpaced 256-passenger synthetic workload |
| closeWhileRunning | 1 | 20 cancellation and close during paced execution |

Both policies reached 5/5 destinations and exits at the end of the normal fixture, with
36.070 s final time and 55.235 passenger-seconds. In the emergency fixture at 0.430 s,
three assigned passengers remained unfinished, two were unreleased and the objective was absent.
The Qt emergency case used ETD. Both policies were checked headlessly with both scripts.
All four headless traces matched the previous Task 7 executable byte for byte and repeated
identically. Observing every boundary or every 37th boundary yielded identical complete traces
to the unobserved runs for each normal policy. The ETD playback test compares final time,
objective, journal length, assigned cars and passenger stages at 1x, 4x, 20x and unpaced
against one headless reference. A separate strict GCC build with library
assertions and warnings as errors passed 539 hybrid assertions. The modified Qt translation
units and Qt test passed strict syntax checks.

The extended ETD case released 256 passengers at eight-second synthetic intervals from floor 0 to 1.
All exited. One unpaced offscreen run logged 4,351 records over 2,050.94 synthetic seconds,
with 221 ms elapsed on the host and 17 callbacks from a 10 ms GUI timer. This demonstrates
event-loop progress in this run. It does not measure peak memory, establish a latency guarantee
or qualify the physical system. The rapid-control case also withheld GUI polling until the
worker finished, then verified that both success and emergency evidence survived the first Reset.

### Reproduce tests and captures

```powershell
cmake -S . -B build/task8-headless -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_COMPILER=g++ -DSMART_ELEVATOR_BUILD_GUI=OFF
cmake --build build/task8-headless --parallel 4
ctest --test-dir build/task8-headless --output-on-failure
ctest --test-dir build/task8-gui --output-on-failure
$env:SMART_ELEVATOR_SCREENSHOT_DIR = Join-Path $PWD 'build/task8-gui/screens'
& .\build\task8-gui\qt_hybrid_tests.exe -platform offscreen -v2 -o build/task8-gui/hybrid_result.txt,txt
```

The existing remote LAN cases require the [host-only test setup](REMOTE_EXECUTION.md) to avoid skips. Set `SMART_ELEVATOR_TEST_PRIVATE_IPV4` to an assigned host-only interface address before CTest.
The local captures are real offscreen Qt widget grabs in the ignored screens directory:
`hybrid-motion.png` (concurrent travel), `hybrid-emergency.png` (unavailable mock position)
and `hybrid-complete.png` (passenger ledger). The offscreen plugin warns that it does not
propagate size hints. The tests do not qualify native desktop scaling, all monitor sizes,
frame latency, or sustained load.

OD1–OD10 and T1–T8 remain open under the [SRS](SRS.md). Future physical telemetry would
need an authorized source, trusted acquisition and receipt clocks, freshness and recovery
rules, calibration and independently verified protection. No physical safety, mechanical
retention or combined ESP32-S3 feasibility claim follows from synthetic execution.
Task 9 awaits explicit authorization.

## Synthetic session telemetry

In Hybrid Mock, select a **Session:** entry in **Mock script**, then **Start run**.
The read-only **Session** tab opens automatically. Use 1x for live inspection or
Unpaced for the terminal snapshot. Original scripts report Inactive on this tab.

- **normal** shows command target, ACK, operation stage and confirmed visits.
  Arrival, opening, transfer and closure show occurrence / receipt in virtual
  milliseconds. Age is snapshot time minus occurrence. Fresh means within the
  synthetic 250 ms window. Historical evidence can become stale without undoing
  a confirmed visit. Unknown means no sample. ACK alone grants no service credit.
- **delay exit** separates occurrence from delivery by one poll. **duplicate**
  counts suppressed frames. The ledger retains up to eight operations, newest
  first. Capacity exhaustion fails closed without eviction.
- **link loss** interrupts exit delivery. **restart** changes boot identity at
  closure. Inspect the outstanding plan head, retained samples and terminal
  fault alongside Visits and Passengers. Missing closure keeps the run incomplete
  even after confirmed exit. Stop cancels a simulation, never commands hardware.

Snapshots preserve the current run's bounded history even when frames are
coalesced. The first terminal failure ends processing. Reset, input changes and
a new run clear the previous view. There is no persistent log, automatic recovery,
live hardware input or motion authorization. Intermediate ACK stages can occur
between frames. No physical timing or safety conclusion follows.

### Task 10E.5 manual verification

The operator confirmed that all three visual smoke tests passed in the Windows
hybrid GUI: **Session: normal**, **Session: link loss** and **Session: restart**.
These checks covered the synthetic Session tab only. They provide no hardware
or physical communication evidence.
