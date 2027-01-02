# LCD1602 diagnostics (10C.2)

**Task 10D.2 isolated display checks passed within the scope below. Tasks 10C.2 and 10D.2 approved and complete for isolated diagnostics.** The published [10D.1 measurements](COMPONENT_DIAGNOSTICS.md#physical-results) apply to the earlier isolated console.

## Design and configuration

Use the [three-mode build instructions](COMPONENT_DIAGNOSTICS.md#build-selection) with fresh `build/c2-<mode>` directories. Only Component Diagnostics selects the LCD sources. The communication host and allocation diagnostic retain their original entry point. This console has no path to motion or allocation.

- The supplied Arduino example establishes I2C0 wiring, 100 kHz, 7-bit address 0x27 and two 16-character rows. Its library constructor hides the expander bit order and backlight polarity. The example's distance monitoring and automatic startup are outside this scope.
- [Build-time projection](../esp32/main/diagnostics/inventory.cmake) checks the bus settings in the [inhibited profile](../config/esp32_hardware.template.json). No profile is activated. The display responded at 0x27. Exact part markings and address strap wiring remain unverified.
- [I2cBus](../esp32/main/diagnostics/i2c_bus.hpp) lazily creates one controller, registers one token per address, and retains the bus until its last client detaches. Tokens must outlive registration. The single terminal task serializes calls. Future concurrent clients must serialize whole operations including registration and teardown. No second device is implemented.
- [Native transport](../esp32/main/diagnostics/idf_i2c.cpp) uses the [ESP-IDF 5.5.6 master API](https://docs.espressif.com/projects/esp-idf/en/v5.5.6/esp32s3/api-reference/peripherals/i2c.html). External pull-ups are required. Synchronous probe and transfers use a 50 ms SDK timeout per call and a 32-byte write bound. This is not a whole-command deadline. No scan or startup transaction occurs.
- [Backpack](../esp32/main/diagnostics/lcd1602.hpp) accepts a compile-time wiring choice at construction. The provisional default is P0 RS, P1 RW, P2 E, P3 backlight active high, P4 through P7 D4 through D7. Duplicate or out-of-range indices fail before bus access. Confirm against traces and the transistor circuit before INIT. If different, change the supplied mapping and retest the build before use.
- [LCD driver](../esp32/main/diagnostics/lcd1602.cpp) holds RW low. Each nibble is one three-byte transfer with enable low, high and low at constant data. After establishing idle outputs and waiting 50 ms it sends 3, 3, 3, 2 with waits of 5 ms, 200 us, 200 us and 200 us. It then sends 0x28, 0x08, 0x01, 0x06, 0x0C high nibble first. Normal bytes wait 100 us and clear waits 3 ms. The driver uses fixed delays rather than busy-flag reads. Verify actual controller compatibility against the [HD44780U reference, figures 23–24](https://cdn.sparkfun.com/assets/9/5/f/7/b/HD44780.pdf).

## Console

Send one command per line and wait for a response. Only PROBE and INIT can acquire the bus. An acknowledgement indicates a responding address. Completed writes cannot confirm pixel contents, contrast or the identity of the responding device.

| Command | Effect |
|---|---|
| LCD STATUS | Report local state, registration, commanded backlight and pending visual verification without I/O |
| LCD PROBE | Register and query 0x27 without LCD data writes. Registration persists until DEINIT |
| LCD INIT | Probe and replay the complete initialization, clear, select backlight on and restart pattern sequence |
| LCD TEST | Alternate patterns on successive calls. Each stays visible for inspection |
| `LCD LINE1 <text>` | Set DDRAM address 0x00 and write 16 cells |
| `LCD LINE2 <text>` | Set DDRAM address 0x40 and write 16 cells |
| LCD CLEAR | Clear both rows and preserve the commanded backlight |
| LCD BACKLIGHT ON | Set the configured backlight control bit to its active level |
| LCD BACKLIGHT OFF | Set it to its inactive level |
| LCD DEINIT | Request backlight off if initialized, unregister and release the bus if idle |

The parser ignores keyword case. After one separator, each space counts as a character. Supply 1–16 printable ASCII bytes. Case and spacing are preserved. Short lines receive trailing spaces. No truncation, wrapping or character translation is performed. Glyphs depend on the module ROM. Invalid arguments leave the display untouched.

An absent ACK, timeout or I/O fault invalidates initialization. A partial transfer can leave an unknown nibble phase or output latch. Stop, check the isolated setup, then use DEINIT and a complete INIT after correcting the cause. A successful PROBE alone cannot clear a fault. Retry DEINIT on removal failure. Release does not cut power or guarantee that the backlight or expander pins are off.

## Offline verification

The [recording transport suite](../tests/lcd1602_tests.cpp) passed 12 cases with 762 assertions. The count includes per-transfer checks. It covers the initial pulses and delays, write order and enable edges, alternate mapping, both rows and pattern selection, padding, command rejection, missing ACK, timeouts, partial transfers, repeat initialization, shared-device ownership and cleanup failures. The original console suite passed 19 cases with 70 assertions. Fresh host regressions passed 30/30 headless and 34/34 Qt CTest entries. The Qt remote suite reported 16 passes and zero skips with a host-only adapter. These checks do not establish a physical or visual pass.

| Fresh ESP-IDF build | Padded application bytes | Static DIRAM bytes | Change from 10C.1 (application / DIRAM) |
|---|---:|---:|---|
| Communication | 1,304,720 | 118,719 | 0 / 0 |
| Allocation diagnostic | 235,232 | 56,739 | 0 / 0 |
| Component Diagnostics | 263,008 | 62,743 | +25,952 / +1,540 |

All three builds retain the same partition table and the 8 MiB configuration with PSRAM disabled. The component image leaves 1,272,992 bytes of factory slot space. The ELF contains the LCD initialization and master transmit functions only in Component Diagnostics. Build size does not establish runtime heap or stack headroom. See the separate device measurements below.

## Physical results

**Setup and deployment.** The ESP32-S3 ran the 10C.2 Component Diagnostics image on ESP-IDF v5.5.6 with UART0 at 115200. Only the 263,008-byte application at 0x10000 was replaced. After the USB bridge temporarily disappeared, the owner reconnected it. A full application readback matched the approved binary and the first 64 KiB retained their pre-write digest. Startup reported the known 16 MiB physical versus 8 MiB configured flash warning. The driver started inactive. For the LCD test, the owner reported a 3.3 V breadboard supply, common ground, SDA GPIO 17, SCL GPIO 18 and no other external components. The bus was configured at 100 kHz.

**Serial evidence and owner observations.** The probe returned ACK at 0x27. INIT succeeded. The owner confirmed the first two-row pattern, then all 16 columns of each row of the second pattern shown below. The following checks used the same firmware without changing the wiring.

| Operation | Result |
|---|---|
| Replace both full rows with Lift A and Floor -1 to 4 | Owner confirmed exact case, spaces and clean tails. A 17-character LINE1 argument was explicitly rejected before this confirmation. |
| Replace row 2 with OK, switch backlight off then on | Owner confirmed darkness, then restored illumination with Lift A unchanged and only OK on row 2. |
| CLEAR | Owner confirmed both rows blank with backlight on. |
| Five DEINIT / INIT / TEST cycles | All five reported released then initialized and accepted pattern 1. The owner confirmed the illuminated final pattern after cycle five. Intermediate cycles were checked by serial response only. |

**Runtime measurements in bytes.** Free internal heap was 368,976 before the first probe and 367,664 after registration, initial INIT and TEST. Each of five releases showed 368,868 free. Every subsequent INIT and TEST showed 367,664 free. The 1,204-byte release difference was repeatable. Released heap remained 108 bytes below the pre-probe sample. Its cause was not isolated. The minimum heap remained 367,664 and the largest block 303,104 throughout the five cycles. Terminal stack high-water headroom went from 9,668 to 9,604 on the first reinitialization and stayed there. No progressive loss was observed in this short run. Uptime advanced from 1,521.170 to 1,614.053 seconds during the follow-up. The final status denied motion and reported disabled elevator actuators. The port was released with pattern 1 displayed.

**Limitations.** The initial probe and all five bus recreations emitted the I2C pull-up warning. ESP-IDF 5.5.6 logs this when internal pull-ups are disabled (esp_driver_i2c/i2c_master.c, lines 1068-1070). It does not measure external resistance. No transfer timeout or missing ACK was observed. The functional result supports the tested mapping and backlight polarity on this assembly only. Supply margin, idle voltages, resistance, rise times, current, long-term stability and 5 V compatibility were not measured. Missing-device and fault injection remain software evidence only. No other peripheral or shared-bus operation was tested.

## Hardware Control Center regression

The operator confirmed **10/10 manual functional checks** through the interactive Hardware Control Center during 10D.6 closure.

| Function | Individually confirmed commands | Result |
|---|---|---|
| Detection and startup | PROBE, INIT | 2/2 passed |
| Pattern and text | TEST, LINE1, LINE2 | 3/3 passed |
| Backlight | BACKLIGHT OFF, BACKLIGHT ON | 2/2 passed |
| Clear, inspect and release | CLEAR, STATUS, DEINIT | 3/3 passed |

This report covers operator-observed LCD behavior with the continuous diagnostics image. It does not add electrical measurements, qualify shared-bus operation or establish simultaneous motor and LCD operation. The original 10D.2 observations and limitations remain separate.

## Electrical gate for future connections

Follow the [electrical integration plan](ELECTRICAL_INTEGRATION.md). These are proposed connections for a separately approved test. No wiring or powered work is authorized by this document.

1. With power removed, identify the module, expander marking, connector order, A0–A2 straps, pull-up resistors and rails. Check continuity to RS, RW, E, D4–D7 and the backlight switch. Confirm orientation and a current-limited supply plan. Stop if any pin or supply is ambiguous.
2. Verify the LCD glass/controller module's supply, contrast bias range and backlight current limiting separately from the backpack chip. An [NXP PCF8574](https://www.nxp.com/docs/en/data-sheet/PCF8574_PCF8574A.pdf) can run at 2.5–6 V but that does not establish that a particular assembled LCD will work at 3.3 V. Many backpacks feed both from one VCC. Do not split rails without the module schematic.
3. Before connecting the ESP32 signal pins, verify pull-up destinations unpowered. Under separate authorization, measure idle SDA and SCL on the isolated module and each side of any translator. For a 5 V backpack, use a suitable bidirectional open-drain I2C level translator, common ground, LV pull-ups to 3.3 V and HV pull-ups to the verified backpack rail. Check combined resistance, current, rise time and power sequencing. Never expose either ESP32 pin to a 5 V pull-up. Moving pull-ups alone to 3.3 V may miss the PCF8574 high threshold of 0.7 VDD (3.5 V at 5 V). Check [ESP32-S3 DC characteristics](https://documentation.espressif.com/esp32-s3_datasheet_en.pdf) and the actual parts. A direct bus requires verified 3.3 V compatibility of the entire assembly.
4. Verify the contrast potentiometer and backlight jumper, transistor polarity, resistor and supply budget. A lit backlight does not demonstrate readable characters. The expander can power up with pins high before firmware access. Never rely on idle software to isolate power.

| LCD backpack pin | Future connection after approval |
|---|---|
| GND | Common logic ground including translator ground if used |
| VCC | Verified regulated module rail, 5 V only if specified and appropriately translated |
| SDA | GPIO 17 via the appropriate SDA translation path |
| SCL | GPIO 18 via the appropriate SCL translation path |

## Task 10D.2 acceptance checklist

- Obtain explicit electrical, deployment and bench approval. Confirm recovery evidence, image hash, target and layout. Keep motors, sensors and all unrelated modules disconnected. Perform wiring changes only with power removed.
- Boot the approved image. Check PING, SYSTEM STATUS, MEMORY and LCD STATUS before bus access. Verify motion remains denied. With safe pull-ups maintained, test missing-device handling separately. A stuck or floating bus may time out instead of returning a NACK.
- After electrical checks, require ACK at 0x27. Stop on unexpected addressing. Confirm the bit mapping before INIT. Adjust contrast per module specification. Run LCD TEST twice and obtain owner confirmation of both patterns, including the first and last cells of each row.

```text
SmartElevator
LCD TEST 123456

1234567890ABCDEF
FEDCBA0987654321
```

- Check mixed case and spaces, replace a full line with a short line, verify the other row stays intact, reject 17 characters, toggle the light, clear and repeat INIT. Check DEINIT and recovery, serial responsiveness, memory and reset history. Keep logs and photographs private. Record failures and actual observations before declaring any pass. No shared sensor test belongs to this gate.
