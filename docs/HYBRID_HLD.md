# Flexible hybrid elevator architecture

**Task 3 · Approved and complete as a flexible architectural foundation.** Task 4 awaits explicit owner authorization. The [SRS](SRS.md) governs acceptance. This design extends the [project scope](PROJECT_SCOPE.md) while preserving the [EX3 HLD](HLD.md), [LLD](LLD.md) and Architecture A. Only standalone operation exists today. Hybrid execution, including mock operation, remains unimplemented. Approval leaves the mechanical design, hardware, configuration schema, deployment, timing, passenger confirmation, door implementation and fault policy open. No model has been built. The diagrams describe responsibilities and interactions, with no commitment to classes, packets, timings or board layout.

**Diagram verification.** Structural checks covered the two component diagrams and six sequences. No local Mermaid renderer was available for visual verification.

## Operating modes and dependencies

| Mode | Execution | Entry conditions and evidence |
|---|---|---|
| Standalone EX3 | All cars in SimulationEngine. Local ETD, nearest-source, comparison and remote ETD via loopback or ESP32 LAN. | Existing inputs and dependencies only. A physical dispatcher still yields simulated service. Preserve generation, import, playback, diagnostics and restricted export. |
| Hybrid Mock | Two simulated cars and one controller using deterministic mock devices. | Valid synthetic profile, scripted observations, faults and repeatable clock. Label mock evidence throughout. |
| Hybrid Physical | Two simulated cars and one supervised miniature car. | Approved calibrated profile, verified capabilities, safeguards, deployment and live observations. No substitution of simulated readings. |

Choose a mode before a run. Never switch execution sources on failure. Each hybrid run uses one dispatcher for the entire fleet. The PC routes the selected car's work by identity. Hardware libraries stay outside the allocator and standalone path.

### Fleet components

```mermaid
flowchart TB
    Input[Generated or imported scenario] -->|Due attempts only| Run[PC RunSession with proposed hybrid coordination]
    Input -->|Private original cohort| Ledger[PC journal, registry and evaluator]
    Run -->|Logical config, fleet observations and released request| Endp[AllocationEndpoint]
    Endp <--> Core[Existing AllocationEngine]
    Endp -->|One car choice| Run
    Run -->|Fixed assignment and current plan| Sch[PC ServiceScheduler]
    Sch -->|Ordered work| Run
    Run -->|Virtual plan| Sim[SimulationEngine for two virtual cars]
    Sim -->|Simulated facts and state| Run
    Run -->|Authorized physical work| Exec[Proposed physical execution boundary]
    Exec -->|Validated observations and faults| Run
    Profile[Proposed profile validation] --> Exec
    Profile -->|Compatibility gate| Run
    Run -->|Ordered evidence| Ledger
    Ledger -->|Trip status and retry eligibility evidence| Run
    Run -->|Bounded snapshots| UI[GUI and diagnostics]
    Ledger -->|Evaluation and export eligibility| Results[PC results]
```

### Physical execution components

```mermaid
flowchart LR
    PC[PC execution boundary] -->|Authorized operation| Control[Local motion and safety controller]
    Control -->|Observations and confirmations| PC
    Control -->|Permitted actions| Ports[Device capabilities]
    Ports -->|Readings and validity| Control
    Ports <--> Mock[Mock adapters in mock mode]
    Ports <--> Real[Real adapters in physical mode]
    Real <--> Model[Mechanism and sensors]
    Protect[Independent retention and isolation] --> Model
    Stop[Supervisor emergency stop] --> Control
    Stop --> Protect
```

Only one adapter set serves a run. The protection arrows express required safety functions. Their mechanical and electrical realization remains open. The PC never drives a motor directly.

### Reuse and integration work

