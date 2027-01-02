# SmartElevator-FinalProject

The goal is to demonstrate one dispatch system serving two simulated cars on the PC and one miniature physical car connected to an ESP32-S3. The mock regression fixture retains four floors. The existing [three-floor model](docs/HARDWARE_BASELINE.md#task-10g-preliminary-mechanical-baseline) has 400 mm nominal travel. The headless hybrid demonstration combines two virtual cars with a controller running on synthetic hardware. Integrated physical operation remains unverified and motion is DENIED.

**Tasks 1 through 9 are complete.** The owner approved the [requirements and acceptance criteria](docs/SRS.md) and the [flexible hybrid architecture](docs/HYBRID_HLD.md). The [Task 4 execution interfaces and configuration](docs/HYBRID_INTERFACES.md) are approved as a flexible specification foundation. [Task 5](docs/PHYSICAL_CONTROLLER.md) is approved and complete for the hardware-independent controller. [Task 6](docs/MOCK_HARDWARE.md) is approved and complete for mock hardware and deterministic single-car scenarios. [Task 7](docs/HYBRID_INTEGRATION.md) is approved and complete for headless hybrid mock execution. [Task 8](docs/HYBRID_GUI.md) is approved and complete for the hybrid mock GUI. Task 9 is complete for [software verification](docs/SOFTWARE_VERIFICATION.md). The [physical readiness assessment](docs/PHYSICAL_READINESS.md) records the outstanding hardware gates. Further hardware operation requires separate approval. This independent continuation preserves [SmartElevator-Ex3 at 19efa0e](https://github.com/itavs/SmartElevator-Ex3/tree/19efa0ee68dfa2718145d53a2ee9f0070f0beb7b) and its history. See the [final-project roadmap](ROADMAP.md) and [project scope](docs/PROJECT_SCOPE.md) for milestones, evidence requirements and open decisions.

## Task 10A hardware review

Task 10A is approved and complete. The [hardware baseline](docs/HARDWARE_BASELINE.md) preserves the reference connections and distinguishes candidate components from qualified hardware. The [native ESP-IDF review](docs/TASK10A_NATIVE_ESP_IDF_REVIEW.md) records isolated compile results. The [requirements impact assessment](docs/HARDWARE_REQUIREMENTS_IMPACT.md) and [pre-mechanical integration plan](docs/PRE_MECHANICAL_INTEGRATION_PLAN.md) define remaining gates.

ESP-IDF v5.5.6 with C++17 and FreeRTOS remains the only firmware platform. The Arduino prototypes serve as references only. Production elevator actuation and mechanical integration remain outside component diagnostics. Task 10B is complete as a provisional planning baseline.

## Task 10B configuration planning

See the [hardware configuration and incremental diagnostic gates](docs/HARDWARE_CONFIGURATION.md), [conditional GPIO map](docs/ESP32_GPIO_MAP.md), [electrical integration plan](docs/ELECTRICAL_INTEGRATION.md) and [non-operational wiring template](config/esp32_hardware.template.json). The template is not a simulator input or an authorization to connect hardware. The owner has the 5161AS seven-segment display. Wiring, pin mapping, resistor configuration and physical operation remain unverified. The HX711 and load cell remain unavailable. All reservations remain in the template. Only individually verified participants may enter combined powered testing with explicit owner confirmation.

## Task 10C.1 component diagnostics

See the [offline build, terminal commands and supervised verification checklist](docs/COMPONENT_DIAGNOSTICS.md). The new UART0 mode is opt-in. Existing communication and allocation diagnostic modes retain their entry point. Tasks 10C.1 and 10D.1 are approved and complete for the isolated console. See the [physical results](docs/COMPONENT_DIAGNOSTICS.md#physical-results).

## Task 10C.2 LCD1602 diagnostics

The [isolated LCD1602 bench results](docs/LCD1602_DIAGNOSTICS.md#physical-results) are approved for the tested configuration. Only explicit LCD PROBE or LCD INIT can start I2C. The owner confirmed the displayed patterns. Electrical margins and shared operation remain unverified.

## Isolated stepper diagnostics

See the [Windows Hardware Control Center](docs/HARDWARE_CONTROL.md) for setup, menus and command examples. With the ESP-IDF Python environment active, run `python tools/hardware_control.py --port COM7 --baud 115200` from the repository root after approval. Tasks 10C.6 and 10D.6 are functionally complete for unloaded bench diagnostics. The operator confirmed [continuous stepper control and stopping on console loss](docs/STEPPER_DIAGNOSTICS.md#operator-confirmed-continuous-operation) and [all ten LCD checks](docs/LCD1602_DIAGNOSTICS.md#hardware-control-center-regression). Electrical and mechanical qualification remain open. Elevator motion is denied. Tasks 10C.5 and 10D.5 are functionally complete for [independent SG90 diagnostics](docs/SG90_DIAGNOSTICS.md#operator-confirmed-movement). The operator confirmed commands and physical movement through menu 2. Calibration is deferred to elevator assembly. Door position remains unknown. The VL53L0X is temporarily unavailable while its connections are soldered. Its implementation and physical verification are deferred with all reservations preserved.

## Available today

[Execution TCP bench](esp32/README.md#task-10f1-execution-tcp-bench) uses a separate
PC listener and an inhibited peer. Build with BUILD_TESTING=ON and run
`ctest --test-dir <build> -R "^execution_tcp_tests$" --output-on-failure`
for the loopback check. The existing simulator does not select this path.

[Isolated ESP32-S3 bench](esp32/README.md#task-10e10a-integrated-bench) builds a separate
offline image with a one-shot synthetic denial exercise and read-only UART reporting.
The [10E.10B hardware smoke test](esp32/README.md#task-10e10b-hardware-smoke-test)
completed six cycles on an isolated board. Physical motion remains DENIED.

[Execution channel](esp32/README.md#task-10e9-execution-channel) connects two synthetic endpoints in memory.
Build execution_channel_tests and execution_session_tests, then run
`ctest --test-dir <build> -R "^execution_(channel|session)_tests$" --output-on-failure`.

[Readiness metrics](esp32/README.md#task-10e8-readiness-metrics) are opt-in and compile-only on ESP32-S3.
The host check is `ctest --test-dir <build> -R "^readiness_metrics_tests$" --output-on-failure` after building the target.

[Inhibited hardware adapters](esp32/README.md#task-10e7-inhibited-adapters) are available for offline compilation and host tests only. Physical motion remains DENIED.

[ESP32 execution readiness](esp32/README.md#task-10e6-compile-only-execution-check) is an optional compile-only target.
It does not deploy the synthetic protocol or enable motion.

The [10E.4 synthetic adapter](docs/EXECUTION_SESSION.md#task-10e4-execution-evidence-and-recovery) exercises full hybrid journeys in process.
Run `ctest --test-dir <build> -R "^synthetic_execution_tests$" --output-on-failure` with tests enabled.
For [read-only session telemetry](docs/HYBRID_GUI.md#synthetic-session-telemetry), select
**Hybrid Mock**, then **Mock script > Session: normal** and **Start run**. The original scripts still run directly.

The [10E.2 execution session](docs/EXECUTION_SESSION.md) is a separate host-only protocol fixture.
Run `ctest --test-dir <build> -R execution_session_tests --output-on-failure` after building with tests enabled.
It requires no network connection or hardware.

The [10E.1 execution boundary](docs/HYBRID_INTEGRATION.md#task-10e1-execution-boundary) uses MockCar directly or through the synthetic adapter. It does not connect to an ESP32 or authorize physical motion.

For a software-only fleet run, build `simulate_hybrid` and follow the [normal and emergency examples](docs/HYBRID_INTEGRATION.md#reproduce). No board or network is needed. In the Qt application choose **Hybrid Mock · Synthetic fleet** in the header for the [interactive demonstration](docs/HYBRID_GUI.md#run-on-windows). Standalone remains the default.

The inherited system runs with simulated cars and passengers. It supports generated and imported requests, local allocation and comparison, and remote ETD via loopback or a physical ESP32-S3. The board has performed real allocation over Wi-Fi. In those runs the PC simulated every car, including its motion and doors. The [EX3 results](docs/RESULTS_AND_CONCLUSION.md) summarize those measurements. The instructions below run this baseline independently of the planned model.

## Build and run on Windows

From a clone of this repository, use PowerShell at the repository root. Headless builds need a C++17 compiler, CMake 3.20 or later and a build tool. The commands below use Ninja and GCC. The JSON parser is vendored. For the optional GUI use CMake 3.22 or later and Qt 6 Widgets from the same compiler kit.

For a new Windows development machine, install MSYS2 following its setup instructions, then install the packages below in its **UCRT64** shell. The second command adds Qt. An existing compatible kit can run the PowerShell commands directly. [MSYS2 installation](https://www.msys2.org/) · [Verified Windows GUI kit and deployment notes](docs/GUI_USER_GUIDE.md)

```sh
pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja
pacman -S --needed mingw-w64-ucrt-x86_64-qt6-base
```

In PowerShell, adjust the prefix if MSYS2 is installed elsewhere. Use separate build directories for headless and GUI configurations.

```powershell
$env:Path = "C:/msys64/ucrt64/bin;$env:Path"
cmake -S . -B build/final-headless -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_COMPILER=g++
cmake --build build/final-headless
ctest --test-dir build/final-headless --output-on-failure

$config = 'examples/simulation-config.example.json'
.\build\final-headless\simulate.exe $config 20 30 70 both
```

The arguments after the JSON path specify original passenger count, generation horizon in seconds, passenger weight in kg and policy. `both` compares ETD and nearest-source on identical inputs. The console reports each policy's completions and total call-to-destination time. To inspect generated requests or export a completed run, use a fresh output path for each invocation. The simulator generates requests from the JSON and run settings. [Request generator](docs/REQUEST_GENERATOR.md) · [Export conditions and event meanings](docs/OUTPUT_CSV.md)

```powershell
.\build\final-headless\generate_requests.exe $config 20 30 build/requests.csv
.\build\final-headless\simulate.exe $config 20 30 70 etd --output build/output.csv
```

To run an existing class-format request list, replace the count and generation horizon with `--requests FILE`. The weight and policy still apply. Both policies in a comparison consume the same validated cohort. The [eight-passenger example](examples/requests.example.csv) works with the public building configuration.

```powershell
.\build\final-headless\simulate.exe $config --requests examples/requests.example.csv 70 both
```

In GUI scenario settings choose **Import requests from CSV**, browse to the file and check the validated count before starting. Automatic generation remains the default. [Input validation and supported precision](docs/REQUEST_GENERATOR.md#external-request-csv-input) · [GUI guide](docs/GUI_USER_GUIDE.md#inputs-and-controls)

## Run the GUI

```powershell
cmake -S . -B build/final-gui -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_COMPILER=g++ -DCMAKE_PREFIX_PATH=C:/msys64/ucrt64 -DSMART_ELEVATOR_BUILD_GUI=ON
cmake --build build/final-gui
ctest --test-dir build/final-gui --output-on-failure
.\build\final-gui\elevator_gui.exe
```

Keep **Compare both** selected and choose **Start run** for the local demonstration. The two views show elevator motion, doors, passenger progress and totals. Pause or step to inspect an event. Playback speed changes how fast a local run is displayed. Remote ETD operates at live 1×. [GUI controls and deployment](docs/GUI_USER_GUIDE.md)

## Run with a physical ESP32-S3

Use a board already provisioned with the communication firmware. The PC and board need the same trusted LAN, the PC's provisioned private IPv4 address and a matching TCP port. Start one listener. For the GUI select **Remote ETD (ESP32 LAN, live 1x)**, enter that address and port, and choose **Start listening**. For the CLI use the command below. After the listener announces readiness, press **EN/RESET** once. The board connects to the PC and returns allocation decisions. A broken connection fails the remote run. [Firmware build and private configuration](esp32/README.md) · [Physical demonstration and troubleshooting](docs/REMOTE_EXECUTION.md#physical-esp32-demonstration)

```powershell
$pcLan = Read-Host 'Private IPv4 of the PC configured on the board'
$port = Read-Host 'TCP port configured on the board'
.\build\final-headless\simulate_remote.exe examples/simulation-config.example.json 1 0 70 $port --bind-private $pcLan
```

For a physical run using the imported example, use `simulate_remote.exe $config --requests examples/requests.example.csv 70 $port --bind-private $pcLan` with the same listener and board startup sequence.

Physical LAN mode also offers a live allocation trace and saves a local HTML report for each traced run. It uses a trace-capable ESP32 application. The report separates device calculations from PC-observed round trips and passenger outcomes. [Live trace and reports](docs/ESP32_LIVE_TRACE.md)

## Assignment deliverables

The [final project audit](docs/FINAL_PROJECT_AUDIT.md), [requirements crosswalk](docs/REQUIREMENTS_TRACEABILITY.md) and [final test report](docs/FINAL_TEST_REPORT.md) connect the design to the delivered source, verified behavior and remaining limits.

The [roadmap](docs/ROADMAP.md) maps the official two-page assignment to the twelve tasks below in its original order. The comparison baseline, test counts and hardware measurements are project verification choices. The [requirements inventory](docs/REQUIREMENTS_DRAFT.md), [decisions](docs/DECISIONS.md) and [class contract status](docs/CONTRACT_STATUS.md) distinguish those choices from course requirements.

| Task | Deliverable | Where to inspect it |
|---|---|---|
| 1 | Project repository and history | [Repository](https://github.com/itavs/SmartElevator-Ex3) |
| 2 | Online objective and original passenger cohort | [Optimization problem](docs/OPTIMIZATION_PROBLEM.md) |
| 3 | PC and ESP32 responsibilities | [High-level design](docs/HLD.md) |
| 4 | Classes, public operations and ownership | [Low-level design](docs/LLD.md) |
| 5 | Allocation method and baseline | [Algorithm design](docs/ALLOCATION_METHOD.md) |
| 6 | Class-agreed JSON simulation parameters | [Parameter definitions](docs/SIMULATION_PARAMETERS.md) · [Public example](examples/simulation-config.example.json) |
| 7 | Timed origin/destination requests and generator | [Generator and reproducibility](docs/REQUEST_GENERATOR.md) |
| 8 | Building simulation, GUI and policy comparison | [Simulation verification](docs/TASK8_IMPLEMENTATION_PLAN.md) · [GUI guide](docs/GUI_USER_GUIDE.md) |
| 9 | Test strategy and execution evidence | [Strategy](docs/TEST_STRATEGY.md) · [Task 9 test inventory](docs/TEST_EXECUTION_REPORT.md) |
| 10 | Allocation and stop records within the approved complete-run export scope | [CSV limitations](docs/OUTPUT_CSV.md) · [Export verification](docs/TASK10_VERIFICATION.md) |
| 11 | Physical ESP32 allocation over Wi-Fi with the PC simulator | [Board results](docs/TASK11E_CLOSURE.md) · [Earlier GUI and CLI evidence](docs/TASK11_IMPLEMENTATION_PLAN.md#physical-validation) |
| 12 | Short account of results and limitations | [Results and conclusion](docs/RESULTS_AND_CONCLUSION.md) |

The official handout, original class contract, lecture notes, Wi-Fi credentials and raw hardware logs are private. The public guides use reproducible example inputs. [Reference handling](references/README.md) · [Project working conventions](AGENTS.md)
