# Physical-car controller

**Task 5 · Approved and complete for the hardware-independent host controller. Task 6 awaits explicit owner authorization.** The [controller](../include/smartelevator/physical_controller.hpp) and [transition logic](../src/physical_controller.cpp) implement a single-car decision model under the [interfaces](HYBRID_INTERFACES.md), [architecture](HYBRID_HLD.md) and [SRS](SRS.md). Outputs express intent. No device, network, configuration parser, fleet simulator or GUI consumes them here.

## Ownership and input contract

One serialized caller owns one noncopyable C++17 Controller. Construct it with an immutable typed Profile and a nonzero boot identity. Supply events to `process(now, event)` in monotonic milliseconds. The returned Transition contains the controller time, before and after state, outcome, requested action, reason, next evidence or authorization needed and any associated outstanding visit. Record each input and result together. Only the result boundary writes the state. There is no background progress, sleep, implicit system clock or unbounded event log.

- The PC retains assignment, order, passenger evidence, original clocks, retries and evaluation. A trusted execution boundary must validate the current head visit, authorization, expiry, session, profile and target before submission. This component cannot authenticate callers or inspect a fleet plan. Its context checks provide additional local rejection. No destination score, boarding, exit or capacity change originates here.
- Profile supplies a revision, ordered served floor labels and increasing heights in mm, start, travel bounds, arrival tolerance, maximum model mass in g, sample and link age limits, encoder requirement and door mode. A future upstream boundary must normalize coordinates, validate reachable floors, qualified protection, calibration, capability agreement and bindings. Local checks reject nonfinite or inconsistent geometry, overlapping zones, absent start and invalid positive bounds. Profile and landing storage are fixed at construction. No profile edits during a run.
- Observation is a coherent acquisition frame. Each field carries quality (valid, missing, invalid, stale, contradictory or not applicable). The frame preserves the common acquisition time and a separate last confirmed link-progress time. Future adapters must supply a genuinely coherent frame, never restamp older values. Asynchronous sampling needs reviewed alignment and freshness checks upstream. Only an unselected encoder may report not applicable. A selected or reported encoder must agree. Door opening means verified sufficient opening.
- Position, motion, door, load, upper and lower limits, emergency stop, protection status, holding indication, encoder and link are inputs. The caller supplies validated units, measurement plausibility and positive protection evidence. The controller rejects unsafe load, unavailable required data, contradictory motion and hold, either active limit, invalid position, unsafe doors, emergency or lost protection. It conservatively blocks both directions at either limit. Limit escape and off-landing rescue are outside this model.
- Tick advances watchdogs independently of PC messages. Check old ages and active authority **before** accepting replacement observations. Age reaching its bound or time reaching visit expiry invalidates permission. Future, regressing or repeated sample timestamps fail closed. A repeated heartbeat cannot extend its deadline. Inject monotonic events at or before every deadline and immediately on hazard detection. The host test driver supplies these events. An embedded scheduler would need independent measured deadlines.

## State transitions

The table lists progress edges. Valid non-progress observations and ticks retain the current state. Unexpected commands reject with no action. Safety faults override ordinary transitions, including replays. A controller action never constitutes confirmation of its own effect.

| From | Required input and guard | To and output |
|---|---|---|
| inhibited | Fresh secured start, closed door, valid session and explicit supervised Enable with reconciliation | ready, no movement |
| ready | Authorized Visit for a different served floor, valid interlocks and current held position | starting, request up or down |
| ready | Authorized visit at the current landing | stopping, request stop and hold without travel |
| starting | Post-command observed travel in the requested direction outside the target zone | moving, await target |
| starting or moving | Enter target zone with correct observed travel, or rest there after previously observed travel | stopping, request stop and hold |
| stopping | Later acquisition inside zone with confirmed rest and holding | holding, verified stop eligible for Open |
| holding | Matching Open authority | opening, request actuation only for powered doors |
| opening | Later observation of sufficient opening at the secured stop | service, await external permission |
| service | Matching ServiceRelease from the PC | closing, request closure only for powered doors |
| closing | Later observed closed door at the secured stop | ready, retain closed visit for replay |
| Any | Interrupt, restart, watchdog expiry while enabled or critical sensor fault | fault, request immediate stop and inhibition |
| fault | New safe observations and deliberate recovery as described below | ready, no movement |

Starting may wait at the prior landing for movement. An apparent jump to rest at the target without observed motion faults. A first valid moving observation already in the target zone may request stopping, but arrival still needs a separate later sample. During travel, check direction, reverse displacement relative to furthest progress and overshoot. The injected position tolerance also bounds reverse deviation in this host model. Any physical use requires qualification of that assumption. Loss of rest or hold after verification, early closure during service or an uncommanded departure faults. Manual doors use identical evidence gates without actuator actions.

## Authorization, replay and faults

The following are internal binding choices for this component. They do not define wire encodings or change EX3 identifiers.