| Boundary | Current evidence | Proposed change surface |
|---|---|---|
| Dispatch, reuse unchanged | [AllocationEngine](../include/smartelevator/allocation_engine.hpp) and [AllocationEndpoint](../include/smartelevator/allocation_endpoint.hpp) select a car locally or through [remote ETD](REMOTE_EXECUTION.md). | Preserve both algorithms, scoring, prediction queues, capacity, eligibility, tie-breaking, admission, replay and [transport](TRANSPORT_PROTOCOL.md). No safety input fields or motion instructions on this interface. |
| Release and coordination, integrate | [RunSession](../src/pc_simulation/run_coordinator.cpp) owns one simulator and currently queries it for every plan, state, capacity epoch, display and final observation. | Compose a hybrid path at those call sites. Route by car, merge due evidence and maintain one run timeline. Keep ScenarioSource and the private original cohort. |
| Scheduling and execution, reuse with routing | [ServiceScheduler and SimulationEngine](../include/smartelevator/simulation_engine.hpp) append pickup and destination work and execute accepted plans in simulation. | Reuse append semantics. Keep simulation work confined to virtual IDs. A PC physical plan holder retains revisions and outstanding visits. A controller can veto motion but cannot reorder work. Never advance a simulated twin for service credit. |
| Accounting, preserve semantics | [EventJournal, TripRegistry and Evaluator](../include/smartelevator/evidence.hpp) consume ordered [internal facts](../include/smartelevator/simulation_values.hpp). | Integrate validated facts from both origins. Retain raw provenance and rejected evidence separately from accepted service. No duplicate registry or second scoring function. |
| Physical execution, new | EX3 has no miniature-car execution path. | PC boundary correlates authorized work with feedback. Local controller owns motion and interlocks. Adapters acquire signals and perform permitted actions. Profile validation gates activation. |
| Presentation, integrate | [GUI snapshots](../include/smartelevator/gui_snapshot.hpp) expose simulator state. | Extend snapshot composition for origin, requested action, actual state, uncertainty, last confirmation, faults and pending work. Preserve allocation traces separately. Keep control independent of rendering and bound display traffic without losing fault evidence. |

### Information and evidence flow

1. Validate the fleet and source before release. Deliver full EX3 configuration including seed before requests. Hide future rows, generator internals, latent draws, original trip links and evaluation data. Preserve canonical time then ID order for originals. Never reconstruct future demand from the seed.
2. For [ElevatorState](../include/smartelevator/allocation_values.hpp), merge virtual observations with validated physical reports and PC outstanding visits in order, including duplicate floors. Preserve existing logical floor reporting semantics during travel. Passing a floor does not establish a service stop. Require a defensible mapping of measured movement between floors before presenting a snapshot. Never refresh stale values by changing their timestamp.
3. Retain existing local behavior and remote readiness, full initial observations, fresh pre-request and post-acceptance batches and one outstanding remote exchange. A physical snapshot after plan acceptance must reflect the accepted queue and valid observations. If a coherent batch cannot be formed, block dispatch and surface the failure. Preserve loopback by default and explicit authorized private binding only.
4. Record a valid choice once per attempt. Route the appended plan to its executor. Distinguish plan acceptance, command receipt and confirmed execution. Retain the choice on any subsequent failure. A confirmed full pickup failure alone activates the inherited retry path with a fresh attempt ID, the same original clock and qualifying capacity progress. Missing confirmation never creates a retry.
5. Validate run, source, car, operation, order, freshness and plausibility before service credit. Keep acquisition, receipt, mapped occurrence and rejection reason distinguishable. Sequence accepted facts once across both sources for the journal's increasing physical IDs and ordered observation times. Record first, apply to the registry, then schedule follow-up. On evidence loss or inconsistent application stop progression and flag incomplete evidence.
6. Evaluate once per original using destination-open time minus original call time, continuing after final release. Respect observation cutoffs. Withhold full scores for incomplete cohorts or broken evidence. Preserve [restricted export](OUTPUT_CSV.md) and C-02/C-03. Failed pickups, unsupported stops and unfinished runs cannot gain success rows. No external format changes.

## Replaceable physical profile

`config/physical_elevator.json` is a tentative location only. M4 owns representation, version compatibility and communication details. No parser, schema or operational file is supplied. The existing SimulationConfig remains independent.

