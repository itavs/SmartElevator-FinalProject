# Hybrid execution, communication and physical profiles

**Task 4 · Approved and complete as a flexible specification foundation.** Task 5 awaits explicit owner authorization. Approval leaves the profile format, hardware, mechanics, deployment, passenger and door evidence, timing limits and critical-fault policy open. This is a versioned design for the [hybrid architecture](HYBRID_HLD.md) under the [SRS](SRS.md) and [scope](PROJECT_SCOPE.md). No parser, controller, transport extension or runtime acceptance exists. Revisions to version 1.0 require owner approval, an impact assessment and repeatable compatibility checks. Task numbers refer to the [final project roadmap](../ROADMAP.md).

## What stays fixed

Standalone EX3 neither loads a physical profile nor starts an execution channel. Keep generation, import, local ETD, nearest-source, comparison, live remote ETD, GUI, traces and [restricted export](OUTPUT_CSV.md). Preserve the [allocation core](../include/smartelevator/allocation_engine.hpp), both scoring and prediction rules, eligibility, capacity, ties, all class JSON/CSV formats and the [allocation protocol](TRANSPORT_PROTOCOL.md). C-02 and C-03 still exclude unsupported outcomes from successful export.

In a hybrid run one dispatcher selects from two virtual cars and one controller-backed car. The PC owns released work, assignments on record, executable order, passenger history and evaluation. Only the local controller may permit physical movement. No adapter may reassign, reorder or infer service from a command. The mock path substitutes scripted device inputs at the same semantic boundary and labels every observation synthetic.

[RunSession](../src/pc_simulation/run_coordinator.cpp) currently asks [SimulationEngine](../include/smartelevator/simulation_engine.hpp) about every car. Future integration must route plan, capacity epoch, boarding eligibility, state, snapshot and final-state queries by ID. Simulate the two virtual cars only. Keep one PC ServiceScheduler and one accepted revision chain per car. Device evidence replaces simulated facts for the third car. Never run a shadow simulation for service credit.

## Profile proposal 1.0

[Mock example](../config/physical_elevator.mock.json) and [physical template](../config/physical_elevator.template.json) are design fixtures only. The future private operational location is tentatively `config/physical_elevator.json`. It is absent and must be protected from publication before use. Keep credentials, provisioning, evidence files and private hardware bindings out of public examples.

### Dictionary and provenance

The six top-level groups below are required objects. Each dotted path is relative to the profile root. Arrays use brackets for item fields. Require unique keys, finite numbers, exact integers within consumer ranges, nonblank strings and recognized fields. Reject unsupported versions, units, names or selectors. A reference must resolve to the compatible immutable record before use. Arrays of strings are unordered sets here.

- **R** required, **O** optional, **C** required when the stated condition holds and absent or null otherwise. Null means unresolved or inapplicable, never zero. Only a non-operational template may leave applicable required data null.
- **P** PC coordinator validates and owns the logical mapping or agreement. **C** in the consumer column means controller validates and uses the value locally. Both sides check the complete applicable profile before readiness.
- **Origin applies to every field and nested value.** Every mock value is synthetic, including identity, capability claims and bounds. All non-null template entries are provisional design declarations. No template value is a measurement. In a future physical profile, identifiers, selected adapters, mappings, conventions and budgets are approved engineering choices. Positions, calibration transforms, drive limits, sensing bounds, load scaling, timing and protection claims require revision-linked measurement or qualification records with units, conditions and uncertainty. Keep the underlying observations separate from approved limits. A label cannot confer approval.
- **Recheck codes** apply after every change in addition to version and activation checks. V repeats compatibility and evidence review. G repeats geometry, start and logical mapping checks. H repeats mechanical, drive, interlock and retention qualification. S repeats sensor calibration, freshness and dependent mapping checks. N repeats link, timing, load and deployment qualification. Repeat all dependent checks transitively, including H for changed geometry or sensing that affects safe motion.

### meta

| Field | Type | Use | Purpose, units and validation | Consumer | Recheck |
|---|---|---|---|---|---|
| `meta.version` | string | R | Supported specification revision, exact match | P | V |
| `meta.profile` | string | R | Unique profile label, no device identifiers | P | V |
| `meta.revision` | integer | R | Positive immutable revision within profile | P | V |
| `meta.mode` | string | R | mock, template or physical, matches selected path | P | V |
| `meta.origin` | string | R | synthetic for all mock data, unresolved for template, verified for physical | P | V |
| `meta.elevator` | string | R | Exact ID of one logical car distinct from both virtual cars | P | G |
| `meta.calibration` | string | R | synthetic, unverified or validated against evidence for this revision | P | S |
| `meta.evidenceRef` | string | C | Physical only, private approval record reference matching this profile | P | V |
| `meta.capabilities` | strings | R | Unique minimum set shown in template plus enabled options, checked against reported support | P | H |

