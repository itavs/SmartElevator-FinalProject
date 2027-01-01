# Task 10B — ESP32-S3 GPIO allocation

**Conditional design only.** The [hardware template](../config/esp32_hardware.template.json) owns signal numbers. This table is its review view. No pin has been configured or electrically tested here. Directions are relative to the ESP32. O means digital output, I input and OD bidirectional open drain.

## Evidence and exclusions

The [prior hardware record](TASK11E_CLOSURE.md) identifies S3 silicon revision 0.2 and CH343. Silicon revision, the owner-confirmed N16R8 memory combination and a USB bridge do not establish the carrier PCB revision. The earlier N8R8 development target is not a header drawing for this board. The [WROOM-1 family datasheet](https://documentation.espressif.com/esp32-s3-wroom-1_wroom-1u_datasheet_en.pdf) lists N16R8 with 16 MB Quad Flash and 8 MB Octal PSRAM. The [DevKitC-1 guide](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s3/esp32-s3-devkitc-1/user_guide_v1.1.html) is a conditional header reference only. Confirm exact module, front/back markings, schematic and header continuity before approving any allocation.

| GPIO | Classification | Reason |
|---|---|---|
| 0, 3, 45, 46 | Reserved | Boot straps. Do not rely on passive loads being harmless at reset. |
| 19, 20 | Reserved | Native USB D− and D+ for USB Serial/JTAG. |
| 22–25 | Prohibited | No such GPIO on ESP32-S3. |
| 26–32 | Prohibited | Flash/PSRAM interface, no application allocation. |
| 33–37 | Prohibited for this profile | Octal memory lines. Even 35–37 shown on some headers are not available with Octal PSRAM. Disabling PSRAM in software does not free them. |
| 38, 48 | Reserved pending carrier identification | DevKitC-1 v1.1 RGB uses 38, original uses 48. Clones can differ. Release neither on this evidence. |
| 43, 44 | Reserved | UART0 TX/RX for boot and console, potentially connected to CH343. |
| 39–42 | Conditional alternative function | External pad JTAG MTCK, MTDO, MTDI, MTMS respectively. B–E below require verified GPIO mux ownership, no pad debugger or external contention and benign boot behavior. USB JTAG uses different pads. |
| 15, 16 | Conditional alternative function | Check external 32 kHz crystal and UART0 flow control. Do not share active functions. |
| 47 | Conditional | Confirm carrier exposure, pad supply domain, voltage and absence of other SPI routing before use. |

The installed v5.5.6 ESP32-S3 soc_caps.h permits digital input and output on the selected numbers. The [chip datasheet](https://documentation.espressif.com/esp32-s3_datasheet_en.pdf) describes alternate functions, straps, pad behavior and electrical limits. No existing application-level actuator, I2C, LEDC or GPTimer pin assignment was found in the [firmware](../esp32/README.md). Console, memory and debugging remain reserved independently of source searches.

## Signal ledger

Fixed means owner-specified and cross-checked against references. Proposed means accepted as a provisional reservation only, pending carrier and electrical verification. Every row requires carrier and electrical verification. Optional reserves a possible footprint and conveys no availability.

| Device | Terminal | GPIO | Direction | Allocation |
|---|---|---:|---|---|
| ULN2003 | IN1 | 5 | O | Fixed |
| ULN2003 | IN2 | 6 | O | Fixed |
| ULN2003 | IN3 | 7 | O | Fixed |
| ULN2003 | IN4 | 8 | O | Fixed |
| SG90 | PWM | 4 | O | Fixed |
| I2C0 | SDA | 17 | OD | Fixed, shared |
| I2C0 | SCL | 18 | OD | Fixed, shared |
| Reed | contact | 11 | I | Fixed optional, internal pull-up, active low |
| HX711 | DOUT | 9 | I | Proposed, unavailable |
| HX711 | PD_SCK | 10 | O | Proposed, unavailable |
| Upper limit | upper | 12 | I | Proposed optional input |
| Lower limit | lower | 13 | I | Proposed optional input |
| Emergency monitor | auxiliary | 14 | I | Proposed optional input |
| Status LED | ready | 1 | O | Proposed optional |
| Status LED | fault | 2 | O | Proposed optional |
| Digit | A | 47 | O | Proposed conditional |
| Digit | B | 42 | O | Proposed conditional |
| Digit | C | 41 | O | Proposed conditional |
| Digit | D | 40 | O | Proposed conditional |
| Digit | E | 39 | O | Proposed conditional |
| Digit | F | 21 | O | Proposed |
| Digit | G | 16 | O | Proposed conditional |
| Digit | DP | 15 | O | Proposed optional conditional |

The full proposal assigns 23 unique pads: eight fixed (including the optional contact) and fifteen proposed. No unrestricted spare remains under this conservative reservation policy. An unavailable device does not release its proposed pins automatically. If JTAG, crystal, routing or current constraints conflict, leave the optional digit disabled and review a buffered or serialized display alternative with the owner. Do not repurpose safety inputs, strap or memory pads.

## Single digit package versus processor pins

Reference only: [5161 family drawing](https://www.electronicoscaldas.com/datasheet/5161_Series_7-Segment-LED-Displays.pdf), [XLITX 5161AS](https://www.xlitx.com/7-segment-led-dot-matrix/5161as.html) and [XLITX 5161BS](https://www.xlitx.com/7-segment-led-dot-matrix/5161bs.html). XLITX identifies AS as common cathode and BS as common anode. A partial “5161B” marking does not identify manufacturer, polarity or exact variant. Match the actual data sheet and confirm with a separately authorized unpowered-component diode test before wiring. Do not infer package orientation from breadboard position.

For the illustrated family, viewed from the illuminated face with DP at bottom right, the lower row reads 1–5 left to right and the upper row 10–6 left to right. Confirm pin 1 and both commons on the actual package. A rear view is mirrored.

| Package pin | Segment or common | ESP32 GPIO |
|---:|---|---:|
| 1 | E | 39 |
| 2 | D | 40 |
| 3 | COM | No GPIO |
| 4 | C | 41 |
| 5 | DP | 15 |
| 6 | B | 42 |
| 7 | A | 47 |
| 8 | COM | No GPIO |
| 9 | F | 21 |
| 10 | G | 16 |

For confirmed common cathode, both commons go to logic ground and HIGH lights a segment. For confirmed common anode, both go to the compatible 3.3 V rail and LOW lights it. Never drive a common from a GPIO. Provide one resistor per segment including DP if fitted. Leave DP disconnected when omitted. Show only a confirmed landing, blank or mark unknown during unverified travel. See the [electrical budget](ELECTRICAL_INTEGRATION.md#single-digit-current-review).