| Conceptual group | Validation and consumer |
|---|---|
| Version, profile identity and provenance | Check supported revision, mode, compatible controller and adapters, calibration scope, authorization and matching PC/controller profile before activation. |
| Fleet and geometry | Bind one distinct car ID to a one-to-one map of logical floors and ordered physical positions. Check count, direction, units, non-overlapping arrival zones, reachable service floors, initial state, travel envelope and clearances. Four floors are illustrative. |
| Drive and motion | Select mechanism-compatible motor and driver adapters, direction convention, motion parameters and optional encoder calibration. Check compatibility with load, supply and stopping envelope. |
| Distance and weight | Select sensors, reference points, offsets, ranges, units, calibration validity and approved conversion from model mass to logical load. Validate both independently. |
| Doors, limits and protection | Define mechanism, sensing, optional actuation, both travel ends, required interlocks, emergency intervention, retention, isolation and applicable safety thresholds. |
| Communication and deployment | Identify controller placement, device bindings, telemetry, time mapping, freshness, resource budgets and required capabilities. Keep provisioning and identifying records private. |

**Lifecycle.** Provisional profiles allow unresolved design entries for review only. Deterministic mock profiles supply explicitly synthetic values and fault scripts. A physical profile requires measured calibration and approved applicable limits. Reject missing, conflicting, unsupported, incompatible or unverified required values and capabilities. Never promote a mock calibration to physical use. Replace only between runs with motion stopped, load secured, appropriate isolation and owner authorization. Invalidate affected calibration, compare versions at both ends, repeat compatibility and safety checks, then require fresh authorization. A failed replacement leaves activation inhibited. Retain the prior revision with its evidence for reproducibility.

**Logical translation.** Cross-check identity, building and served floors, starting floor and capacity against the logical run configuration. Any conversion of physical motion into nominal floors per second, acceleration, door durations or mapped kilograms needs explicit validation against the existing units and domains. Uneven spacing may preclude a faithful single nominal speed. Escalate an incompatible mapping before activation. Keep real travel limits, sensor offsets, raw mass and electronics out of allocation. An independent protective limit never changes the logical dispatch policy.

### Capability and change impact

Required functions include bidirectional drive and controlled stopping, calibrated distance and weight, door-state detection, both travel limits, supervised emergency stopping, isolation and independent retention. Encoder feedback and door actuation are optional. A selected encoder adds a plausibility check. Neither option can replace required evidence or protection. Mock adapters supply deterministic equivalents including invalid inputs. Real adapters expose actual measurements and validity. Mechanical protection still needs independent verification.

| Change | Expected impact | Revalidation |
|---|---|---|
| Motor or driver | Drive adapter, direction and motion profile, possibly controller strategy | Travel both ways, stopping, isolation, thermal and load suitability |
| Lifting mechanism | Geometry, dynamics, drive strategy and mechanical restraint design | New mechanical review, loss of power, retention and clearances |
| Distance device | Sensor adapter, range, calibration and sampling | Every floor, intermediate positions, invalidity and freshness |
| Floor spacing or count | Profile map and corresponding logical scenario settings | Two mock layouts, reachability, boundaries and calibrated stopping. Geometry beyond the envelope requires redesign review. |
| Manual or powered doors | Keep sensing, change service workflow and optional actuator adapter | Opening evidence, inhibition, closure before departure and fault cases |
| Revised calibration | Replace affected sensor mapping and invalidate dependent thresholds | Reference measurements, boundaries and load reconciliation |
| Controller placement | Deployment profile, adapter bindings and communication path | Failure isolation, clock alignment, deadlines, resources and recovery |

## State ownership