### geometry

| Field | Type | Use | Purpose, units and validation | Consumer | Recheck |
|---|---|---|---|---|---|
| `geometry.origin` | string | R | Fixed calibrated position reference shared by distance and limits | C | G |
| `geometry.positive` | string | R | up or down in datum coordinates, agrees with calibrated travel | C | G |
| `geometry.floors` | objects | R | One record per building floor, exact logical set, count derived from length | P | G |
| `geometry.floors[].id` | integer | R | Unique EX3 floor label in increasing logical order | P | G |
| `geometry.floors[].mm` | number | R | Floor center in mm, strictly monotone per positive direction | C | G |
| `geometry.start` | integer | R | Served initial floor matching EX3 and confirmed at rest before readiness | P | G |
| `geometry.minMm` | number | R | Low coordinate bound in mm below all arrival zones | C | G |
| `geometry.maxMm` | number | R | High coordinate bound in mm above all zones with protected stopping clearance | C | G |
| `geometry.toleranceMm` | number | R | Positive arrival radius in mm, disjoint zones, within T1 | C | G |

### drive

| Field | Type | Use | Purpose, units and validation | Consumer | Recheck |
|---|---|---|---|---|---|
| `drive.adapter` | string | R | Supported drive adapter compatible with bindings and mechanism | C | H |
| `drive.motorProfile` | string | R | Reference to motor characteristics and verified operating envelope | C | H |
| `drive.driverProfile` | string | R | Driver and supply compatibility record for motor and protection | C | H |
| `drive.mechanism` | string | R | Lifting profile compatible with geometry and independent holding | C | H |
| `drive.upSign` | integer | R | Either 1 or -1, observed upward command polarity checked against geometry | C | H |
| `drive.speedMmS` | number | R | Positive upper travel speed in mm/s within drive and stopping envelope | C | H |
| `drive.accelMmS2` | number | R | Positive acceleration bound in mm/s² consistent with drive and geometry | C | H |
| `drive.encoder` | string | O | If present require encoder capability and direction cross-check | C | S |
| `drive.countsPerMm` | number | C | Positive counts/mm required only with encoder, deviation subject to T1 | C | S |

### sensors

| Field | Type | Use | Purpose, units and validation | Consumer | Recheck |
|---|---|---|---|---|---|
| `sensors.distance` | string | R | Distance adapter covering envelope and datum | C | S |
| `sensors.distanceCalibration` | string | R | Revision-bound raw to signed mm transform and valid range | C | S |
| `sensors.weight` | string | R | Weight adapter covering approved load range | C | S |
| `sensors.weightCalibration` | string | R | Revision-bound tare, raw to g transform and valid range | C | S |
| `sensors.kgPerG` | number | R | Positive logical kg per calibrated model g under OD5 | P | S |
| `sensors.door` | string | R | Required state sensor with unknown and disagreement handling | C | S |
| `sensors.doorMode` | string | R | manual or actuated, both require independent state observation | C | H |
| `sensors.actuator` | string | C | Required only for actuated mode with actuation capability | C | H |
| `sensors.upper` | string | R | Independent upper end input consistent with coordinate direction | C | H |
| `sensors.lower` | string | R | Distinct lower end input consistent with coordinate direction | C | H |
| `sensors.maxAgeMs` | number | R | Positive common ceiling in ms for required samples, stricter individual limits prevail under T4 | C | S |

### safety

| Field | Type | Use | Purpose, units and validation | Consumer | Recheck |
|---|---|---|---|---|---|
| `safety.inhibits` | strings | R | Unique mandatory reasons shown in template, never switches to disable interlocks | C | H |
| `safety.maxLoadG` | number | R | Positive model g upper bound including uncertainty under T3, reject unsafe load | C | H |
| `safety.stopMs` | number | R | Positive maximum fault to rest ms under T2 | C | H |
| `safety.stopMm` | number | R | Positive maximum stopping displacement mm within clearance under T2 | C | H |
| `safety.holdG` | number | R | Qualified holding load g at least maxLoadG under T8 | C | H |
| `safety.driftMm` | number | R | Nonnegative maximum holding drift mm compatible with T1 and T8 | C | H |
| `safety.holdMs` | number | R | Positive qualification interval ms under T8, never permission to release | C | H |
| `safety.emergency` | string | R | Supervised emergency stop provision with independent verification | C | H |
| `safety.retention` | string | R | Independent mechanical retention provision verified without drive power | C | H |
| `safety.isolation` | string | R | Controlled drive isolation provision compatible with retention | C | H |

