# Task 10B — Electrical integration plan

**Unverified planning document. No wiring, energization or motion authorized.** The [GPIO ledger](ESP32_GPIO_MAP.md) and [template](../config/esp32_hardware.template.json) define the candidate map. Each edge below represents a proposed power domain, not an instruction to connect equipment. No current draw, supply size, resistor value or protection rating has been measured or approved.

## Wiring review

All rows have electrical status **unverified**. G means common low-voltage reference with separately routed logic and actuator returns. Inputs from independent protection circuits require a suitable isolated or level-compatible auxiliary interface. Do not bond across an intended isolation barrier. GPIO directions are from the processor. NC means no connection proposed.

| Component and terminal | GPIO / direction | Supply and reference | Logic and interface | Shared bus | Verification or calibration gate |
|---|---|---|---|---|---|
| ESP32-S3 module on carrier | USB 19/20, UART TX43 RX44 reserved | One approved carrier power path, logic G | Native USB or onboard bridge, no external UART drive contention | None | Verify exact board, source isolation, regulator and boot levels |
| ULN2003 IN1/2/3/4 | 5/6/7/8 out respectively | Driver board external nominal 5 V, actuator G | 3.3 V commands into verified input network. Define hardware reset inhibit, check any input LEDs and bias | None | Check input current, drive threshold and phase order |
| 28BYJ-48 motor connector | No direct GPIO | Matching winding supply and actuator return through driver | Verify winding common, driver outputs, inductive clamp COM and connector order on exact board | None | Confirm variant, thermal limits and direction. Travel conversion deferred |
| SG90 signal, V+, GND | 4 PWM out | Separate external nominal 5 V branch, actuator G | 3.3 V command only after threshold check. Buffer if required. Hold signal inactive through reset | None | Verify variant, endpoints, stall demand, clearance and independent door feedback |
| LCD1602 PCF8574T VCC/GND, SDA/SCL | 17/18 OD | Nominal 3.3 V, logic G | Verified shared pull-ups. Use level translation if backpack logic differs | I2C0 0x27 | Confirm straps, supply, contrast, bit mapping and backlight demand |
| VL53L0X breakout VIN/GND, SDA/SCL | 17/18 OD | Nominal 3.3 V at qualified module input, logic G | Inspect onboard regulator and shifting. XSHUT and GPIO1 NC per reference, confirm valid enable bias | I2C0 0x29 | Check identity, status, offset, crosstalk, mounting and valid zones |
| HX711 DOUT, PD_SCK | 9 in, 10 out | Unavailable. DVDD and analog supply unresolved, logic G | Match digital domain to 3.3 V or translate. Never connect a 5 V output directly | None | Review board rails, clock timing, gain, readiness and noise |
| Load cell excitation and differential signal | No direct GPIO | Unavailable. HX711 E+/E− and A+/A− per exact module | Verify bridge type, excitation and sense polarity. Do not assume wire colors | None | Tare, reference loads, drift and approved scaling |
| Single digit A/B/C/D/E/F/G/DP | 47/42/41/40/39/21/16/15 out | 3.3 V logic domain, G | Separate series resistor per populated segment. DP optional. Pin numbers in [package table](ESP32_GPIO_MAP.md#single-digit-package-versus-processor-pins) | None | Confirm polarity, voltage, brightness, current and reset state |
| Digit commons 3 and 8 | No GPIO | Both G for cathode or both 3.3 V for anode | Verify continuity and common lead limits. Never use 5 V direct drive | None | Confirm actual package first |
| Optional passive reed | 11 in | Passive contact to G | Internal pull-up to 3.3 V, active low. Review noise, external protection and debounce | None | Verify magnetic alignment and disconnect ambiguity |
| Optional upper / lower auxiliary signals | 12 / 13 in | Source supply unknown, protected logic side G | 3.3 V compatible protected inputs. Bias and polarity unresolved | None | Confirm each end, simultaneous conflict, cable break and stop margins |
| Optional emergency auxiliary feedback | 14 in | Independent circuit, logic side G | Isolated or compatible 3.3 V status. No direct drive-power function | None | Verify supervised intervention, reset and fault latch independently |
| Optional ready / fault LEDs | 1 / 2 out | 3.3 V logic domain, G | One resistor per LED or rated buffer. Polarity pending | None | Determine current, boot state and fault indication |

## Power domains

### ESP32 and logic

~~~mermaid
flowchart LR
  USB[USB source] --> Select[One verified carrier supply path]
  External[Alternative board supply] -.-> Select
  Select --> Reg[Board regulator]
  Reg --> MCU[ESP32-S3 logic]
~~~

Use mutually exclusive supply paths unless the actual carrier has a verified power multiplexer. Do not tie external actuator rails to USB VBUS or the board 5 V pin. Check reverse current through data lines with either domain unpowered. Preserve boot and USB access.

### Stepper and driver

The [10D.6 unloaded functional checks](STEPPER_DIAGNOSTICS.md#operator-confirmed-continuous-operation) include visible rotation and stopping after host termination. They do not qualify the reported 5Vin arrangement, verify the proposed power domain below or establish mechanical retention. Supply current, thermal endurance and signal timing remain open. No elevator motion is authorized.

~~~mermaid
flowchart LR
  Supply[External nominal 5 V branch] --> Gate[Independent protection and isolation]
  Gate --> Motor[28BYJ-48 winding common]
  Gate --> Clamp[Clamp supply reference]
  Motor --> Driver[ULN2003 sink channels]
  Driver --> Return[Actuator return]
~~~

The diagram groups driver and motor power. The driver sinks winding current. Verify motor common and clamp supply separately. Size conductors, protection and local bulk and bypass capacitance from measured current transitions, winding data and driver dissipation. Keep motor currents away from the logic ground path. Never infer retention from coil state.

### Servo

[Independent SG90 verification](SG90_DIAGNOSTICS.md#operator-confirmed-movement) established functional movement only. The operator observation leaves waveform, supply current, thermal behavior and response to communication loss unqualified. Verify these separately before integration. Alignment, linkage, calibration and independent position feedback remain open.

~~~mermaid
flowchart LR
  Branch[External servo supply] --> Protect[Qualified branch and local decoupling]
  Protect --> Servo[SG90]
  Servo --> Return[Actuator return]
~~~

Verify supply dips during start and stall before integration. The [TowerPro analog reference](https://towerpro.com.tw/product/sg90-analog/) lists 4.8 V. The owner's 5 V assumption needs confirmation for the actual unit. No unsolicited centering. Prevent partial powering through PWM.

### Sensors

~~~mermaid
flowchart LR
  Logic[Qualified logic rail] --> Range[VL53L0X breakout]
  Future[Future qualified analog and digital rails] -.-> HX[HX711]
  HX -.-> Bridge[Load cell]
~~~

Route low-level differential measurement wiring away from motor leads. Verify settling, reference grounding and local decoupling. The weight branch is absent and excluded from unrelated diagnostics.

### Displays

~~~mermaid
flowchart LR
  Logic[Verified display rail] --> LCD[LCD and PCF8574T]
  Logic --> Paths[Current-limited logic or buffer paths]
  Paths --> Digit[Optional single digit]
  Paths --> LEDs[Optional status LEDs]
~~~

Budget LCD backlight and indicator demand alongside Wi-Fi transients. Do not route actuator return currents through display or sensor wiring. Check voltage drop, reset transients, EMI and brownout under future controlled conditions.

## Single digit current review

The 5161AS is available according to the owner. The table above is a proposal. Package mapping, wiring, polarity, resistor selection and physical operation remain unverified.

Direct GPIO is the preferred simple candidate only for a verified low-current digit. At 3.3 V establish LED forward voltage bounds at the proposed current and temperature, GPIO source/sink voltage under simultaneous load, resistor tolerance and required visibility. Size each series resistor conservatively using its minimum actual resistance and the maximum rail voltage. An upper bound for either polarity is (maximum rail voltage minus minimum LED forward voltage) divided by minimum resistance, assuming no beneficial driver drop. Check worst resistor dissipation, minimum brightness at low rail and maximum forward voltage, and current in each common terminal. Never use one common resistor.

For floors 0, 1 and 2 the maximum is six active segments with DP off. Budget all seven or eight for lamp test or output faults, plus both status LEDs, pull-ups and other simultaneous loads. For equal branch limits, eight times the branch limit bounds the digit alone. Compare total sourcing and sinking separately with the selected drive strength, pad and supply-group limits, regulator headroom and package ratings. The [S3 datasheet](https://documentation.espressif.com/esp32-s3_datasheet_en.pdf) lists typical 40 mA source and 28 mA sink characteristics at specified test conditions in the DC table and a 1,500 mA cumulative absolute maximum in Table 5-1. None is an approved continuous design budget. LED brightness test currents are not design targets. If the smallest safe current is not visible or margins remain unknown, leave disabled pending a buffer or driver review.

## Shared bus and power checks

- Confirm 3.3 V idle levels and effective parallel pull-up resistance on SDA and SCL. Account for every fitted resistor. Check sink current, rise time and capacitance at 100 kHz. Require a qualified bidirectional level interface if domains differ. Do not rely on internal weak pulls. A stuck bus must invalidate required measurements despite display activity.
- The [PCF8574 reference](https://www.ti.com/lit/ds/symlink/pcf8574.pdf) specifies a high input threshold of 0.7 times VCC. At 5 V this is 3.5 V, so a 3.3 V high is not guaranteed. Confirm actual vendor and LCD compatibility. Never let module pull-ups raise the S3 bus to 5 V.
- The [ST sensor sheet](https://www.st.com/resource/en/datasheet/vl53l0x.pdf) describes the chip. Check the actual breakout separately. Its 0x52 write address corresponds to 7-bit 0x29. Use unshifted device addresses in IDF.
- Review the exact [ULN2003A](https://www.ti.com/lit/ds/symlink/uln2003a.pdf) and [HX711](https://cdn.sparkfun.com/datasheets/Sensors/ForceFlex/hx711_english.pdf) variants. Verify startup inhibition, active channel count, dissipated power, reference voltages and supply sequencing from the fitted hardware. Derive branch ratings and decoupling from verified data and future measurements. No powered work follows from this plan.