| State or decision | Sole authority | Constraint on consumers |
|---|---|---|
| Released originals and retries | PC RunSession | ScenarioSource gates originals. Registry links attempts. |
| Car choice | AllocationEngine | Endpoint transports the result. PC records it unchanged. |
| Executable order | PC ServiceScheduler | PC retains accepted revision per car. Executors report progress or veto. |
| Original identity and attempt history | PC TripRegistry | Logical IDs stay private. |
| Virtual position, motion, doors and simulated service | SimulationEngine | Sole virtual clock and executor for simulated cars. |
| Physical position and arrival | Local controller using validated distance | Display and PC projection preserve validity and origin. |
| Motor state and motion permission | Local controller | A command cannot prove movement or retention. |
| Physical door state | Local controller from door evidence | Unknown cannot establish opening or safe closure. |
| Measured load | Local controller from validated weight | Unknown never means empty. |
| Logical occupancy and load for the miniature car | PC accounting derived from confirmed trip transitions | Reconcile against approved mass mapping. A mismatch blocks unsafe progress. |
| Physical boarding and exit confirmation | Physical execution boundary validating controller evidence against the active passenger operation | OD6 must establish identity. Registry applies each once. Weight alone is insufficient. |
| Destination completion | PC TripRegistry from accepted service evidence | Require correct boarded trip, assigned destination and sufficient opening. Exit releases capacity later. |
| Physical fault latch | Local controller | PC records reports and owns separate link and run faults. Loss of contact leaves actual state unknown. |
| Physical availability for coordination | PC hybrid coordinator | Requires current local readiness and valid communication. Can withhold work, never grant local motion permission. |
| Evaluation timestamps | PC run timeline mapping recorded in EventJournal | Evaluator consumes accepted facts at cutoff. Keep original clocks and source timestamps. |
| GUI presentation | PC GUI | Snapshot consumer only. No physical transition from animation. |

## Hybrid time options

Standalone virtual time and existing remote live 1× behavior remain independent. The hybrid coordinator proposes advancement boundaries. SimulationEngine alone advances virtual execution. Local protection always runs independently of PC progress.

| Approach | Concurrency, release, ties and fairness | Pauses, communication and drift | Mock replay |
|---|---|---|---|
| Real-time coordinated steps | Both paths meet at common real-time ticks. Release due calls in canonical order. Tick grouping may distort short trips and stall all cars on a late step. | Pause at a safe barrier. Bound network jitter and tick drift to avoid missed deadlines. | Record tick boundaries and overruns. |
| Wall-clock-aligned logical time | Pace virtual events and online release from PC monotonic elapsed time. Merge confirmed events at mapped instants. Preserve original ties. A common timeline supports comparison if delay is accounted for. | Pause only with confirmed safe quiescence and agreed clock handling. Preserve acquisition and receipt separately and check drift. | Replace elapsed time with a scripted clock and replay delivery order. |
| Independent clocks with explicit mapping | Each executor progresses independently. Buffer and map events before merging ties and releasing dependent work. Fairness requires bounded mapping error and no lookahead. | Separate pause histories, delayed messages and drift corrections complicate irreversible decisions. | Replay all clock traces, mapping changes and delays. |

**Proposed OD7 direction.** Start with the second approach for a live run and deterministic logical pacing for mocks. This fits existing remote timing and permits overlapping service without waiting for each trip to finish. Do not use GUI frame time, backdate knowledge, or infer one-way delay from round trips. Keep inherited ordering within each stream. M4 must settle cross-source ties, late-event cutoffs, pause barriers, restart anchors and permissible skew. Withhold affected progression when order is ambiguous. Reconsider independent mapping if measured delay defeats alignment, or coordinated steps if bounded lockstep is demonstrably necessary.

## Controller deployment options

| Option | Resources, scheduling and isolation | Communication, failure containment and effort |
|---|---|---|
| A. Shared ESP32-S3 | Intended candidate. Allocation, control, sensing and diagnostics compete for CPU, memory and deadlines. Common reset risk. | Retain remote ETD and isolate control traffic logically. Fewer device boundaries but demanding stress and interference checks. |
| B. Separate allocation and control environments | Separate budgets can contain allocator stalls if resource isolation is verified. Local protection remains autonomous. | Preserve remote allocator. More synchronization, startup and link-loss cases. Higher integration effort. No device selected. |
| C. PC allocation and dedicated control | Reuse existing local allocation and free controller resources. PC failure still removes coordination. | Simpler dispatch communication, physical link still required. Changes intended demonstration and requires explicit owner approval. |