### execution

| Field | Type | Use | Purpose, units and validation | Consumer | Recheck |
|---|---|---|---|---|---|
| `execution.protocol` | string | R | Proposed execution revision supported at both ends, independent of EX3 v1 | P | N |
| `execution.endpoint` | string | R | Approved local endpoint alias independent of dispatch, no credentials | P | N |
| `execution.correlation` | string | R | Require session and operation matching with plan revision and sequence | P | N |
| `execution.telemetryMs` | number | R | Positive nominal sample publication interval ms within freshness budget | C | N |
| `execution.ackMs` | number | R | Positive command response deadline ms within operation validity | P | N |
| `execution.linkMs` | number | R | Positive local loss detection limit ms greater than publication interval under T4 | C | N |
| `execution.deployment` | string | R | mock, shared-controller, separate-controller or pc-dispatch with OD10 approval | P | N |
| `execution.bindings` | string | R | Reference to compatible adapter bindings and controller resources, no private provisioning | C | N |

### Lifecycle and logical compatibility

The mock fixture uses a synthetic manual door script, identity conversion from mock distance in mm relative to its datum, and mock weight in g after tare. Scripted raw values outside the declared envelope, invalid samples and over-limit loads exercise rejection. No real ratings follow from these numbers. For a second synthetic layout, replace the floor list with logical labels −1, 0 and 1 at 0, 130 and 260 mm respectively, retain start label 0, revise the matching building and served floors and recheck initial position, zones and travel margins. A different mock drive uses a new adapter and matching motor, driver, mechanism and binding references under a new revision. Neither example selects real components.

1. **Admit by purpose.** The physical template is non-operational and always denied activation. Mock requires mock mode, entirely synthetic provenance and adapters, deterministic scripts and no real bindings. Physical requires a separately approved physical revision with verified provenance, validated calibration and independently checked evidence. Reject renamed examples, synthetic bindings, unresolved fields, mismatched modes and missing capabilities. A file or flag alone can never grant motion authority.
2. **Validate compatibility.** Require exact supported profile and execution versions, immutable matching content and revision on both sides, valid cross-field relationships, referenced dependencies and tested capabilities. Reject conflicting reuse of a revision. No automatic migration or silent fallback. A new version needs reviewed migration, compatibility fixtures and fresh approval.
3. **Match the [logical building](../include/smartelevator/domain.hpp).** Require exactly one matching miniature-car ID, identical building floor set and count, and reachable mapped positions for every served floor. Unserved building floors remain in the position map but cannot become service targets. Validate the initial served floor by current position and hold evidence. Require direction-consistent limits, independent clearance under worst stopping displacement and drift, disjoint acceptance zones and no false arrivals between floors. Activation requires safe current observations and explicit authorization after qualification.
4. **Translate conservatively.** Keep configured max persons, max kg, passenger weight and logical reservations. Compare calibrated net grams times kgPerG against logical occupancy and capacity using approved uncertainty rules. Verify the allowed logical load range fits the qualified physical load envelope before admission. During operation an unknown or unsafe physical load inhibits motion even if logical space remains. Escalate disagreement. Never manufacture an empty or full reading to influence dispatch.
5. **Keep estimates separate.** Validate EX3 nominal speed and acceleration in floors per second and floors per second squared, door opening and closing seconds and service assumptions against the selected operating profile. Uniform spacing permits checking linear rates divided by pitch. Irregular spacing, nonrepresentable kinematics, direction ambiguity, variable manual door delays or incompatible scaling may defeat a single nominal model. Block activation pending an approved defensible mapping. Never tune scoring or substitute a timer for evidence.
6. **Replace only between runs.** End work, inhibit, confirm stopped and independently secured, isolate as required and obtain authorization. Preserve the previous revision and run evidence. Invalidate affected approvals, repeat dictionary checks, recalibrate, synchronize a new revision and start a fresh session only after acceptance. Reject live edits. Failure leaves motion inhibited. Reverting also requires revalidation.

## Execution operations

These are semantic obligations, independent of encoding and language. PC means the serialized coordinator, X the PC execution boundary and LC the local controller. Each operation keeps its input identity, outcome, origin, occurrence and observation times. Failures carry a reason and affected work. Replays follow the correlation rules below. Receiving a message, accepting responsibility and proving a result are three distinct events.

