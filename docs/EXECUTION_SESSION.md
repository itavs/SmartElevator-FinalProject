# Task 10E.2 execution session

**Synthetic messages only. Physical motion authorization remains DENIED.**
The original session tests run on the host. See the [10F.1 TCP bench](../esp32/README.md#task-10f1-execution-tcp-bench)
for the isolated network binding.
The [execution specification](HYBRID_INTERFACES.md#separate-execution-communication),
[architecture](HYBRID_HLD.md) and [requirements](SRS.md) govern this increment.
The [10E.1 coordinator](HYBRID_INTEGRATION.md#task-10e1-execution-boundary) uses MockCar directly by default. The optional GUI session scripts wrap that same mock. The new library has no actuator, socket, passenger model, journal writer
or allocation endpoint. Its test peer exercises protocol behavior without simulating a second controller.

## Synthetic wire revision 2 (Task 10E.4)

[Codec and reducer](../src/execution_session.cpp) use the existing four-byte big-endian
length prefix and UTF-8 frame functions. The execution API takes exactly one complete
frame, up to 384 bytes including the prefix. It checks the declared length before
invoking the shared decoder. A partial, concatenated, corrupt or unknown frame fails
the session. The [execution channel](../esp32/main/execution_channel.cpp) assembles streams outside this API.

Payload fields in order, separated by single ASCII spaces, with no trailing space:

```text
EXEC-SYN/2 kind run session boot car profile profile_tag sequence reply operation visit revision floor expiry destination occurred value crc32
```

Integers use canonical decimal spelling, unsigned 64-bit except signed 64-bit floor,
unsigned kind and 32-bit CRC. The CRC covers all payload bytes through the last space
(reflected polynomial 0xEDB88320, initial and final XOR 0xFFFFFFFF). The decoder parses
bounded fields and compares the whole re-encoded frame. CRC detects accidental damage.
Neither CRC nor sequence authenticates a peer.

Both ends have a pre-agreed nonzero run, session, boot, opaque car token, profile
revision and profile content tag. The test tag identifies a fixture, without establishing
real profile integrity. Every message must match. The caller supplies sender direction
independently of the kind. Each direction starts at sequence 1. Reply zero denotes
an unsolicited message. Operation-scoped messages repeat the immutable command tuple
(operation, visit, accepted plan revision, target floor, exclusive expiry and destination flag). The flag is 0 for pickup and 1 for destination.
All except floor and flag must be positive. Unused slots are zero. No private passenger ID, future call,
cohort or allocation payload is encoded.

| Kind ID and name | Sender | Meaning and correlation |
| --- | --- | --- |
| 1 hello, 2 ready | PC, peer respectively | Agree binding. Ready references hello and reports synthetic-only capability 1. |
| 3 submit | PC | Request one synthetic visit. No local enable. |
| 4 query, 13 status | PC, peer respectively | Query the original command. Status references query and confirms retained stage. |
| 5 cancel, 17 cancelled | PC, peer respectively | Cancel current command. Reply references cancel. No proof of rest. |
| 6 recover, 20 inhibited | PC, peer respectively | Deliberate recovery request and correlated inhibited reply only. |
| 7 host_link, 19 link | PC, peer respectively | Session progress only. No observation renewal. |
| 8 host_fault, 18 fault | PC, peer respectively | Session-wide failure, reason 1-255 and occurrence time. Retain origin and both times. |
| 9 received, 10 accepted, 11 rejected | Peer | Reply to submit. Rejection has reason 1-255. No service evidence. |
| 12 pending | Peer | Accepted work still outstanding. References submit. |
| 14 arrival, 15 open | Peer | Synthetic facts referencing submit. Arrival requires all three fixture flags (presence, rest, holding, mask 7). Opening requires sufficient opening (1). |
| 21 transfer | Peer | References submit. Value 1 confirms boarding, 2 confirms exit and 3 records failed pickup. Only 2 is valid at a destination. |
| 22 closed | Peer | References submit and names the original transfer sequence in value. |
| 16 complete | Peer | References submit and names the closure sequence in value. Completes only the synthetic operation. |

Status values follow [Stage](../include/smartelevator/execution_session.hpp) in order
from 1 to 6. This deliberately small fixture reports categorical evidence only.
It cannot measure position, load, independent retention, door state or passenger transfer.

## Lifecycle and rejection rules

- Each endpoint validates its own outgoing and incoming transcript in order.
  Fresh -> negotiating -> ready requires hello and the matching ready response.
  Ready permits only synthetic protocol work. A submission enters active.
- Submitted -> received -> accepted permits pending updates and evidence.
  Rejection before acceptance retains the reason and returns to ready.
  Require arrival, opening, transfer outcome and closure in order.
  Only matching completion with a closure reference returns accepted work to ready. No stage grants
  passenger credit. The PC retains exclusive service accounting authority.
- Explicit cancellation enters cancelling. The matching cancellation response
  ends in inhibited. Fault, disconnect, malformed input, identity mismatch,
  ordering failure or unsafe ambiguity terminates normal processing.
  A newer session for the same run, car and profile can rebind after failure,
  including a changed boot. It preserves history and enters inhibited.
  Recovery proceeds through recovering back to inhibited. It cannot resume work.
- The fixture uses a shared monotonic millisecond clock. Record acquisition
  separately from endpoint receipt. Reject samples before submission, from
  the future or beyond the caller-supplied freshness bound. Require fresh
  arrival at opening and fresh closure at completion. Command expiry blocks
  late progress. Query and cancellation remain possible after expiry.
  A heartbeat never establishes physical state. No wall-clock watchdog or
  production timeout is implied. Local protection must remain autonomous.

## Bounded replay and reconciliation

One outstanding operation, one outstanding query, no waiting work queue.
Each session retains eight command outcomes without eviction, at most four samples
per outcome and the last message per sender. The fixture holds at most one
delayed response. Busy or full admission fails closed without displacing records.
A session-wide fault needs no free operation slot. Lookup scans at most eight
records. Encoding and decoding use bounded temporary storage.

Exact last-frame duplicates have no effect. Conflicting same-sequence content,
gaps and older frames fail closed. New commands require strictly increasing
operation and visit IDs and a nondecreasing plan revision. An identical known
command at a new sequence returns duplicate and leaves its outcome available
via find or query. Changed content fails. Repeated identical active samples
retain the original receipt and sequence. Contradictions fail.

Missing ACK leaves work unresolved. The caller initiates a query under the
original identity. The [in-process fixture](../tests/execution_session_tests.cpp)
can redeliver the missing cached reply at its original sequence before returning
status. Status must match retained history. If the gap cannot be repaired, the
session fails. No status synthesizes an observation or retries motion. No
background retransmission or unbounded reorder queue exists.

## Verification and limits

Run the following against either configured host build directory:

```text
ctest --test-dir <build> -R "^(execution_session_tests|hybrid_execution_tests|hybrid_tests)$" --output-on-failure
```

The fixture uses separate PC and peer ledgers with controlled delivery. It checks
nominal progress, replay, lost responses, delayed and invalid evidence, capacity,
faults, cancellation, restart, clock and codec guards. It uses a 10 ms synthetic
freshness window solely to exercise boundary cases.

### Historical Windows host results (10E.2, revision 1)

Final CTest runs passed 34/34 headless and 38/38 with Qt. Each included seven
session groups, 1,158 existing hybrid checks and 16 execution boundary cases.
The fixture measured sizeof(Session) at 1,504 bytes on this host. This excludes
temporary codec storage and provides no ESP32 memory or timing evidence.

The first focused run exposed incorrect sender classification for ready.
Corrected and covered by a direction test. In the initial Qt sweep, the existing
remote GUI disconnect case timed out waiting for a listener port before peer
startup (37/38 suites passed). The isolated retry and final full run both passed
16/16 remote GUI cases without skips or timeout changes. Root cause remains
unconfirmed. The GUI test executable does not link the execution session library.

Before editing, the [10E.1 scenarios](HYBRID_INTEGRATION.md#reproduce) were
captured on `c4189eafadff5b4fecbc4eba2e36d81262e0e319`. Both final builds
matched their policy-specific normal and emergency stdout byte for byte
(eight comparisons, exit codes 0 and 2 respectively). Both normal runs finished
5/5 at 36.07 s with objective 55.235 s. Both emergencies stopped at 0.43 s
with 0/5 complete and no full score. These comparisons verify the unchanged
MockCar path independently of the synthetic protocol fixture.

### Deferred work

Before a remote provider, review actual profile verification, served floors,
per-phase authority, observation quality, sensor units, clock mapping, durable
restart history, transport admission, secure peer authentication, independent
link-loss handling and reconciliation of unresolved work. OD7, OD9, OD10,
physical budgets and deployment remain open. No hardware readiness follows
from these tests. Tasks 10E and 10F remain open.

## Task 10E.3 synthetic adapter

Historical revision 1 behavior and evidence follow. See [10E.4](#task-10e4-execution-evidence-and-recovery) for current behavior.

The [adapter](../src/synthetic_execution.cpp) implements the [provider interface](../src/hybrid_execution.hpp)
by specializing MockCar only in the [test target](../tests/synthetic_execution_tests.cpp).
The application still constructs MockCar directly. The coordinator, controller, allocator,
passenger registry and evaluator are unchanged.

1. Two session ledgers exchange framed hello and ready messages on a shared synthetic
   clock. Run, car and profile tag are fixed fixture tokens. The boot, session and
   profile revision come from MockCar. This is a single synthetic car per run.
2. The peer validates a submission before forwarding its decoded visit once to
   MockCar. Acceptance follows controller acceptance. A simulated lost ACK triggers
   an original-operation query and cached response delivery, never a second dispatch.
3. The existing controller advances first on every poll. Only MockCar's validated stop
   and opening facts generate arrival and open frames. Completion references that
   opening. The adapter withholds the associated passenger batch until the PC ledger
   confirms it. The coordinator stamps receipt without changing occurrence time.
4. Revision 1 ends the protocol operation at verified opening. Motion start, transfer,
   physical exit and closure remain local MockCar facts. The coordinator still waits
   for closure before the next visit. No passenger IDs cross the codec. An operation
   completion alone cannot create a passenger event.
5. The fixture can hold one destination opening for one poll. The mock continues
   sampling. Overlapping evidence fails closed. A lost opening causes a sequence gap.
   A changed boot or wrong floor invalidates delivery. Disconnection or a controller
   fault terminates processing. Cancellation interrupts MockCar first and cancels
   outstanding protocol work where possible. No recovery is automatic.

The 70 kg passenger, 250 ms evidence window and 10 ms sample period belong to this
fixture only. The eight-operation session limit remains in effect. No physical
network, clock synchronization, sensor qualification or deployment is exercised.
OD7, OD9 and OD10 remain open. Physical motion authorization remains DENIED.

Windows verification passed 35/35 headless and 39/39 Qt. The 24 adapter cases
cover both policies. For normal and emergency scripts each normal delivery,
duplicate delivery and lost acceptance run matched the direct MockCar trace.
Single-trip cases check delayed delivery, missing opening, changed floor, peer
restart, disconnect and cancellation. Both builds also reproduced all four
direct CLI traces from 3338c0b25bd26b7552a2a9701baee68f286c0d96 byte for byte.

## Task 10E.4 execution evidence and recovery

Revision 2 rejects revision 1 frames. Only host tests and opt-in [GUI session scripts](HYBRID_GUI.md#synthetic-session-telemetry) use this protocol.
Each visit now retains four samples instead of two. No change to the eight records,
384-byte frame cap, single outstanding operation or one-poll delay buffer was needed.
The [adapter](../src/synthetic_execution.cpp) takes visit purpose from the current plan
head. MockCar remains the only source of synthetic controller facts.

A validated opening can still establish destination time for the matching onboard
passenger. Exit requires a separate transfer. Closure references that transfer,
and completion references closure. Failed pickup is a transfer outcome without
boarding credit. Only the existing coordinator may handle a confirmed refusal.
Missing evidence never triggers a replacement dispatch. No passenger ID is sent.

Samples must be fresh at delivery and nondecreasing in occurrence time. The first
validated transfer and closure keep their original sequence and timestamps across
duplicates. Historical transfer does not assert current physical state. A delayed
batch is withheld until validated. A gap, conflict, changed boot or disconnection
fails the session. An interrupted visit retains the outstanding plan and verified
facts, even when exit was seen before closure was lost. Withhold the complete score.
A deliberate rebind retains the ledger in memory and stays inhibited. There is
no automatic replay, durable restart recovery or physical safety claim.

Windows focused verification passed all four affected suites: eight protocol groups,
36 synthetic provider cases, 16 execution boundary cases and 1,158 hybrid checks.
The host session object measured 2,352 bytes excluding temporary storage. All four
headless CLI traces matched the 10E.3 baseline byte for byte. The previous full
35/35 headless and 39/39 Qt results apply to 10E.3 only.
