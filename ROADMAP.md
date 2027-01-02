# SmartElevator-FinalProject roadmap

**Task 1 is complete and published. [Task 2](docs/SRS.md) is approved and complete. [Task 3](docs/HYBRID_HLD.md) is approved and complete as a flexible architectural foundation. [Task 4](docs/HYBRID_INTERFACES.md) is approved and complete as a flexible specification foundation. [Task 5](docs/PHYSICAL_CONTROLLER.md) is approved and complete for the hardware-independent controller. [Task 6](docs/MOCK_HARDWARE.md) is approved and complete for mock hardware and deterministic single-car scenarios. [Task 7](docs/HYBRID_INTEGRATION.md) is approved and complete for headless hybrid mock execution. [Task 8](docs/HYBRID_GUI.md) is approved and complete for the hybrid mock GUI. Task 9 is complete for [software verification](docs/SOFTWARE_VERIFICATION.md). The [physical readiness assessment](docs/PHYSICAL_READINESS.md) records the outstanding hardware gates. Further hardware operation requires separate approval. Task 10A is approved and complete. Task 10B is complete as a provisional planning baseline. [Tasks 10C.1 and 10D.1](docs/COMPONENT_DIAGNOSTICS.md#physical-results) are approved and complete for the isolated console. [Task 10C.2](docs/LCD1602_DIAGNOSTICS.md) is approved and complete. [Task 10D.2 isolated LCD checks](docs/LCD1602_DIAGNOSTICS.md#physical-results) passed within the recorded scope, approved for closure. The VL53L0X is temporarily unavailable during soldering. Tasks 10C.3, 10D.3 and the dependent shared display/ranging checks are deferred. [10C.6 stepper diagnostics](docs/STEPPER_DIAGNOSTICS.md) and [10D.6 functional verification](docs/HARDWARE_CONTROL.md#bench-verification) are complete for unloaded bench use only. Physical elevator motion remains denied. [10C.5 SG90 diagnostics](docs/SG90_DIAGNOSTICS.md) and [10D.5 physical verification](docs/SG90_DIAGNOSTICS.md#operator-confirmed-movement) are functionally complete for independent bench use. Mechanical calibration is deferred to assembly. Electrical and integrated qualification remain open. [10C.7 status LEDs](docs/COMPONENT_DIAGNOSTICS.md#incremental-gates) are a candidate pending hardware confirmation and authorization.** This is the proposed engineering sequence for the [hybrid demonstration](docs/PROJECT_SCOPE.md). The [original assignment roadmap](docs/ROADMAP.md) remains historical evidence. Each gate requires explicit owner approval before proceeding. No milestone grants permission to connect or power hardware.

## Task 1 baseline verification

On Windows, fresh Ninja Debug builds with GCC 16.2.0 passed 25 of 25 headless CTest entries and 28 of 28 Qt-enabled entries, with zero failures or skips. The Qt suite includes the headless entries. The remote Qt group reported 16 passes and zero skips using a VirtualBox host-only interface for optional LAN cases. This verifies inherited host behavior at `19efa0e`. No physical hardware was used.

## Hardware-independent work

| Milestone and scope | Depends on | Deliverable | Verification criterion | Owner gate |
|---|---|---|---|---|
| 1. Establish the repository foundation | Independent EX3 continuation at `19efa0e` | Scope, roadmap, operating guidance and host regression record | Check remote, inherited tree, links and both fresh host suites. Account for skips and failures. | Accept foundation and authorize requirements work |
| 2. Define requirements and acceptance criteria | 1 | Hybrid scenarios, safety constraints and measurable acceptance matrix | Map each outcome to observable evidence, including failures and unresolved assumptions | Approve requirements and evidence plan |
| 3. Design hybrid architecture | 2 | Component diagram, state ownership and timing boundaries | Trace one virtual trip, one physical trip and one communication loss without competing authorities | Approve the architectural foundation while keeping deployment open |
| 4. Specify execution interfaces and communication | 3 | Mock/real execution contract, telemetry, correlation, timing and recovery design | Walk through stale, duplicate, out-of-order and missing confirmations while preserving the allocation protocol | Approve the interface specification while keeping the critical-fault policy open |
| 5. Design and implement the physical-car state machine | 4 | Controller transitions and hardware-independent tests | Verify permitted transitions and inhibited motion on invalid inputs using injected events | Approve controller behavior for mock integration |
| 6. Build mock adapters and deterministic scenarios | 4–5 | Mock motor, distance, weight and door inputs, limit events and configurable floor map | Replay nominal and fault scenarios with identical event histories and explicit mock provenance | Accept mock evidence |
| 7. Integrate hybrid simulation | 5–6 | Two simulated cars and one mock-controlled car using one allocator | Reconcile assignments, scheduling, clocks and original trips across both execution paths | Accept mock hybrid execution |
| 8. Integrate GUI and hardware-state presentation | 7 | Views for source, command, confirmed state and fault status | Check that unavailable readings are visible and animation cannot complete a trip | Approve operator workflow |
| 9. Verify regressions, integration and faults | 7–8 | Regression and fault matrix with reproducible traces | Recheck inherited modes, interruption, overload, invalid sensing and recovery using mocks | Software evidence accepted. Mechanical planning requires separate approval. |

## Task 10 — Hardware preparation and deferred mechanical design

Task 10A records the native ESP-IDF direction. See the [hardware baseline](docs/HARDWARE_BASELINE.md), [compile review](docs/TASK10A_NATIVE_ESP_IDF_REVIEW.md), [SRS impact](docs/HARDWARE_REQUIREMENTS_IMPACT.md) and [integration plan](docs/PRE_MECHANICAL_INTEGRATION_PLAN.md). No physical work is authorized. Every later gate requires separate approval. Bench work requires the [safety prerequisites](docs/PROJECT_SCOPE.md#motion-safety-prerequisites) appropriate to the proposed test. No powered lifting precedes mechanical and independent protection review.

| Milestone and scope | Depends on | Deliverable | Verification criterion | Owner gate |
|---|---|---|---|---|
| 10A. Hardware baseline and architecture review | 2, 4, 9 | Reference mapping, native architecture, impact and capacity review | Trace assumptions and distinguish compile evidence from device behavior | Approved and complete |
| 10B. Hardware profiles, GPIO and electrical planning | 10A | [Template and diagnostic gates](docs/HARDWARE_CONFIGURATION.md), [pins](docs/ESP32_GPIO_MAP.md) and [electrical plan](docs/ELECTRICAL_INTEGRATION.md) | Check conflicts, supply assumptions and disabled defaults | Approved for planning only |
| 10C. Native ESP-IDF adapters and diagnostics | 10B | [Isolated terminal and adapter sequence](docs/COMPONENT_DIAGNOSTICS.md#incremental-gates) | Check error handling, link coverage and disabled outputs | Review before bench access |
| 10D. Individual component bench verification | Corresponding 10C increment and approved safeguards | Component records | Verify individual responses and failures without suspended loads | Review bench evidence |
| 10E. Integrated ESP32 resource and timing verification | 10D | Combined workload measurements | Check timing, memory and fault margins | Review deployment feasibility |
| 10F. PC and controller communication integration | 10E.10B for 10F.1 only, 10E qualification still open | Correlated execution and observation path | Check loss, replay, recovery and protocol separation | Accept communication evidence |
| 10G. Mechanical design and final configuration | 10F | Geometry, transmission, loads, protection and configuration | Review clearances, retention, isolation and power loss | Approve mechanical design separately |

**10G preliminary record only.** The [existing structure](docs/HARDWARE_BASELINE.md#task-10g-preliminary-mechanical-baseline) has floors 0, 1 and 2 at nominal 0, 200 and 400 mm. The owner retains design and assembly decisions. Final review still depends on 10F. Tasks 10E, 10F and 10G remain open. Motion remains DENIED.

For 10C through 10F, keep the inhibited serial diagnostics mode separate from elevator execution. The owner confirmed availability of the 5161AS seven-segment display. Its wiring, pin mapping, resistor configuration and physical operation await independent verification. No display implementation is authorized. The HX711 and load cell remain unavailable with pins reserved. Implement and verify available components individually. Each powered combination needs passing evidence for its participants and explicit owner confirmation. Unavailable devices remain excluded from independent diagnostics and cannot satisfy required service functions. Each implementation requires separate approval.

**10E.1 software increment published.** The [execution boundary](docs/HYBRID_INTEGRATION.md#task-10e1-execution-boundary) separates visit submission and acknowledgment from evidence. MockCar remains the sole application provider. This work grants no motion authorization. Task 10E still requires integrated ESP32 measurements. Task 10F remains pending with no execution transport implemented.

**10E.2 software increment published.** The [synthetic execution session](docs/EXECUTION_SESSION.md) validates bounded messages, operation history, ordered observations and inhibited recovery in process. No remote execution provider or network connection is included. Tasks 10E and 10F remain open. Physical motion authorization remains DENIED.

**10E.3 software increment published.** The [synthetic adapter](docs/EXECUTION_SESSION.md#task-10e3-synthetic-adapter) connects both session ledgers to MockCar through the existing execution boundary in host tests only. Tasks 10E and 10F remain open. No physical motion is authorized.

**10E.4 software increment published.** [Synthetic revision 2](docs/EXECUTION_SESSION.md#task-10e4-execution-evidence-and-recovery) requires correlated transfer and closure evidence. Interrupted visits remain unfinished and recovery stays inhibited. Tasks 10E and 10F and decisions OD7, OD9 and OD10 remain open. Physical motion authorization remains DENIED.

**10E.5 software increment published.** [Session telemetry](docs/HYBRID_GUI.md#synthetic-session-telemetry) exposes synthetic visit history through the existing hybrid GUI snapshots. No hardware or recovery controls. Tasks 10E and 10F and OD7, OD9 and OD10 remain open. Physical motion remains DENIED.

**10E.6 compile-only review.** [ESP-IDF archive and resource estimates](esp32/README.md#task-10e6-compile-only-execution-check) cover controller, synthetic session v2 and framing. That archive did not test runtime scheduling or deployment. Tasks 10E/10F and OD7/OD9/OD10 remain open. Physical motion remains DENIED.

**10E.7 software review.** [Inhibited adapter](esp32/README.md#task-10e7-inhibited-adapters) combines driver status with separate controller inputs. No actuation, live sensors or runtime qualification. Tasks 10E/10F and OD7/OD9/OD10 remain open. Physical motion remains DENIED.

**10E.10A software review.** [Integrated bench](esp32/README.md#task-10e10a-integrated-bench)
combines the allocator, inhibited controller, synthetic channel and metrics in a
separate application.

**10E.10B complete within smoke-test scope.** The [physical ESP32-S3 run](esp32/README.md#task-10e10b-hardware-smoke-test)
completed six synthetic cycles, selected A and rejected the visit as intended.
Main stack headroom reached a minimum of 9,424 bytes. Sustained workload margins,
live communication and integrated hardware qualification remain unverified.
Tasks 10E/10F and OD7/OD9/OD10 remain open. Physical motion remains DENIED.

**10F.1 software scope.** The owner authorized [inhibited execution TCP](esp32/README.md#task-10f1-execution-tcp-bench)
after the smoke test. Defer sustained synthetic workload testing to final
integrated validation (Task 12). Carry the open 10E resource and timing gate
through that review. This scheduling decision grants no hardware permission
and waives no prerequisite for powered work. Live ESP32 communication remains
unverified. Tasks 10E/10F and OD7/OD9/OD10 remain open. Motion remains DENIED.

**10E.9 software review.** [Execution communication](esp32/README.md#task-10e9-execution-channel) passed deterministic stream tests and an isolated ESP32-S3 archive build. That review did not exercise sockets. Tasks 10E/10F and OD7/OD9/OD10 remain open. Physical motion remains DENIED.

**10E.8 software review.** [Bounded instrumentation](esp32/README.md#task-10e8-readiness-metrics) compiled for ESP32-S3. Host timing inputs are synthetic. Runtime memory, timing and workload margins remain unverified. Tasks 10E/10F and OD7/OD9/OD10 remain open. Physical motion remains DENIED.

## Integrated hardware and acceptance

| Milestone and scope | Depends on | Deliverable | Verification criterion | Owner gate |
|---|---|---|---|---|
| 11. Integrate and calibrate hardware | Task 10 prerequisites and approved bench safeguards, with only the sustained synthetic test deferred to Task 12 | Wiring, calibrated sensors, controller integration and resource measurements | Confirm safe inhibition, protection against descent, floor sensing, load scaling and timing under controlled conditions | Accept calibration and safety evidence before hybrid motion |
| 12. Validate end-to-end hybrid operation | 9, 11 | Physical and virtual run records, fault results and acceptance matrix | Match actual confirmations to trips and GUI state. Recheck standalone EX3 modes and resource margins, including deferred 10E sustained synthetic load. | Accept physical evidence and residual limitations |
| 13. Report results and prepare the final demonstration | 12 | Reproducible demonstration guide, results, limitations and evidence index | Rehearse the demonstration and review traceability and privacy of proposed materials | Approve final presentation and separately authorize publication |