| Operation and authority | Preconditions and inputs | Observable outcome and evidence | Failure and replay |
|---|---|---|---|
| PC opens X and LC session | Inhibited start, selected mode, fresh run and controller incarnation | Readiness report with capabilities, clock status and inhibition | Unavailable or unexpected peer blocks readiness. Repeat query has no motion effect. |
| PC and LC check profile | Supported versions, profile identity, revision, content comparison and qualification | Matching readiness evidence on both ends plus current valid initial observations | Reject mismatch and conflicting revision. Exact recheck is read-only. |
| PC requests allocation via [endpoint](../include/smartelevator/allocation_endpoint.hpp) | Ready allocator, complete fresh fleet and due attempt | Record one validated response against attempt | Retain known choice on later failure. Preserve inherited replay and no fallback. |
| PC invokes scheduler and X accepts work | Fixed assignment, prior revision, ordered visit pair | Scheduler appends once. X retains accepted PC plan and operation references. | Reject stale base or conflicting duplicate. Preserve assignment on failure. |
| X authorizes LC travel | Current head visit, target, current permission and safe fresh interlocks | LC accepts or vetoes. Require motion evidence and later confirmed stop. | Reject wrong target, expiry or duplicate action. Never restart by retry. |
| LC or X requests stop and hold | Current motion or inhibition demand, reason and target if applicable | Independent rest and holding evidence with sensed location | Escalate missing proof. Repeated stops maintain inhibition. Local emergency action never waits for X. |
| X requests LC door service | Current visit, secured rest at floor, requested opening or closure | Observe actual door state. Manual mode waits for external action. | Unconfirmed closure inhibits travel. Duplicate requests cannot cycle doors. |
| LC and supervisor evidence reaches X | Open at correct stop, active opaque service token and direction of transfer | PC matches boarding or exit to exactly one pending operation and retains supporting observations | Reject ambiguous, stale or reused token. Missing proof leaves service pending. |
| Adapters report to LC, LC to X | Samples with origin, acquisition clock, units and health | Record raw evidence, validity and derived state separately | Unavailable or inconsistent required data inhibits. Repeats never extend freshness. |
| LC or X reports fault to PC | Local detection or independent PC timeout | Latch locally where applicable and journal reason, affected operation, last known facts and gaps | Escalate lost reporting as a link fault. Repeated reports cannot clear a latch. |
| X requests LC cancellation | Current operation or run and interruption reason | Inhibit, seek verified rest and retention, record unfinished obligations | Unknown stop status stays unknown. Duplicate cancellation never resumes work. |
| Supervisor authorizes recovery via PC and LC | Restored safeguards, evidence reconciliation, fresh identity and authorization | Report inhibited readiness with prior fault history retained | Reject old grants and unresolved state. Separate fresh motion authorization required. |
| PC closes X and LC | Close admission, reconcile pending work, secure load | Record final inhibition, isolation as required and session end | If unconfirmed flag unsafe uncertainty. Repeated shutdown cannot energize. |
| PC applies accepted facts | Validated ordered event, unique operation and service phase | [Journal then registry](../include/smartelevator/evidence.hpp), follow-up, evaluation through cutoff | Stop on sequence or accounting error. No second credit on replay. |
| PC publishes GUI and diagnostics | Owned bounded snapshot, origin and freshness | Separate commanded, observed, confirmed, unknown and fault views with timestamps | Supersede display frames only. Keep faults visible and preserve evidence independently. |

PC plan acceptance fixes executable order. A later append does not invalidate a currently authorized head visit. Keep its originating revision bound until closure, check continuity across intervening append-only revisions and reject any conflicting replacement. Send only the current authorized work to LC. Its veto cannot choose another car or visit.

## Device capabilities

Both adapter sets distinguish absence (no reading), invalidity (failed checks), staleness (age or clock bound lost) and a fault (required confidence or protection lost). Preserve the last good sample's original time for diagnostics only. Absent optional capabilities are explicitly disabled. Once relied upon, their loss cannot silently downgrade protection.

| Capability and request | Raw input or feedback | Validated observation and derived fact | Missing, invalid, stale or conflicting |
|---|---|---|---|
| Drive direction, motion or halt | Adapter feedback and travel samples | Check direction and consistency. Derive observed travel or rest from independent position evidence. | Inhibit on missing required feedback or implausible travel. Command state proves neither motion nor hold. |
| Distance sample | Reading, range and device status | Calibrate to datum, check age and continuity. Derive position, zone and confirmed arrival only with validated rest. | No arrival, inhibit on loss of required position. |
| Weight sample | Raw load and tare status | Validate range and calibration, derive net g and independently check load safety | Unknown or unsafe inhibits. Never infer identity. |
| Door sense | Contact or position readings | Validate consistency and opening extent. Derive closed, sufficient opening or unconfirmed. | Treat as unconfirmed and block departure or stop. |
| Optional door actuation | Requested change and actuator feedback | Cross-check separate door evidence before advancing service | Fault on mismatch or missing required proof. No timed success. |
| Optional encoder | Counts, direction and age | Compare displacement to distance under T1 | Inhibit on required feedback loss or disagreement. |
| Both limits | Upper and lower indications | Check independently against position. Derive end restriction. | Inhibit on ambiguity or lost protection. No arrival inferred. |
| Emergency and protection status | Stop, isolation and restraint indications where observable | Check independent evidence and latch intervention. Require qualified mechanical retention. | Unknown protection prevents activation or continued motion. No software-only guarantee. |