Keep all standalone options. [Allocation-only evidence](TASK11E_CLOSURE.md) and [trace evidence](ESP32_LIVE_TRACE.md) belong to different profiles. Neither proves combined feasibility. Require timing and jitter under concurrent dispatch, faults and telemetry, queue saturation, stack and heap margins, sustained traffic, reset behavior and stop independence with diagnostics on and off. Test T4, T5 and T7 before approving A. Escalate missed limits to the owner for B or C. No purchase or topology is assumed.

## Fault containment

Apply the [SRS safety gates](SRS.md#supervised-miniature-model-safety) before departure and throughout motion. Local inhibition includes controlled stopping and continued holding where applicable. Motor stop and mechanical restraint require separate evidence. No powered lifting before independent protection is accepted.

| Condition | Local or execution response | PC consequence |
|---|---|---|
| Invalid, stale or contradictory position, encoder disagreement or conflicting limits | Inhibit, stop and hold. Preserve conflicting readings. | Mark position unconfirmed. No inferred arrival. |
| Active travel end | Prevent travel beyond the limit. Report the affected end and unexpected activation. | Hold affected work for review. A limit alone cannot confirm a stop. |
| Open or unconfirmed door, unsafe or unknown required load | Block departure or stop and hold during motion. Allow legitimate open-door service only while safely held. | Retain occupancy until confirmed exit. Distinguish unsafe load from ordinary full-car refusal. |
| Critical control link loss | Detect locally and stop and hold without PC help. | Identify outstanding trips and show connection fault. No local fallback. Loss of allocation connectivity also fails dispatch explicitly. |
| Restart, expired or replayed work | Start inhibited. Reject obsolete authority. | Reconcile session and plan before recovery. Quarantine late, duplicate or mismatched confirmations without double credit. |
| Emergency stop, drive loss or power loss | Supervisor intervention and independent retention must remain effective. Power restoration grants no motion. | Preserve last evidence, flag unknowns and require protected inspection. |

**OD9 conflict. The proposed dispatch response remains unapproved.** The existing allocation view has no fault-availability flag. Dropping a car from a complete batch, fabricating a full load or rerouting a fixed assignment would change inherited behavior. Propose suspending new dispatch and physical orders on critical faults, retaining all pending work and recording a visibly interrupted run. Preserve confirmed virtual facts. Whether unaffected virtual work may drain is open. If evidence cannot be reconciled, terminate explicitly with unfinished originals. Require restored safeguards, reconciled state, deliberate authorized recovery and fresh work authority. Reconnection, GUI input or emergency release alone cannot resume movement.

## Walkthroughs

These six views use the fleet and execution components above. Each dispatch includes the readiness and observation gates described earlier. PC evidence means journal then registry then follow-up, with evaluation from the fixed cohort. The diagrams show causal order only.

### 1. Virtual trip

```mermaid
sequenceDiagram
    participant PC as RunSession
    participant A as Endpoint and allocator
    participant S as PC scheduler
    participant V as SimulationEngine
    participant E as PC evidence and evaluation
    PC->>A: Fleet observations and released attempt
    A-->>PC: Virtual car selected
    PC->>S: Fixed choice and current work
    S-->>PC: Ordered visits
    PC->>V: Accept plan
    PC->>A: Refresh after acceptance
    V-->>PC: Stop, opening and boarding facts
    PC->>E: Record each fact and update trip
    V-->>PC: Closure, travel, destination and opening
    PC->>E: Record and count completion once
    V-->>PC: Exit and closure
    PC->>E: Release capacity on exit and evaluate
```

### 2. Deterministic mock trip

```mermaid
sequenceDiagram
    participant PC as PC coordinator and scheduler
    participant A as Allocator via endpoint
    participant C as Execution boundary and controller
    participant M as Mock adapters
    participant E as PC evidence and evaluation
    PC->>A: Fleet observations and released attempt
    A-->>PC: Mock car selected
    PC->>PC: Append visits and accept plan
    PC->>A: Fresh fleet observations
    loop Pickup then destination
        PC->>C: Authorize next visit
        M-->>C: Scripted interlock observations
        C->>M: Permitted movement and stop
        M-->>C: Position, hold, opening and service evidence
        C-->>PC: Ordered mock confirmations
        PC->>E: Apply boarding or destination opening then exit as observed
        M-->>C: Confirm closure
        C-->>PC: Mock visit closed
    end
    PC->>E: Evaluate with mock provenance
```

### 3. Future miniature-car trip

```mermaid
sequenceDiagram
    participant PC as PC coordinator and scheduler
    participant A as Allocator via endpoint
    participant X as Physical execution boundary
    participant C as Local controller and real adapters
    participant E as PC evidence and evaluation
    PC->>A: Validated fleet observations and released attempt
    A-->>PC: Miniature car selected
    PC->>PC: Append visits and accept plan
    PC->>A: Fresh fleet observations
    loop Pickup then destination
        PC->>X: Authorize ordered visit
        X->>C: Current work subject to local permission
        C->>C: Verify interlocks, travel and confirm hold
        C-->>X: Measured stop and confirmed opening
        X-->>PC: Matched facts
        PC->>E: Record opening and score only at assigned destination
        C-->>X: Passenger evidence then closure
        X-->>PC: Confirm boarding or exit then closure
        PC->>E: Update occupancy and visit history
    end
    PC->>E: Evaluate originals at cutoff
```

### 4. Overlapping service

```mermaid
sequenceDiagram
    participant A as Allocator via endpoint
    participant PC as PC coordinator and scheduler
    participant V as Virtual executor
    participant X as Physical path
    participant E as PC evidence and evaluation
    PC->>A: First released attempt with observations
    A-->>PC: Virtual choice
    PC->>V: Accept ordered plan
    PC->>A: Post-plan refresh
    PC->>A: Fresh batch and next due attempt
    A-->>PC: Physical choice
    PC->>X: Schedule and authorize physical visit
    PC->>A: Post-plan refresh
    par Virtual service
        V-->>PC: Simulated stop and service facts
    and Physical service
        X-->>PC: Validated observations and confirmations
    end
    PC->>E: Merge each fact in mapped order by car and attempt
    E-->>PC: One cohort with separate completion clocks per trip
```

### 5. Link loss during travel

```mermaid
sequenceDiagram
    participant A as Allocator via endpoint
    participant PC as PC coordinator and scheduler
    participant C as Physical path
    participant E as PC evidence and evaluation
    PC->>A: Observations and released attempt
    A-->>PC: Physical choice
    PC->>C: Schedule and authorize travel
    PC->>A: Post-plan refresh
    C-->>PC: Valid motion observation
    Note over PC,C: Control link lost before arrival
    par Independent safety response
        C->>C: Detect loss, stop and hold
    and PC detection
        PC->>E: Record gap and preserve assignment
        PC->>PC: Show fault and provisionally suspend dispatch under proposed OD9
    end
    PC->>E: No arrival credit or complete score for unfinished trip
    Note over PC,C: Actual holding remains unverified by PC until evidenced
```

### 6. Profile replacement between runs

```mermaid
sequenceDiagram
    participant O as Authorized operator
    participant PC as PC coordinator
    participant P as Profile validation
    participant C as Local controller
    O->>PC: Request change outside active run
    PC->>C: Require stopped and secured state
    C-->>PC: Confirm inhibition and current state
    O->>P: Supply reviewed revision and calibration evidence
    P->>C: Check compatibility under safe isolation
    C-->>P: Capabilities and revision evidence
    alt Missing or inconsistent evidence
        P-->>PC: Reject activation and retain inhibition
    else Revalidation passed
        P-->>PC: Eligible for separately authorized new run
    end
    Note over PC,C: No dispatch, service or evaluation during replacement
```

## Decision register

| Classification | Position and rationale | Alternative or trigger for review |
|---|---|---|
| Fixed inherited invariant | Preserve A-01–A-05, H-01–H-04, D-01–D-05 and B-01–B-05 within EX3, online dispatch, passenger accounting and external contracts. | No hybrid option may silently change these. Escalate incompatibilities. |
| Approved architectural foundation | Compose execution paths around PC coordination. Reuse the scheduler and accounting semantics. | Review the integration seam if fleet-wide simulation assumptions prevent isolating virtual cars. A second allocator or simulated physical service would violate ownership. |
| Provisional and replaceable | Separate profile and adapter selection isolate hardware variation. Favor elapsed-time pacing for live concurrency. | Revisit representation at M4 and time strategy if bounded alignment fails. |
| Deferred until hardware selection | Geometry, drive, door mechanism, supply, protection and sensor choices depend on the model. | Compare manual and actuated operation, encoder and non-encoder designs against mandatory capabilities. |
| Deferred until calibration or measurement | Physical mappings, resource budgets and combined execution depend on measured margins. | Failed timing or isolation gates reopen deployment. |
| Requires owner approval | Passenger evidence, continuation after faults, deployment changes and powered work have independent gates. | Unresolved cases stay inhibited or uncredited. Architecture review grants no hardware authority. |

All [open decisions](SRS.md#open-decisions) remain open. The SRS retains their review milestones.

| Key | Decision still needed |
|---|---|
| OD1 | Layouts, dimensions, floor positions and travel envelope |
| OD2 | Motor, encoder, driver and supply selection |
| OD3 | Lifting, retention, isolation and emergency protection |
| OD4 | Door mechanism and confirmation. Simulated door evidence alone cannot meet physical sensing and service requirements. Any waiver requires owner review of the SRS. |
| OD5 | Weight scaling, logical reconciliation and overload handling |
| OD6 | Passenger-specific boarding and exit evidence |
| OD7 | Time mapping, cross-source ties, pause and drift |
| OD8 | Validity, freshness, operation correlation and timeouts |
| OD9 | Availability, pending obligations, fault containment and recovery |
| OD10 | Combined feasibility and deployment approval |

The [measurement register](SRS.md#measurement-register) remains authoritative. **All eight groups are TBD** including T1 position and clearance, T2 stopping time and distance, T3 load and scaling, T4 freshness and delay, T5 controller deadlines and jitter, T6 GUI lag and skew, T7 resources and sustained workload, and T8 retention and drift. No historical measurements set operational defaults.

## Requirements traceability

Each row describes design coverage only. S means standalone, M mock and P physical including its bench prerequisites. The last column gives the SRS scenario and [planned milestone](../ROADMAP.md). Shared coverage does not transfer acceptance between environments. The SRS retains priority, evidence criteria and conditional applicability.

| Requirement | Modes | Responsible boundary and coverage | Pending dependency | Verification |
|---|---|---|---|---|
| FR-01 | SMP | Fleet endpoint uses one unchanged allocator | Identical-input replay | V01 · M9 |
| FR-02 | SMP | RunSession gates config and canonical releases | Prefix and tie replay | V02 · M9 |
| FR-03 | MP | Scheduler orders authorized visits | OD8 plan matching | V04 · M7 |
| FR-04 | MP | Registry links final attempts and full-car retries | OD5 capacity progress | V04 · M7 |
| FR-05 | SMP | Evaluator retains original clocks and withholds incomplete totals | OD7 cutoff | V02 · M9 |
| FR-06 | P | Coordinator traces unforced service by each car | OD1, OD6 and model run | V15 · M12 |
| FR-07 | MP | Execution boundary matches boarding to waiting passenger | OD6 | V03 · M7 |
| FR-08 | MP | Registry counts assigned destination opening once | OD4, OD7 | V03 · M7 |
| FR-09 | P | PC accounting retains load until confirmed exit | OD5, OD6 | V15 · M12 |
| FR-10 | SMP | Journal preserves failures and export rejects unsupported outcomes | OD9, C-02/C-03 | V11 · M9 |
| FR-11 | P | Controller authorizes bidirectional travel | OD1, OD2, T1 | V05 · M11 |
| FR-12 | P | Distance adapter and controller validate floor zones | OD1, T1 | V13 · M11 |
| FR-13 | P | Controller stops and restraint holds through dwell | OD3, T1, T2, T8 | V05 · M11 |
| FR-14 | P | Weight adapter validates calibrated readings | OD5, T3 | V06 · M11 |
| FR-15 | P | Door sensing distinguishes unknown state | OD4, OD8 | V07 · M11 |
| FR-16 | MP | Controller requires service and closure before departure | OD4, OD6 | V03 · M7 |
| FR-17 | P | Controller cross-checks encoder if selected, proposed | OD2, T1 | V13 · M11 |
| FR-18 | P | Limit adapters distinguish ends and conflicts | OD1, OD3 | V09 · M11 |
| FR-19 | MP | GUI separates origin, command and confirmed state | Snapshot integration | V04 · M8 |
| FR-20 | MP | Execution boundary rejects duplicate or late facts | OD7, OD8 | V11 · M9 |
| FR-21 | P | Telemetry and GUI preserve freshness and visibility | T4, T6 | V15 · M12 |
| FR-22 | MP | Coordinator flags lost connection and pending work | OD9, T4 | V10 · M9 |
| FR-23 | M | Mock adapters exercise pickup through exit | OD4, OD6 and script | V03 · M7 |
| FR-24 | MP | Coordinator merges overlapping histories | OD7 | V04 · M7 |
| FR-25 | P | Physical boundary gates each service fact | OD4, OD6, OD8 | V15 · M12 |
| NFR-01 | S | Standalone entry retains all modes and formats | Regression and contract diff | V01 · M9 |
| NFR-02 | M | Scripted adapters and clock reproduce evidence | OD7 deterministic ordering | V04 · M9 |
| NFR-03 | SMP | Allocation core isolated from execution libraries | Dependency and replay review | V01 · M9 |
| NFR-04 | MP | Endpoint and telemetry bound queues and reject excess explicitly | T7 | V10 · M9 |
| NFR-05 | MP | GUI consumes bounded snapshots without blocking faults | T6 | V04 · M9 |
| NFR-06 | P | Deployment gate stresses concurrent board workloads | OD10, T4, T5, T7 | V14 · M11 |
| NFR-07 | MP | Diagnostics retain source, time, car, reason, known operation and gaps | OD8 | V11 · M9 |
| NFR-08 | MP | Profile maps configurable counts and spacing | OD1 and two mock layouts | V13 · M6 |
| NFR-09 | SMP | Network boundary rejects public and wildcard binds | Approved private interface | V01 · M9 |
| NFR-10 | SMP | Profile and report handling exclude sensitive data | Release inventory | V14 · M11 |
| SAF-01 | MP | Local door interlock inhibits unsafe motion | OD4 | V07 · M11 |
| SAF-02 | MP | Controller blocks invalid or stale position | OD8, T1, T4 | V08 · M11 |
| SAF-03 | MP | End limits constrain drive and stopping displacement | OD1, T1, T2 | V09 · M11 |
| SAF-04 | MP | Load interlock rejects unsafe or unknown mass | OD5, T3 | V06 · M11 |
| SAF-05 | MP | Controller stops and holds independently on link loss | OD9, T4 | V10 · M12 |
| SAF-06 | MP | Controller inhibits on disagreement and rejects arrival | OD8 | V11 · M11 |
| SAF-07 | MP | Local authorization gate rejects stale work after restart | OD8, OD9 | V11 · M12 |
| SAF-08 | MP | Recovery requires safe state and fresh permission | OD9 | V12 · M12 |
| SAF-09 | P | Independent mechanical retention survives drive loss | OD3, T8 | V16 · M11 |
| SAF-10 | MP | Supervisor stop inhibits restart and preserves holding | OD3, T2, T8 | V16 · M11 |
| SAF-11 | P | Isolation preserves restraint without automatic restart | OD3, T8 | V16 · M11 |

For all applicable motion faults require inhibition before departure and stop and hold during travel under T2 and T8. Exercise injected faults at M9 before protected bench or model checks. The Task 2 host regression record of 25/25 headless and 28/28 Qt entries covers inherited software only. No hybrid test or physical acceptance is claimed. Task 4 requires separate authorization.
