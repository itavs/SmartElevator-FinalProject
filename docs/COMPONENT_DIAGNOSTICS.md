# Component Diagnostics (Task 10C.1)

**Tasks 10C.1 and 10D.1 approved and complete for the isolated console.** The [10C.2 LCD extension](LCD1602_DIAGNOSTICS.md) is approved and complete. See the [isolated 10D.2 LCD observations](LCD1602_DIAGNOSTICS.md#physical-results). READY means the parser can accept input. It grants no authority to move, energize outputs, allocate passengers or declare a device safe.

## Build selection

Use the [existing Windows ESP-IDF environment](../esp32/README.md#reproduce-the-windows-firmware-build). Each build has its own ignored sdkconfig. The [mode switches](../esp32/main/Kconfig.projbuild) select the [entry point](../esp32/main/CMakeLists.txt).

| Allocation diagnostic | Component Diagnostics | Application |
|---|---|---|
| Off | Off | Original Wi-Fi/TCP communication host (default) |
| On | Off | Original allocation and exact replay fixture |
| Off | On | Isolated UART0 terminal |
| On | On | Configuration error |

From the repository root in PowerShell, use a fresh directory for each value of `$mode`. Check every exit code. Do not reuse provisioned settings.

```powershell
$env:IDF_PATH = "$HOME\esp\esp-idf-v5.5.6"
$env:IDF_TOOLS_PATH = "$HOME\esp\tools-v5.5.6"
$env:Path = "$env:IDF_TOOLS_PATH\python_env\idf5.5_py3.12_env\Scripts;$env:Path"
. "$env:IDF_PATH\export.ps1"
$env:IDF_COMPONENT_MANAGER = '0'
$idf = "$env:IDF_PATH\tools\idf.py"
python $idf --version
$mode = 'component'  # alternatives: comm, diag
$b = Join-Path (Get-Location) "build/c1-$mode"
New-Item -ItemType Directory -Path $b -ErrorAction Stop | Out-Null
switch ($mode) {
    'comm' {}
    'diag' { Set-Content "$b/sdkconfig" 'CONFIG_SMART_ELEVATOR_DIAGNOSTIC=y' -Encoding ascii }
    'component' { Set-Content "$b/sdkconfig" 'CONFIG_SMART_ELEVATOR_COMPONENT_DIAGNOSTICS=y' -Encoding ascii }
    default { throw 'Unknown mode' }
}
python $idf -C esp32 -B $b -D IDF_TARGET=esp32s3 -D "SDKCONFIG=$b/sdkconfig" build
if ($LASTEXITCODE) { throw 'Build failed' }
python $idf -C esp32 -B $b size
```

For 10C.2 replace the c1- directory prefix with c2- in builds. Never use the earlier image to test LCD commands.

The [defaults](../esp32/sdkconfig.defaults) retain the 8 MiB image configuration, large single factory slot and 12,288-byte main stack. PSRAM is disabled. A configured size does not identify a physical module.

## Console and evidence

- [UART input](../esp32/main/diagnostics/terminal.cpp) runs on the FreeRTOS main task using the existing UART0 pins and 115200 8N1. The native [UART driver](https://docs.espressif.com/projects/esp-idf/en/v5.5.6/esp32s3/api-reference/peripherals/uart.html) buffers RX, and stdout sends replies. The USB Serial/JTAG secondary console mirrors output only. Use the board's USB-to-UART bridge for bidirectional testing. Windows assigns its COM number.
- [Portable parser and dispatch](../esp32/main/diagnostics/commands.cpp) use an 80-byte line buffer, a bounded formatter, an output callback and a [snapshot interface](../esp32/main/diagnostics/commands.hpp). ASCII commands ignore case, extra spaces and tabs. CR, LF and CRLF terminate lines. Blank lines are silent. Unknown commands and invalid arguments have distinct errors. Invalid bytes or an 81st byte invalidate the entire line through the next delimiter.
- [SDK observations](../esp32/main/diagnostics/system_info.cpp) use the application descriptor, chip and flash queries, heap capabilities, FreeRTOS and the system timer. Failed size queries report unknown. Internal heap statistics cover byte-addressable internal memory. The minimum is the SDK aggregate of region minima. The stack watermark is the smallest remaining task stack observed so far.
- [Build-time inventory](../esp32/main/diagnostics/inventory.cmake) projects labels and pin reservations from the [inhibited template](../config/esp32_hardware.template.json). It does not load an operational profile. The template's component mode flag remains false. Only the dedicated build selects this terminal. The owner confirmed possession of the **5161AS seven-segment display**. Its static label records availability only. Wiring, pin mapping, resistor configuration and physical operation remain unverified. The driver is absent and the menu remains disabled. The HX711 and load cell remain unavailable. All pin reservations are retained. Missing devices cannot satisfy operational safety checks.
- COMPONENTS reports operator bench history for the LCD, stepper and servo separately from driver presence, initialization, faults and enablement. The build records those historical checks as static labels. It does not detect attached devices or qualify the current wiring. An unimplemented driver is distinct from unavailable hardware. The VL53L0X remains temporarily unavailable. The [SG90 driver](SG90_DIAGNOSTICS.md) is present in the new component build. The operator confirmed movement. The inventory cannot establish current attachment, electrical waveform, shaft angle or door position. SERVO INIT prepares the timer only. A separate position command is required to connect PWM.
- The inherited SDK build graph still compiles shared dependencies. The component entry point starts no network, allocator, simulator, controller, motor, servo, display or sensor. At startup it neither configures nor writes external device pins. Only an explicit LCD PROBE or LCD INIT can start I2C in 10C.2. This source property does not establish electrical levels during reset or prove hardware isolation.

| Input | Expected reply |
|---|---|
| HELP | Original system commands, the [LCD group](LCD1602_DIAGNOSTICS.md#console) and the [stepper group](HARDWARE_CONTROL.md#operator-reference) in 10C.6 |
| VERSION | Build version and ESP-IDF version |
| SYSTEM STATUS | COMPONENT_DIAGNOSTICS, ESP32-S3, elevator actuators DISABLED, motion DENIED, READY |
| SYSTEM INFO | Model, revision, cores, configured CPU clock, configured and detected flash, PSRAM status and interface |
| MEMORY | Internal free, minimum and largest block plus task stack watermark in bytes |
| UPTIME | Microseconds since timer startup |
| COMPONENTS | Board and external inventory with evidence status |
| GPIO MAP | [Reservations](ESP32_GPIO_MAP.md) only, including conditional and unavailable devices |
| PING | PONG |

Use one command at a time and wait for the reply. This is an interactive console with no local character echo, editing or flow control. UART cannot reliably detect a cable removal. A reported input fault or 30 seconds of inactivity mid-line invalidates the fragment. On reconnect send a blank line then PING. A short unplug can preserve a partial line or reset the board. No command has actuator authority.

## Offline review evidence for 10C.1

[Portable host tests](../tests/component_diagnostics_tests.cpp) inject synthetic SDK values and capture lines without an ESP32. Run `ctest --test-dir <host-build> -R component_diagnostics_tests --output-on-failure` or the test binary for its own counts. The suite passed 19 cases with 70 assertions in both host builds. A dual-diagnostic configuration was rejected during configuration.

| ESP-IDF v5.5.6 build | Application bytes (padded) | Static DIRAM bytes | Factory slot bytes left |
|---|---:|---:|---:|
| Communication | 1,304,720 | 118,719 | 231,280 |
| Allocation diagnostic | 235,232 | 56,739 | 1,300,768 |
| Component Diagnostics | 237,056 | 61,203 | 1,298,944 |

The communication binary was 16 bytes smaller than the Task 10A preview-disabled reference with unchanged static DIRAM. The allocation fixture matched the size and static DIRAM of an isolated build from the published 10B tree. This comparison does not establish binary identity. All three builds used identical partition tables and a 20,464-byte bootloader. Link inspection found the allocator in both inherited modes, Wi-Fi startup in communication and the UART terminal in Component Diagnostics. The terminal ELF contained neither the allocation entry point nor Wi-Fi initialization. SDK header extension warnings remain. These are offline results only. No runtime heap, stack margin, serial reliability or physical output state was measured.

## Physical results

The isolated ESP32-S3 revision 0.2 ran the 10C.1 build on ESP-IDF v5.5.6 with two cores at 160 MHz. External components were disconnected. After two matching full backups, the bootloader, partition table and application were written at 0x0, 0x8000 and 0x10000. All three readbacks matched byte for byte. Original NVS and OTA bytes were unchanged before first boot, although the new layout reassigns part of that space. This deployment replaced an OTA layout. The application-only procedure below applies only to a matching layout.

UART0 at 115200 8N1 returned all nine replies in the table above. SYSTEM STATUS showed outputs disabled and motion denied. GPIO MAP listed 23 reservations. COMPONENTS reported the unavailable devices and a static pending verification label, which is not an automatic assessment. The 36 PONG replies included repeated and lowercase requests. Empty input was silent. Unknown commands, invalid arguments and a 108-byte line were rejected. The terminal recovered after a 30-second partial-line timeout and after closing and reopening the host port. Uptime increased from 17.665274 to 82.681247 seconds. No unexpected reset, watchdog, brownout or Wi-Fi startup was observed.

Six MEMORY samples each reported 370,776 bytes free and minimum internal heap, a 311,296-byte largest block and 10,524 bytes of terminal task stack headroom. The flash warning reflected 16 MiB detected versus 8 MiB configured. The device tool identified 8 MiB PSRAM, disabled in the application. No electrical pin measurement, external device test, endurance qualification or combined workload is implied. Raw logs and recovery data remain private.

The offline regression rerun passed 29/29 headless and 33/33 Qt entries. A first headless loopback timeout during concurrent builds did not recur in the isolated suite.

## Supervised verification checklist for the original 10C.1 image

**Future owner approval required for hardware access and separately for writing a specific image.** Keep the board isolated from powered peripherals, loads and motor supplies. Do not change security settings, erase storage or provision networking.

1. After authorization, identify the USB-to-UART bridge by comparing the list before and after connecting the isolated board. Confirm the matching CH343 and the intended board. Stop on ambiguity or a busy port. Close other terminals.
2. In the activated environment, select the reviewed component directory. Compare the hash against the approved binary. Verify the security state, restorable backup, original firmware recovery image, existing compatible bootloader and identical partition layout before any write. An incompatible or unknown layout blocks application-only deployment.
3. Inspect the arguments below. Require the intended component mode only, DIO 80 MHz, 8 MB image and exactly one application at 0x10000. Use the reviewed artifact without rebuilding.

```powershell
Get-CimInstance Win32_SerialPort | Select-Object DeviceID, Name
$port = Read-Host 'Verified COM port'
$b = (Resolve-Path .\build\c1-component).Path
Select-String '^CONFIG_SMART_ELEVATOR_(COMPONENT_DIAGNOSTICS|DIAGNOSTIC)=' "$b/sdkconfig"
Get-FileHash "$b/smart_elevator_allocation.bin" -Algorithm SHA256
Get-Content "$b/flash_app_args"
```

4. Only after separate flash authorization and all checks, use the following application-only command. Stop immediately on failure. Monitoring can reset the board. Exit with Ctrl+].

```powershell
Push-Location $b
try {
    python -m esptool --chip esp32s3 --port $port --baud 115200 write_flash '@flash_app_args'
    if ($LASTEXITCODE) { throw 'Stop: application write failed' }
} finally { Pop-Location }
python $idf -C esp32 -B $b -p $port monitor
```

5. Require the ready banner, stable boot and PONG. Exercise every table row, repeated MEMORY and increasing UPTIME. Verify reservations, unavailable entries and inhibited outputs. Record startup, firmware hash, command replies and any resets privately. No Wi-Fi or simulator should be needed.
6. Test blank input, mixed case, invalid arguments, unsupported motion text, an overlong line beginning with PING, stale partial input and reconnection. Require recovery without executing a truncated command. If garbled, verify bridge, baud, terminal line ending and exclusive access. If a different application starts, stop and check the selected artifact. Never use an automatic full flash as a fallback.

## Stepper functional closure

Tasks 10C.6 and 10D.6 are functionally complete for unloaded bench diagnostics. See the [isolated board evidence](HARDWARE_CONTROL.md#bench-verification), [operator-confirmed motor results](STEPPER_DIAGNOSTICS.md#operator-confirmed-continuous-operation) and [LCD regression](LCD1602_DIAGNOSTICS.md#hardware-control-center-regression). Electrical and mechanical qualification remain open. Elevator motion is denied.

See [isolated stepper diagnostics](STEPPER_DIAGNOSTICS.md) for bounded commands and earlier hardware observations. The [control center](HARDWARE_CONTROL.md) adds continuous commands and local lease enforcement in the new build only. The new component build includes both STEPPER and SERVO in HELP. Use SERVO STATUS for the PWM command state. SYSTEM STATUS reports the disabled elevator path. Use STEPPER STATUS for the independent bench output state. The VL53L0X is temporarily unavailable during soldering. Keep its I2C0 reservation at 0x29 on GPIO 17 and 18. The owner selected 10C.6 ahead of the deferred sensor work. The numbering below identifies gates, not permission to operate the hardware.

## Incremental gates

Each step requires separate implementation approval and its own supervised Task 10D evidence under the [electrical plan](ELECTRICAL_INTEGRATION.md) and [acceptance criteria](HARDWARE_CONFIGURATION.md). Stop on missing safeguards. Require owner confirmation and individual passes before each combined powered test.

| Task | Implementation | Corresponding 10D evidence |
|---|---|---|
| 10C.1 | Isolated diagnostics | Startup, command checklist, recovery, inhibition |
| 10C.2 | [LCD1602](LCD1602_DIAGNOSTICS.md) | Known text, clear and missing display |
| 10C.3 | VL53L0X (temporarily unavailable, soldering) | Deferred with 10D.3. Reference distances, invalid readings and timeout |
| 10C.4 | Shared LCD and ranging (deferred) | Both individual passes first, independent intervals, bus fault isolation |
| 10C.5 | [SG90 diagnostics functionally complete](SG90_DIAGNOSTICS.md) | 10D.5 functionally complete for isolated board checks and operator-confirmed movement. Calibration deferred to assembly |
| 10C.6 | [28BYJ-48 and ULN2003](STEPPER_DIAGNOSTICS.md) | 10D.6 complete for unloaded functional checks only |
| 10C.7 | Available status LEDs | Individual polarity, indication and off state |
| 10C.8 | Other confirmed devices | Separate input, disconnect and failure tests per device |

Defer unavailable parts. No fabricated measurement, combined operation, Wi-Fi integration or mechanical demonstration is inferred from a software pass. Future adapters must preserve independent timing and keep diagnostic commands outside allocation and production authority.
