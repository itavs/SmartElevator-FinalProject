# ESP32-S3 allocation communication host

Task 11C used the ESP32-S3-DevKitC-1-N8R8 reference configuration with **ESP-IDF v5.5.6**, C++17, exceptions and no RTTI. Task 11E subsequently ran the diagnostic on the physical 16 MB ESP32-S3 and used Wi-Fi/TCP with the controlled server and full CLI and GUI. The [physical validation record](../docs/TASK11_IMPLEMENTATION_PLAN.md#physical-validation) distinguishes device logs, owner-confirmed runs and offline tests. The owner approved [Task 11 closure](../docs/TASK11E_CLOSURE.md) within the official assignment scope.

The firmware references the existing domain/value/engine sources without copies or modifications. allocation_transport adds shared frame/JSON/session/socket code and reuses the existing exact configuration decoder. Platform Wi-Fi startup is isolated in main/communication_host.cpp. No Qt, simulator, scheduler, generator, journal, evaluator or CSV writer is linked. [TRANSPORT_PROTOCOL.md](../docs/TRANSPORT_PROTOCOL.md) defines envelopes, limits and lifecycle; [TASK11_IMPLEMENTATION_PLAN.md](../docs/TASK11_IMPLEMENTATION_PLAN.md) records actual evidence.

## Reproduce the Windows firmware build

Use the existing isolated SDK without installing/upgrading tools. From the repository root in a fresh PowerShell:

```powershell
$espRoot = Join-Path $env:USERPROFILE 'esp'
$env:IDF_PATH = Join-Path $espRoot 'esp-idf-v5.5.6'
$env:IDF_TOOLS_PATH = Join-Path $espRoot 'tools-v5.5.6'
$env:PATH = (Join-Path $env:IDF_TOOLS_PATH 'python_env/idf5.5_py3.12_env/Scripts') + ';' + $env:PATH
. "$env:IDF_PATH/export.ps1"
idf.py --version
$firmwareBuild = Join-Path (Get-Location) 'build/task11c-esp32'
$firmwareConfig = Join-Path $firmwareBuild 'sdkconfig-large'
idf.py -C esp32 -B "$firmwareBuild" -D IDF_TARGET=esp32s3 -D "SDKCONFIG=$firmwareConfig" build
idf.py -C esp32 -B "$firmwareBuild" size
```

Check exit status after every command. A fresh reproduction must use a new sdkconfig: defaults seed a new configuration, not override an old file. Use only build for unchanged-target incremental work. Absolute paths avoid IDF -C/-B ambiguity. Do not delete existing build directories or run set-target/fullclean against previous evidence.

SDK/tools/venv, generated configs, ELF/bin/map/logs and all build products stay outside Git. Defaults select the SDK single 1500KiB application partition: Wi-Fi/JSON exceed the previous 1MiB diagnostic partition. Flash remains 8MB; PSRAM is not enabled or relied on. This offline reference layout is not permission to overwrite a device.

All three project components append -std=c++17 because IDF otherwise appends C++23 after the CMake property. Main checks C++17, binary64 double, exceptions and disabled RTTI. Inspect compile_commands.json, toolchain/cxxflags and config/sdkconfig.h. SDK headers/macros emit documented extension warnings under C++17/pedantic; no language/warning setting is relaxed to hide them.

## Private configuration boundary

CONFIG_SMART_ELEVATOR_DIAGNOSTIC defaults disabled. The communication application requires explicit local CONFIG_SMART_ELEVATOR_WIFI_SSID, CONFIG_SMART_ELEVATOR_WIFI_PASSWORD, CONFIG_SMART_ELEVATOR_PC_IPV4 and CONFIG_SMART_ELEVATOR_PC_PORT. Strings default empty; port 3333 is a software convention, not a class requirement. Missing configuration returns an explicit error before initializing Wi-Fi/NVS. No fixed production Requests or fallback network exists.

Later separately authorized provisioning can use ignored build-local sdkconfig/menuconfig. Never put credentials into tracked defaults. Generated configs and resulting firmware contain secrets and must stay private. No real credentials were supplied in 11C. Passwords are not logged. Wi-Fi configuration is RAM-only, requires WPA2-or-stronger authentication and an explicitly selected RFC1918 PC address. NVS failure never causes automatic erase. No reconnect, discovery, public address, firewall rule or forwarding is implemented.

The client connects once and runs the same AllocatorSession as the host peer. CONFIG_READY follows real core initialization; OBS_APPLIED follows complete batch application. Scoped cleanup closes TCP and stops Wi-Fi on terminal exit. The assignment image used an 8,192-byte main stack and retained a measured minimum of 480 bytes. The later trace-capable build uses 12,288 bytes and recorded a minimum of 4,464 bytes in its controlled fixture. Recheck both resource use and headroom on each new firmware/load profile. [Trace build and measurements](../docs/ESP32_LIVE_TRACE.md) Driver resource reclamation after close was not measured. Process-wide esp_netif initialization has no supported deinit and is not claimed reclaimable per session.

## Optional Task 11B diagnostic

CONFIG_SMART_ELEVATOR_DIAGNOSTIC=y selects the retained typed allocation_fixture.hpp diagnostic instead of communication. Its host reference tests remain in root CTest. Fixed diagnostic inputs and compiled heap/stack logging are not evidence of on-device execution. The default communication host does not use that fixture as its production protocol.

## Historical Task 11C host checks and stopping point

Build PC targets using the existing UCRT64/Qt kit outside the IDF environment, then run ctest --test-dir for headless/GUI builds. transport_tests uses loopback ephemeral ports and actual shared decisions. Standalone server/peer commands are in the protocol document. No RunCoordinator or virtual clock integration is performed.

At the Task 11C handoff only offline build and host-loopback evidence were available. The later [physical closure](../docs/TASK11E_CLOSURE.md) and [post-assignment trace results](../docs/ESP32_LIVE_TRACE.md) record deployment, wireless service, memory readings and timing boundaries.

## Task 10E.6 compile-only execution check

From the repository root with ESP-IDF v5.5.6 activated as above, use a fresh ignored directory:

```powershell
$b = Join-Path (Get-Location) 'build/e6-check'
idf.py -C esp32 -B "$b" -D IDF_TARGET=esp32s3 -D "SDKCONFIG=$b/sdkconfig" reconfigure
cmake --build "$b" --target execution_readiness
xtensa-esp32s3-elf-size "$b/esp-idf/main/libexecution_readiness.a"
```

The [explicit target](main/CMakeLists.txt) compiles the existing controller,
[synthetic session v2](../docs/EXECUTION_SESSION.md) and frame codec together.
The static archive is excluded from the default build and application link.
It has no entry point, task, actuator binding, socket or output path. Physical
motion remains DENIED. The existing diagnostic, communication and component
diagnostics modes retain their original sources. No mode is selected by this check.

### Offline evidence

ESP32-S3 GCC, C++17, -Og, C++ exceptions enabled. The focused build passed
(three objects and one archive). Host tests passed 39 controller cases and
eight session groups. Neither a firmware link nor device execution was tested.

| Object | GNU size text (bytes) | Largest reported individual stack frame (bytes) |
| --- | ---: | ---: |
| Physical controller | 5,718 | 176 (Controller::observe) |
| Execution session | 12,854 | 400 (decode) |
| Shared framing | 3,170 | 256 (FrameDecoder::feed) |

Object totals are 21,742 text bytes and zero data/BSS before linking. Shared
framing already exists in allocation_transport. This sum cannot predict incremental
Flash use. The compiler's .su files exclude nested calls, library peaks and task overhead.
Class dumps report 440 bytes per Controller and 2,352 per Session, including eight
240-byte outcomes (1,920 bytes). A landing is 16 bytes. Budget separately for
vector capacity, strings, decoding temporaries, allocator overhead and queues.
No heap, stack headroom, latency or safety margin was measured here.

### Integration blockers

- Keep one operation and one status query outstanding, eight retained outcomes
  without eviction, four evidence slots per outcome and 384 bytes per frame.
  Reject excess work. Bound input buffering before decoding and handle allocation
  failures. Prove reconciliation and history capacity over a representative run.
- A future link must reuse the existing frame implementation once and resolve
  validUtf8Text from allocation_core. Do not link this probe archive into the app.
  Keep execution framing, authentication, session and traffic budgets separate
  from EX3 allocation. A sequence and CRC do not authenticate a controller.
- Keep local inhibition, watchdog and sensor deadlines independent of blocking
  Wi-Fi, allocator and logging work. Use bounded handoffs and measure jitter,
  heap and stack under combined load before choosing priorities or placement.
  The configured 12,288-byte main stack and [historical 480-byte minimum
  headroom](../docs/TASK11E_CLOSURE.md) do not establish combined capacity.
- No controller-to-session runtime bridge, verified physical profile, sensor
  evidence, clock mapping or real transport is provided. Deployment and timing
  remain provisional. OD7, OD9, OD10 and Tasks 10E/10F remain open.

## Task 10E.7 inhibited adapters

In an activated ESP-IDF v5.5.6 environment, from the repository root:

```powershell
$b = Join-Path (Get-Location) 'build/e7-idf'
idf.py -C esp32 -B "$b" -D IDF_TARGET=esp32s3 -D "SDKCONFIG=$b/sdkconfig" -D SMART_ELEVATOR_CHECK_ADAPTERS=ON reconfigure
cmake --build "$b" --target execution_readiness
xtensa-esp32s3-elf-size -t "$b/esp-idf/main/libexecution_readiness.a"
```

The opt-in archive compiles the [adapter](main/inhibited_adapter.cpp) and the existing
native drivers alongside the 10E.6 sources. It is excluded from the application.
The [inhibited inventory](main/diagnostics/inventory.cmake) retains stepper GPIO 5-8,
SG90 GPIO 4 and LCD address 0x27 on GPIO 17/18. No firmware mode, app entry point,
network path, pin mapping or diagnostic command changes.

- The driver owner can capture existing stepper, servo and LCD software status.
  Timestamp before capture. Stepper status may wait for a mutex, so keep this
  work outside control execution and serialize reads with the driver owner.
  The controller consumes one supplied status snapshot and one event at a time.
  No driver locks, queues, dynamic allocation or peripheral calls occur in process.
  Supply the existing bounded configuration at startup. Profile landings use
  separate vector storage.
- Only independent controller observations carry sensor evidence. Missing inputs
  stay missing. Completed steps, released PWM and display readiness prove nothing
  about position, door state or retention. No qualified physical sensor backend
  is available. Never substitute test observations. Preserve original acquisition
  and heartbeat times. Driver freshness uses the supplied profile window.
- Missing or expired inputs, busy or failed drivers and denied commands inhibit
  execution. The existing controller checks sample quality and owns fault state.
  The [decision](main/inhibited_adapter.hpp) carries the controller transition,
  block reason and proposed LCD text. No command is forwarded, including enable,
  motor, door or LCD output. A stop request is not evidence of a physical stop.
  This isolated adapter cannot stop an independently driven device.
  Physical motion remains DENIED.

### Focused offline verification

Windows CTest passed inhibited_adapter_tests (zero spy I/O calls) and
physical_controller_tests (39 cases). The ESP32-S3 archive compiled with
C++17. GCC reported an SDK header warning for the include_next extension.
GNU size totals before linking: 30,075 text, 16 data, 808 BSS bytes.
The adapter object file contributes 1,254 text and 60 BSS bytes. Class dumps
report 456 bytes per controller-owning adapter, 24 per driver status and 112
per decision. The compiler reports 64 bytes for process and 160 for its inhibition lambda, excluding callees.

No runtime memory, stack margin, latency or device measurements were taken.
Independent sensor acquisition, electrical inhibition, emergency protection,
scheduling, bounded handoff, fault recovery and combined-load verification
remain pending. Tasks 10E/10F and OD7/OD9/OD10 remain open.

## Task 10E.8 readiness metrics

Repeat the 10E.7 archive build in a fresh ignored directory, adding
`-D SMART_ELEVATOR_CHECK_METRICS=ON` before `reconfigure` with the adapter option
still enabled. Only execution_readiness includes the [monitor](main/readiness_metrics.hpp).
No app links it. It starts no tasks, captures no payloads and creates no queues.

Use one monitor per owner task. Read its counters only at a synchronized boundary.
The [wrappers](main/readiness_metrics.cpp) time inhibited adapter processing and
session frame processing with esp_timer_get_time. Last and maximum elapsed
microseconds include preemption and timer overhead. Model timestamps remain
independent. Report expected release in the same microsecond clock to woke at
task entry. Early wake counts zero lateness. Invalid timing increments clockErrors.
No deadline or scheduling policy is selected.

Count attempted frame bytes, duplicate frames, protocol errors, busy and full
refusals, adapter blocks and controller trips. Counts saturate. Operation and
query occupancy reflect the last apply. History usage and peak refer to eight
retained records. observeQueue accepts actual depth and capacity from one future
queue owner. Full samples count observations, not drops. No queue is wired today.

Call sampleResources outside critical paths. Internal 8-bit heap free bytes,
minimum free bytes, largest free block and calling task stack high-water bytes
remain absent until sampled. Sampling may scan heap and stack. Physical execution
is required to measure these values, scheduling latency, processing times,
contention and workload peaks. No timing or memory margin is established.

### Offline evidence

ESP-IDF 5.5.6 ESP32-S3 C++17 archive passed. GNU size reports 896 additional
text bytes and zero additional data/BSS. Total text/data/BSS: 30,971/16/808 bytes
before linking. The compiler reports 160 bytes per monitor and up to 48 bytes
per wrapper frame, excluding callees. The SDK include_next warning persists.
The deterministic host test passed with a scripted clock and synthetic queue
samples, including status preservation, duplicate and failure counts, saturation
of admission capacity and clock regression. No device or network was used.

## Task 10E.9 execution channel

Add `-D SMART_ELEVATOR_CHECK_CHANNEL=ON` to the 10E.8 configuration with both
metrics and adapters enabled. Build only execution_readiness. No firmware mode
links this [channel](main/execution_channel.hpp). Keep a separate stream per
execution endpoint, never multiplexed with allocation. Only framing is shared.
[Protocol v2](../docs/EXECUTION_SESSION.md) validates both directions, including
binding, ACK order, evidence correlation and the eight-record history.

One communication owner calls receive with a borrowed byte view, retaining the
suffix for another turn. Each call handles at most one frame (384 bytes including
the prefix). The fixed buffer rejects invalid lengths before payload allocation.
The existing codec still uses transient heap. No blocking I/O, task, actuator or
controller callback runs here. Monitor counters cover frames passed to Session,
excluding partial input and invalid lengths. Outbound validation precedes
delivery and does not prove receipt. Disconnect on EOF or failed delivery.

Poll even during silence using the same monotonic fixture clock as send and
receive. Only applied inbound frames refresh the receive timeout. Link traffic
cannot extend active command expiry. Late polls, clock regression, invalid
frames and disconnects close the stream and retain unfinished records in RAM.
Explicit restart with a valid new binding permits inhibited inspection only.
No replay, automatic recovery, authentication or persistent restart storage.

The [host harness](../tests/execution_channel_tests.cpp) passed alongside the
session suite. It scripts PC and peer traffic, fragmented and joined frames,
ACKs, duplicate suppression, transfer and closure, invalid input, faults,
timeouts and interrupted work. ESP-IDF 5.5.6 compiled the ESP32-S3 static
archive. Live TCP, scheduling guarantees, runtime memory and physical behavior
remain untested. Fixture timeouts are not physical limits. Motion remains DENIED.

## Task 10E.10A integrated bench

The [bench project](bench/CMakeLists.txt) builds a separate application. Earlier
compile-only checks remain independent. From the repository root with ESP-IDF
5.5.6 activated, use a fresh ignored build directory. No device is needed.

```powershell
$b = Join-Path $PWD 'build/e10a-idf'
python "$env:IDF_PATH/tools/idf.py" -C esp32/bench -B $b -D IDF_TARGET=esp32s3 -D "SDKCONFIG=$b/sdkconfig" build
```

The [workload](bench/main/workload.cpp) runs once per boot. The real allocator
must select A for Fixture1 before the synthetic PC can request a pickup from
peer 1 (fixture A). Five in-memory v2 frames carry hello, ready, submit,
receipt and rejection. Receipt does not imply acceptance. Missing driver data
trips the inhibited controller. The visit is denied, and no passenger service
or physical position is inferred. There is no native driver capture, output
sink, network, command retry or automatic recovery.

The [entry point](bench/main/main.cpp) uses only the existing FreeRTOS main
task. Six releases at 20 ms spacing allow one allocation or frame exchange
and one controller call per turn. Missing the next release ends the exercise
without catch-up. The 250 ms receive timeout and 500 ms command expiry are
fixture bounds. They do not guarantee deadlines. UART0 reporting at 115200
starts after processing ends. No serial read or print competes with the loop.

| Read-only command | Report |
| --- | --- |
| HELP | Available commands |
| SESSION | Synthetic run, allocation, operation, history and permanent denial |
| FAULTS | Run failure, missing driver, denied visit, trips and communication errors |
| METRICS | Internal heap and main stack bytes, peak controller and session call times, wake lateness in microseconds, PC frame count and bytes |

Send uppercase lines of at most 16 printable ASCII characters. Other commands
cannot change state. Resource samples include console overhead. The wake metric
uses a tick-based schedule relative to the start, not an exact interrupt timestamp.
No allocator-only timing or live communication latency is measured.

The focused host targets execution_bench_tests and inhibited_adapter_tests passed.
They cover the scripted exchange, terminal timeout, report selection and inhibition.
See [10E.10B](#task-10e10b-hardware-smoke-test) for the subsequent device measurements.

### Linked build evidence

The ESP32-S3 build produced a 20,464-byte bootloader, 3,072-byte partition
table and 266,448-byte execution_bench.bin. The 1,536,000-byte application
partition has 1,269,552 bytes free. The generated defaults use 8 MB DIO at
80 MHz. These are build settings, not a check of an installed partition table.

The link map reports 11,696 bytes of data and 9,624 bytes of BSS. Shared
instruction/data RAM usage including code is 67,571 bytes, plus 16,384 bytes
of dedicated instruction RAM. Configured stack sizes in bytes are main 12,288,
idle 1,536 per core, FreeRTOS timer 2,048 and ESP timer 3,584. No additional
bench task is created. Static figures do not establish free heap, actual stack
headroom, real-time performance or safety. The build itself was offline.

## Task 10E.10B hardware smoke test

**Complete for one isolated run.** The USB-only ESP32-S3 revision 0.2 ran
execution_bench under ESP-IDF v5.5.6 with all external components disconnected.
The firmware executed the real allocation engine and inhibited controller on
the board. Both protocol endpoints ran there in memory with synthetic inputs.

### Deployment verification

The installed bootloader and partition layout matched the earlier SG90 readback.
A new 16 MiB backup verified against flash before writing. Both original Arduino
backups remained intact and private. Only application sectors 0x10000 through
0x51FFF were written. Readback of the 266,448-byte application matched SHA-256
`7e597e114339c1977bdaa3be323384ab5daaaf9ae5d2ba5b7be9d6733121320e`.
The first 64 KiB (including bootloader, partition table, NVS and PHY) and the
bytes after the image through 0x5FFFF matched the backup, including the final
3,888 bytes of the last written sector.

Boot reported POWERON and loaded the factory application at 0x10000. The expected
warning identified 16 MiB of flash and an 8 MiB image header. The firmware used
the header size. No unexpected reset, watchdog event or brownout was observed
during this check.

### Measured results

| Board measurement | Observed value |
|---|---:|
| Free internal heap | 366,224 bytes |
| Minimum free internal heap | 366,208 bytes |
| Largest free internal block | 303,104 bytes |
| Main task minimum free stack | 9,424 bytes |
| Maximum inhibited controller processing | 46 us |
| Maximum session processing, synthetic PC endpoint | 528 us |
| Maximum session processing, synthetic peer | 361 us |
| Maximum observed wake lateness | 14 us |

UART0 at 115200 responded to HELP, SESSION, FAULTS and METRICS. The six-cycle
script finished with Fixture1 assigned to A. Five frames totaling 302 bytes
carried the exchange. The visit was acknowledged as received and then rejected,
using one of eight history entries. Missing driver and denied command flags
were both set. Six blocks and six controller trips were expected. The run
failure flag, session errors and clock errors were all zero.

The board remained in the read-only console with sensors UNKNOWN and motion
DENIED. COM7 was released. No physical service or electrical output measurement
was performed. These timings exclude any live network exchange and do not
measure allocator-only computation. One short run establishes neither sustained
stability nor live communication readiness or integrated hardware qualification.
Tasks 10E/10F and OD7/OD9/OD10 remain open.

## Task 10F.1 execution TCP bench

This separate [ESP-IDF project](execution/CMakeLists.txt) uses the EX3 station
startup and TCP client with a dedicated execution stream. It has no allocator
endpoint, diagnostic menu or native actuator drivers. Allocation still uses
its original listener and protocol. Never share connections or bind both servers
to the same address and port.

### Offline preparation

From the repository root in an activated ESP-IDF 5.5.6 shell, use a fresh ignored
directory. The default build has empty Wi-Fi settings and refuses to start
networking. Do not provision or deploy it without separate approval.

```powershell
$b = Join-Path $PWD 'build/f1-idf'
python "$env:IDF_PATH/tools/idf.py" -C esp32/execution -B $b -D IDF_TARGET=esp32s3 -D "SDKCONFIG=$b/sdkconfig" build
```

On the PC build execution_bench_server and execution_tcp_tests with BUILD_TESTING=ON.
The test opens its own ephemeral loopback listener. The standalone server defaults
to 127.0.0.1:3334 and session 1. It accepts one connection within 60 seconds.
For a later authorized private bench only, use
`execution_bench_server PORT SESSION --bind-private RFC1918_IPV4`.
Select an unused execution port, an explicit PC interface and a fresh positive
session token up to 2147483647. Match BENCH_PC, BENCH_PORT and BENCH_SESSION in
private build-local settings. Keep BENCH_SSID, BENCH_PASSWORD and any provisioned
image private. CRC and binding checks provide no authentication or encryption.

### What a successful exchange means

The [PC visit port](../src/tcp_visit.cpp) implements only the command part of
the hybrid execution boundary. It cannot provide observations, schedule a
simulated car or generate service evidence. The simulator and GUI still use
their existing providers. A separate bench process owns blocking socket waits.

1. The PC sends HELLO and checks READY for the pre-agreed synthetic binding.
   Run, boot, car, profile and tag are fixture tokens of 1, not hardware identity.
2. Submit a single floor-zero pickup. RECEIVED is a receipt only.
3. The ESP32 network task hands off one visit to a dedicated 6144-byte controller
   task. It invokes the inhibited adapter without sensors and posts a denial
   through a one-slot queue without waiting. The network owner waits up to 500 ms.
   If the decision is unavailable, close without claiming a confirmed denial.
4. After REJECTED, query the original command and require matching rejected STATUS.
   Server success confirms rejection only. No accepted work, motion or passenger
   completion is possible. The peer sends status once and closes.

The [stream](execution/main/execution_tcp.cpp) uses the existing v2 channel,
384-byte framed limit and eight-record session bound. Each expected message
has a five-second budget and bounded read turns. Exact duplicates are ignored
without re-dispatch. Local elapsed clocks and a 15-second visit expiry are
bench conventions, not synchronized physical timing. Corruption, mismatches,
timeouts and disconnects terminate the exchange. In-memory inspection can
explicitly bind a newer session after disconnect but stays inhibited. There is
no wire recovery, automatic retry, replay, fallback or durable restart ledger.

### Verification scope

The [TCP tests](../tests/execution_tcp_tests.cpp) use real loopback sockets
and the same peer exchange as the firmware with an inline host denial callback.
They cover receipt, correlated rejection and query, duplicate suppression,
disconnect, inconsistent status, wrong binding, oversize and foreign frames,
silence and inhibited inspection. The execution channel, hybrid execution and
EX3 transport suites also passed.

The ESP-IDF 5.5.6 build produced an unprovisioned 811,872-byte execution image
with 724,128 bytes free in the configured partition. These are offline sizes.
No board, Wi-Fi, FreeRTOS task handoff or physical output was exercised.
The earlier smoke measurements belong to a different firmware. Sustained
synthetic testing is deferred to final integrated validation. Tasks 10E/10F
and OD7/OD9/OD10 remain open. Physical motion remains DENIED.