Changing a motor or lifting mechanism can require new drive control, envelope analysis and retention review. Changing a sensor requires a compatible adapter and renewed calibration. Changing doors requires a new service workflow and interlock checks. Moving controllers reopens timing, resource isolation and link-loss testing. Recheck all affected profile groups and [replacement impacts](HYBRID_HLD.md#capability-and-change-impact).

## Separate execution communication

[Framing](../src/transport/frame.cpp) bounds length-prefixed UTF-8 payloads. [TCP](../src/transport/tcp.cpp) uses absolute wait deadlines. The [allocation session](../src/transport/session.cpp) enforces version, sequence and reply correlation. The [remote worker](../src/pc_adapters/remote_allocation.cpp) publishes sampled completions. The [board host](../esp32/main/communication_host.cpp) connects to the PC. These are useful patterns. The existing closed allocation exchange cannot carry asynchronous control facts.

Propose a distinct execution session and independently serviced channel, with a separate TCP connection on an approved local interface as the first network candidate. Reuse bounded framing and cancellation techniques only after checking suitability. Keep loopback default and require explicit approved private binding for LAN. Reject wildcard and public listeners. Keep mock traffic deterministic in process. A shared radio can still stall both paths. Compare isolated traffic paths or separate controllers if head-of-line blocking, CPU contention or fault coupling exceeds T4, T5 or T7. Never wait for network service in the local safety loop. Placement, authentication, peer authorization, sockets, encoding and budgets need review before physical use. Session IDs alone provide no authentication.

### Proposed execution vocabulary

Use execution protocol revision, run and session identity, controller boot identity, car ID, profile revision, origin and per-sender sequence on each exchange as applicable. Bind commands and related reports to immutable operation ID, authorized plan revision, visit, phase and expiry where applicable. Correlate replies to the originating sequence. Include acquisition time and clock domain for observations, validity and reason, units, and source-local order. The receiving side records its own monotonic receipt time. Preserve source and receiver records separately. Never transmit the cohort, future calls, private trip links or unnecessary destinations to LC. Use opaque operation tokens. Even on shared hardware, keep the allocator's inputs isolated.

| Category | Direction and semantic payload | Effect |
|---|---|---|
| Readiness and capabilities | LC to X, boot context, supported profiles, health and inhibition | Candidate only |
| Profile agreement | Both ways, version, identity, revision, content match and validation outcome | Gate work on agreement |
| Operation authorization | X to LC, scoped current action, permitted target and validity | Subject to fresh local checks |
| Acknowledgment | LC to X, received, accepted or rejected with reason | No service credit |
| Telemetry | LC to X, sampled measurements and validity | Freshness and projection checks |
| Arrival | LC to X, measured position, target, rest and holding evidence | Match current stop |
| Door observation | LC to X, sensed state and effective opening | May complete destination evidence |
| Passenger evidence | LC or supervised input to X, action token and supporting facts | PC alone matches original passenger |
| Operation completion | LC to X, correlated result and supporting observation references | Advance once only after required evidence |
| Fault | Either direction, cause, scope, time and known protection state | Contain immediately without waiting for receipt |
| Link health | Both ways, current session and progress evidence | Detect loss independently. No renewal of expired sensor data. |
| Recovery | Authorized PC to LC and readiness reply, reconciled context | Restore inhibited readiness only |

### Reliability and admission

- **Identity and replay.** Keep bounded command outcomes and accepted service keys per session. Same operation and identical content returns known status without actuation. Reject changed content under a reused key. Exact duplicate confirmations have no additional effect. An unknown old key is never treated as fresh. Before history exhaustion refuse new work and preserve outstanding records. Never wrap IDs.
- **Ordering.** Check sender sequence, causal phase, expiry, source and plan lineage. Reject stale messages, contradictory evidence and unexpected future phases. On gaps quarantine affected work pending reconciliation or fail explicitly. Log late evidence without changing earlier decisions. Do not postpone local protection for sequence repair.
- **Lost acknowledgment.** Execution may already have happened. Mark outcome uncertain, query status under the original identity where supported, never issue a replacement motion blindly. Absent proof inhibits dependent work. Missing telemetry expires independently of acknowledgments and heartbeats.
- **Restart or mismatch.** Invalidate old authority on either restart, disconnect or profile disagreement. Re-establish fresh session, boot context, verified position, load, plan and authorization. Preserve PC history. No automatic replay or allocator reconnection. If reconciliation is impossible end the run explicitly.
- **Backpressure.** Bound frame size, processing per interval, queues, outstanding work, evidence retention and operation history before admission. Reserve fault capacity and independent local detection. Shed redundant display updates only. Reject excess work explicitly before acceptance. If required facts cannot be retained, inhibit, surface the gap and withhold unsupported results. Keep inherited [remote limits](REMOTE_EXECUTION.md) separate.

## Time, release and accounting

**OD7 and OD8 proposal.** Keep [standalone timing](REMOTE_EXECUTION.md#measured-virtual-time-convention) intact. For hybrid execution use PC monotonic elapsed time at live pace. After setup record logical anchor L and PC reading M. A later active reading R maps to L + (R − M) in seconds. SimulationEngine advances virtual service to coordinator-selected boundaries without skipping due facts. Do not advance through an unresolved earlier published event. Sample each input queue with a consistent publication watermark. GUI callback time has no authority.

- Map source acquisition to the PC timeline using a qualified clock relationship with offset, drift, boot identity and uncertainty bounds. Preserve mapped occurrence and PC observation time separately. A fact is knowable only when validated and published. Never infer one-way latency from RTT. Exclude setup. Do not count communication intervals twice.
- At a shared **knowledge boundary**, prioritize safety inhibition, drain due virtual facts in engine order including zero-time effects, then validated controller facts in causal sequence, then canonical originals by time and ID, eligible retries, received allocation response, plan acceptance and fresh post-plan capture. Repeat causal work before advancing. This proposed cross-source convention applies only to hybrid runs. If clock uncertainty could reverse a safety or service dependency, block affected progress for review. Never sort an observed response ahead of its prerequisites.
- Use current validated floor projection consistent with the simulator's last passed logical floor in the direction of motion, independently of service arrival. Preserve outstanding queue order and repeated floors, logical occupancy and mapped load. Reject ambiguous projections. Full config with exact seed precedes requests. Require initial readiness and fresh complete remote observations before requests and after plan acceptance. One remote attempt in flight. Continue due work during waits. No seed prediction, fabricated sample time or future disclosure.
- Accept delayed evidence only if still valid, causally consistent and uniquely matched. A cutoff requires both occurrence and observation by that cutoff. A late report cannot alter a prior snapshot or decision. If approved alignment proves an earlier occurrence, retain it for subsequent evaluation with its actual observation time. Withhold disputed results. An alternative bounded reorder window trades responsiveness for ordering confidence. Compare delay distributions, worst skew and decision divergence before selection. Receipt-only scoring would bias physical trips and needs explicit objective review.
- Pause only at an agreed quiescent barrier, with work reconciled, physical hold confirmed and no pending transition that would be hidden by freezing time. Otherwise defer or refuse pause. Continue live monitoring, link maintenance and safety clocks. Revalidate on resume and establish fresh anchors at the frozen logical instant. Faults during pause remain visible. Reject regressing clocks, excessive drift or lost anchors. A reboot invalidates the old mapping. Never bridge a missing interval silently.
- Mock replay fixes profile, scenario, seed, sensor scripts, receipt schedule, clock offsets and tie order. Compare ordered evidence including failures. The same input prefix and observations must yield the same choices regardless of unreleased rows.

### Passenger and door evidence

| Candidate | What it can support | Limit or decision |
|---|---|---|
| Supervised confirmation | Explicit transfer tied to one active token, direction and visit | OD6 must define representation, authorization and ambiguity handling |
| Calibrated mass | Plausibility of entry, exit and remaining load | Equal masses or simultaneous changes cannot identify individuals |
| Physical door sensing | Sufficient opening or safe closure at a known stop | Cannot prove transfer |
| Combined evidence | Propose matching supervised token, validated stop, open door and compatible load change | Review tolerances, overlaps and missing evidence before adoption |

Manual operation waits for observed opening and closure. Actuation may request them but requires the same sensing. Synthetic door evidence is valid only in mock mode. Treating a simulated door as physical proof conflicts with FR-15, FR-25 and SAF-01 and would require an owner-approved SRS change. OD4 and OD6 remain open.

For pickup require the waiting attempt at its assigned source, confirmed stop and opening, then supported boarding. Preserve applicable reservation and boarding phases. A **confirmed full-car pickup failure** triggers the inherited fresh retry ID and qualifying capacity-progress rules, keeping the original passenger and call. Sensor uncertainty or a safety veto alone cannot establish a full pickup failure. Each accepted allocation remains final for that attempt.

For a boarded passenger distinguish arrival from the first confirmed instant that destination presence and sufficient opening coexist. Count that instant once. Confirm exit separately before releasing capacity. Close the door before further travel. Sequence accepted events once across executors, journal before registry update and evaluate the fixed original cohort after all releases. Sum each original call-to-destination interval once. Preserve partial evidence, withhold full scores for unfinished originals or broken evidence and retain stricter completed-run export and remote closure gates.

## Fault containment and deliberate recovery

Apply [SRS safety obligations](SRS.md#supervised-miniature-model-safety) before departure and continuously during motion. On unsafe conditions LC inhibits starting or initiates the approved controlled stopping response, requires continued holding, latches the fault and reports when possible. Record time, origin, reason, car, operation when known, uncertainty and independent stop evidence. Stop performance and retention remain unverified until T2 and T8 checks. Detailed transitions belong to Task 5.

| Trigger | Required containment and evidence |
|---|---|
| Open or uncertain door | Permit expected open-door service only at a secured stop. Require sensed closure before departure. |
| Position absent, stale, implausible or conflicting | Inhibit and withhold arrival. Require reacquired valid position and independent plausibility checks. |
| Unsafe or unknown load | Inhibit and retain logical obligations. Verify load and mapping before clearance. |
| Travel limit or sensor disagreement | Prevent travel beyond either limit. Latch unexpected activation or contradiction. Recheck envelope independently. |
| Critical link loss | LC detects expiry independently and stops and holds without PC instruction. PC flags pending work and cannot infer holding. |
| Emergency stop or reset | Supervisor intervention takes precedence. Start inhibited after reset. Old authorizations are invalid. |
| Drive or power loss | Independent mechanical restraint must protect the suspended load even if software cannot run. Require controlled isolation, inspection and independent proof of retention before restoration. |

No powered lifting before the separate mechanical protection gate. Motor de-energization alone cannot establish retention. After a fault require restored safe conditions, explicit supervisor authorization, matched profile and session, reconciled pending work and current observations. Clearing a latch only permits a new readiness check. Restored power, connectivity, emergency release or a GUI command alone never permits movement.

### OD9 alternatives awaiting owner approval

| PC policy | Benefit | Risk and prerequisite |
|---|---|---|
| A. Suspend new dispatch and preserve assignments at a coordinated barrier | Limits new obligations during a transient fault | Cannot freeze moving machinery or hide elapsed time. Needs a defensible quiescent boundary and recovery clock. |
| B. Suspend dispatch and drain unaffected virtual work | Preserves demonstrable independent progress | Requires coherent clocks, retained due calls, capacity bookkeeping and evidence across the gap. Scores may be incomplete. |
| C. Terminate explicitly with unfinished work | Avoids speculative recovery and unsupported service claims | Ends the demonstration even on recoverable interruption. Preserve all decisions, pending work and incomplete outcomes. |

**Provisional recommendation only.** Immediately withhold new dispatch on a critical fault and prefer C for the first integration if continued coherence cannot be proven. Evaluate A for recoverable cases once pause and recovery tests pass. Defer B until independent progress is demonstrably consistent. Continue receiving safety evidence even after scoring stops. Keep the distinction between an observed pending response and an applied assignment. No option may drop the physical car from a batch, fake its load, alter eligibility, silently reassign or simulate physical completion. The PC policy never governs local emergency action.

## Planned contract walkthroughs

These are future tests. Every case records revisions, origin, ordered commands and observations, validity, both clocks, accepted and rejected evidence and the final disposition. Retain private records locally and redact identifying details.

| Case | Stimulus and interaction | Expected result and evidence | SRS references |
|---|---|---|---|
| 1. Readiness | PC validates geometry and capabilities, matches profile with inhibited LC, checks live start and synchronizes allocator | Capture both readiness results and complete initial batch before first release. No startup motion. | FR-01, FR-02, FR-12, SAF-07 |
| 2. Mock journey | Release call, allocate mock car, append visits, authorize pickup, confirm boarding and closure, travel to destination, open, exit and close | Labeled history shows one completion at opening, occupancy until exit and no fabricated evidence. Repeat with delayed exit. | FR-03, FR-07, FR-08, FR-09, FR-16, FR-23 |
| 3. Overlap | Release tied originals, start virtual and controller visits, interleave receipts and inject a confirmed full pickup | Merge without lookahead. Trace retry to original, compare clocks and repeat script. Later require model service by all three cars without overrides. | FR-02, FR-04, FR-05, FR-06, FR-19, FR-24, NFR-02 |
| 4. Duplicate command | Lose acknowledgment, query status and repeat identical operation, then change target under same key | One motion at most. Status replay and conflict recorded independently. | FR-03, FR-20, SAF-07 |
| 5. Bad confirmation | Replay opening, send stale exit and reorder service phases | No duplicate score or premature capacity release. Log reasons and evidence gaps. | FR-08, FR-09, FR-20, NFR-07 |
| 6. Missing position | Suppress required samples while moving despite healthy heartbeat | Observe inhibition, independently check stop and hold and absence of arrival credit. | FR-12, FR-13, SAF-02 |
| 7. Link loss | Interrupt control during travel with work outstanding | Independent stop evidence, visible gap, preserved assignment, no fallback, unsupported export rejected. Compare OD9 alternatives. | FR-10, FR-22, SAF-05 |
| 8. Restart | Reboot controller, resend old work, restore link, attempt GUI resume then deliberately recover | Prove zero spontaneous movement, fresh anchors and reconciliation before new authority or explicit termination. | SAF-07, SAF-08, FR-20 |
| 9. Rejected activation | Try template, mislabeled synthetic data, bad geometry, absent safeguards and mismatched revision separately | Each fails closed with a specific reason before motion. Capture rejected capability checks. | NFR-08, SAF-07, SAF-09 |
| 10. Replacement | Reject live edit, end run, secure and isolate, revise profile and test alternate floor map | Record invalidated calibration, matched revisions, fresh authorization and correct mapping without allocator edits. | NFR-03, NFR-08, FR-11, SAF-11 |

### Verification index

The [approved traceability matrix](HYBRID_HLD.md#requirements-traceability) and [SRS](SRS.md) retain the individual acceptance environments and milestones. The following index adds planned interface probes. A mock pass cannot close a physical requirement.

| Scenario | Requirements | Planned probe |
|---|---|---|
| V01 | FR-01, NFR-01, NFR-03, NFR-09 | Compare both policies, contracts, standalone modes and network admission. |
| V02 | FR-02, FR-05 | Vary future rows and independently sum observed original completions. |
| V03 | FR-07, FR-08, FR-16, FR-23 | Withhold boarding evidence, separate opening and exit, then verify closure. |
| V04 | FR-03, FR-04, FR-19, FR-24, NFR-02, NFR-05 | Replay overlap, retry and GUI response under controlled delivery. |
| V05 | FR-11, FR-13 | Measure bidirectional travel and holding at approved loads. |
| V06 | FR-14, SAF-04 | Check mass mapping, unknown load and overload inhibition. |
| V07 | FR-15, SAF-01 | Disconnect door sensing and attempt departure. |
| V08 | SAF-02 | Expire position despite traffic. |
| V09 | FR-18, SAF-03 | Trigger both ends separately and check independent displacement. |
| V10 | FR-22, NFR-04, SAF-05 | Exhaust queues and break the link under load. |
| V11 | FR-10, FR-20, NFR-07, SAF-06, SAF-07 | Inject duplicates, sensor conflicts, missing facts and expired work. |
| V12 | SAF-08 | Attempt unauthorized recovery then deliberate requalification. |
| V13 | FR-12, FR-17, NFR-08 | Change layouts and exercise distance and conditional encoder agreement. |
| V14 | NFR-06, NFR-10 | Stress combined deployment and review redacted release inventory. |
| V15 | FR-06, FR-09, FR-21, FR-25 | Reconcile three-car service, physical facts and visible timing. |
| V16 | SAF-09, SAF-10, SAF-11 | Check independent retention, emergency intervention and isolation on protected fixtures. |

All [ten decisions](SRS.md#open-decisions) remain open. OD1 layout, OD2 drive, OD3 protection, OD4 doors, OD5 scaling, OD6 transfer evidence, OD7 time, OD8 validity, OD9 fault policy and OD10 deployment require owner review. The [eight measurement groups](SRS.md#measurement-register) remain TBD for physical use. T1 position, T2 stopping, T3 load, T4 freshness and delay, T5 control jitter, T6 display timing, T7 resource budgets and T8 holding all require their specified evidence. No mock number establishes a physical limit.

Static review covered both JSON examples, 56 field paths, 46 requirements across 16 SRS scenarios and ten interface walkthroughs. Task 2 regression evidence covers inherited host software only (25/25 headless and 28/28 Qt, including the headless entries). Specification checks cannot establish runtime validation, combined ESP32-S3 feasibility, physical service or safety.