1. Enable requires current boot, matching profile revision, a strictly newer nonzero session and explicit supervisor and reconciliation flags. First readiness always requires the configured start even after a startup fault. A restart event requires a newer boot identity. Use a fresh object and globally fresh context after actual power loss.
2. Each Visit binds boot, session, profile, operation, visit, plan revision, served target and exclusive expiry. The trusted caller maps ordered work to contiguous operation and visit ordinals starting at one per session. Revisions are positive and nondecreasing, allowing successive visits from one plan. Appends cannot mutate active work. A visit authorizes travel through verified closure. Open and ServiceRelease require the same immutable visit and the right phase.
3. Retain one active and one most recently closed visit. Exact accepted repeats in that window return replay with no action. Reject changed content under a retained operation, older unknown ordinals, gaps, stale contexts and invalid targets. Refuse counter wrap. Never infer that a repeated or rejected request succeeded. The PC must preserve the complete audit and retire prior authority before authorizing a new session.
4. A rejected order leaves valid work in place. Expiration of active work, unsafe observations, clock failure, explicit interruption or restart latch fault with stop and inhibit. Clear cached evidence and retain incomplete work. Neither a stop request nor fault state certifies physical rest. New evidence can indicate rest and holding while inhibited. The secured query reports current injected evidence only.
5. Require post-fault acquisition and link progress, confirmed rest and holding at a mapped landing, closed door, restored interlocks, newer session and fresh deliberate Enable. Reconcile the incomplete operation externally before clearing it. Reconnection, safe samples or restored power alone cannot clear the fault. Recovery never commands travel. Reissue only independently authorized fresh work.
6. The last fault reason and saturating count survive recovery in memory. The caller must retain transitions for full history, including superseded faults. No storage survives process or device loss. Controller restart here is a logical injected event on the continuing monotonic timeline. A new clock epoch requires upstream reconciliation.

## Provisional host conventions

The following decisions apply to this milestone only. Review them before binding the controller to a physical profile or transport.

| Current convention | Future review |
|---|---|
| Coherent observation frame with a distinct heartbeat | Independent sensor clocks may need per-signal acquisition timestamps and bounded skew. Never republish an old reading under a newer acquisition time. |
| Contiguous operation and visit ordinals within a session | Map external identifiers and plan lineage explicitly. Before exhaustion, inhibit new work and reconcile under fresh authority. The host checks the maximum before incrementing. |
| Either active limit blocks both directions | A directional escape procedure would require separate mechanical and safety review. |
| Recovery only at a verified landing | An interrupted car between floors stays inhibited. Supervised rescue requires an independent procedure. |
| Arrival tolerance also bounds reverse movement | Sensor noise and drivetrain behavior may require a separately calibrated reverse-motion tolerance. |

These choices do not fix the mechanical design, profile format or deployment. No automatic rescue or per-sensor timing implementation is included.

## Verification and limits

[Controller tests](../tests/physical_controller_tests.cpp) are a separate CTest entry named `physical_controller_tests`. They inject synthetic frames and time directly. They exercise the controller side of V03, V05–V13 and V16 where applicable. They cannot satisfy bench or model acceptance.

| Test group | Evidence checked |
|---|---|
| Startup and configuration | Inhibition, invalid geometry, initial floor after a fault, explicit readiness, alternative two-floor and nonuniform three-floor profiles |
| Travel and service | Both directions, no-travel visit, movement before arrival, stop request, hold, manual and actuated door intent, correlated release and observed closure |
| Interlocks | Open or missing door, invalid or stale position, overshoot, overload, unknown load, both limits, emergency, protection, encoder, contradictory motion, cumulative reversal and missing hold |
| Authority and history | Wrong identity, expired command, active expiry, conflict, out-of-order work, replay without side effects and rejection beyond the retained window |
| Faults and time | Independent link timeout, restoration without recovery, restart with incomplete work, rejected stale sessions and invalid clock evidence |
| Repeatability | Compare 100 repetitions of one ten-event trace against its reference, including times, states, actions, reasons, outcomes, next requirements and operation IDs |

**Host record against Task 4 baseline `7b39461`.** Windows, GCC 16.2.0, CMake 4.3.1, Ninja Debug, fresh headless and Qt build directories. The final controller was rebuilt in both after adding startup and cumulative-reversal guards. CTest passed 26/26 headless and 29/29 Qt-enabled entries with zero failed or skipped entries. The second suite includes the first. The remote Qt group reported 16 passes without skips using software peers and a host-only LAN interface. The initial 35 cases passed. Final review added four groups covering hazard precedence at transition boundaries, overdue stopping evidence, nonfinite profile and position values, and maximum boot/session IDs and invalid operation ordinals. The operation counter wrap guard was inspected in code rather than exercised through an entire 64-bit session. Both full suites passed again with 39/39 controller cases. Ten direct headless repetitions matched the case output of a separate strict warning build with standard-library assertions. The available linker could not locate ASan and UBSan runtimes, so no sanitizer result is claimed.

To repeat on a configured host, use the [build instructions](../README.md#build-and-run-on-windows) and run `ctest --test-dir build/final-headless -R "^physical_controller_tests$" -V` for the individual case output.

**Remaining gates.** A future mock adapter can translate action requests to deterministic observations and feed independent ticks. No adapter or execution transport is implemented here. OD1–OD10 and T1–T8 retain their [SRS status](SRS.md#open-decisions). The PC critical-fault policy, passenger confirmation, hardware, door implementation and deployment remain open. Local model inhibition never decides fleet availability. Stop requests cannot prove stopping distance, holding, isolation, emergency response, independent mechanical protection or prevention of descent. No hardware access, embedded timing qualification or safety certification is implied.
