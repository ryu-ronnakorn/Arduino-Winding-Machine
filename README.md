# FY-180 Humbucker Bobbin Winding Machine – Arduino Upgrade

> Upgrading a manual FY-180 coil winder into a semi-automatic machine: TRIAC phase-angle speed control of the 220 V motor, AS5600 magnetic turn counting with auto-stop, a NEMA 17 traverse synchronized to the spindle, and an LCD + keypad user interface, all on an Arduino Uno.

![Status](https://img.shields.io/badge/status-completed%20prototype-brightgreen)
![Platform](https://img.shields.io/badge/platform-Arduino%20Uno-00979D)
![Language](https://img.shields.io/badge/language-C%2B%2B-blue)

![Winding machine prototype](assets/winding-machine/prototype.jpg)
*The completed prototype: FY-180 spindle, stepper-driven wire traverse, and the Arduino control box with LCD and keypad.*

## 📌 Overview

A humbucker bobbin needs about 5,000–8,000 turns of 42 AWG (0.064 mm) magnet wire, laid evenly across a 68 mm-wide coil. The stock **FY-180** winder has an AC universal motor (HC-180W) and a carbon-pile foot pedal. Speed control is rough, turns are counted by eye, and the wire is guided by hand, so coils come out inconsistent.

This project replaces the foot pedal and manual guiding with an Arduino control system:

| Before (stock FY-180) | After (this project) |
|---|---|
| Carbon-pile rheostat pedal | TRIAC phase-angle dimmer, 0–100 % speed, live adjust |
| Count turns by eye / mechanical counter | AS5600 12-bit magnetic encoder, auto-stop at target |
| Guide wire by hand | NEMA 17 + T8 lead screw traverse, synced to spindle RPM |
| No settings | Target turns, traverse width, winding mode stored in EEPROM |
| Pedal only | Relay cut-off, soft-stop, zero-cross watchdog, fuse, E-stop |

## ⚙️ System Architecture

```mermaid
flowchart TB
    subgraph AC["AC 220 V side (isolated)"]
        direction LR
        L["220 V AC"] --> F["Fuse 3 A"] --> ES["E-stop switch"] --> RL["Relay"] --> TR["BTA16-600B TRIAC<br/>+ RC snubber"] --> M["HC-180W motor"]
    end
    subgraph DC["5 V logic side"]
        MCU["Arduino Uno"]
        ENC["AS5600<br/>0x36"]
        LCD["LCD 16x2<br/>PCF8574 0x27"]
        KP["4x4 keypad<br/>PCF8574 0x20"]
        KY["KY-040 encoder"]
        DRV["A4988"] --> ST["NEMA 17"] --> LS["T8 lead screw<br/>+ MGN12 rail"]
        EL["Endstops L/R"]
    end
    ZC["LTV4N35<br/>zero-cross"] -->|"D2 INT0"| MCU
    MCU -->|"D3 fire pulse"| OC["MOC3021<br/>opto-triac"] --> TR
    MCU -->|"D4"| RL
    ENC -->|"I²C"| MCU
    MCU -->|"I²C"| LCD
    KP -->|"I²C"| MCU
    KY -->|"D9–D11"| MCU
    MCU -->|"D5 STEP / D6 DIR"| DRV
    EL -->|"D7 / D8"| MCU
```

**Isolation:** the Arduino never touches mains directly. The zero-cross signal comes in through the LTV4N35 optocoupler and the TRIAC is triggered through the MOC3021 opto-triac. Power for the logic comes from a 12 V PSU → LM2596 buck → 5 V.

## 🔩 Hardware

| Component | Function |
|---|---|
| Arduino Uno R3 (ATmega328P) | Main controller |
| HC-180W AC universal motor | Spindle (from the FY-180) |
| BTA16-600B TRIAC + heatsink | Switches motor current, phase-angle control |
| EL MOC3021 | Random-phase opto-triac gate driver |
| LTV4N35 | Zero-cross detector optocoupler |
| RC snubber 100 Ω + 0.01 µF/400 V | Suppresses inductive spikes across the TRIAC |
| 5 V relay | Hard cut-off of the motor after soft-stop / on fault |
| 3 A fuse, 250 VAC toggle switch | Line protection and manual emergency stop |
| AS5600 + 6×2.5 mm diametric magnet | 4096 positions/rev turn counting and RPM |
| NEMA 17 + A4988 (1/16 step) | Traverse drive, 3200 steps/rev |
| T8 lead screw (2 mm pitch) + MGN12 rail 200 mm | Linear traverse, **0.000625 mm/step** |
| 2 × mechanical endstops | Homing and travel limits |
| LCD 16×2 (PCF8574 I²C) | Status display |
| 4×4 keypad via PCF8574 I²C expander | Setpoint entry |
| KY-040 rotary encoder | Live speed control, long-press start/stop |
| 12 V 5 A PSU + LM2596 buck | Stepper power and 5 V logic rail |

Full pin map, I²C address table and timing constraints: [`docs/firmware-spec.md`](docs/firmware-spec.md)

## 💻 Firmware

Arduino C++, split into modules ([`firmware/fy180_winder/`](firmware/fy180_winder/)):

| File | Responsibility |
|---|---|
| `fy180_winder.ino` | State machine, EEPROM settings, fault handling |
| `config.h` | Pins, I²C addresses, mechanical constants, timing limits |
| `ac_dimmer.*` | Zero-cross ISR, phase-delayed TRIAC firing, soft-stop ramp, relay |
| `turn_counter.*` | AS5600 polling (5 ms), rollover-safe rev counting, RPM, EEPROM persistence |
| `traverse.*` | AccelStepper homing, spindle-synced traverse, ramped reversal, scatter mode |
| `ui.*` | LCD screens, I²C keypad menus, KY-040 speed / long-press |

**Libraries:** Wire, EEPROM, LiquidCrystal_I2C, Keypad + Keypad_I2C, AS5600 (Rob Tillaart), AccelStepper

### State machine

```mermaid
stateDiagram-v2
    [*] --> HOMING: power on
    HOMING --> IDLE: left endstop found
    HOMING --> FAULT: timeout 30 s
    IDLE --> RUNNING: long-press 2 s
    RUNNING --> STOPPING: target reached / long-press
    STOPPING --> DONE: soft-stop done, relay off (target met)
    STOPPING --> IDLE: stopped early
    DONE --> RUNNING: long-press = next coil
    RUNNING --> FAULT: zero-cross lost > 100 ms
    FAULT --> HOMING: user clears fault
```

## 🔄 Working Principle

1. **Speed control (phase angle).** Each AC zero-cross (100 times/s at 50 Hz) triggers an interrupt. After a delay of 1,000–9,000 µs the Arduino sends a 100 µs pulse to the MOC3021, firing the TRIAC for the rest of that half-cycle. A shorter delay gives more power and more speed. The ISR only sets a flag (< 50 µs) so it never blocks.
2. **Turn counting.** The AS5600 `RAW_ANGLE` register is polled every 5 ms. A wrap from 4095 → 0 counts one turn, and the code handles both directions in case the spindle rocks back on stop. RPM comes from the time between turns. The count is saved to EEPROM every 100 turns so it survives a power cut.
3. **Traverse sync.** For each spindle revolution the guide moves one wire diameter: 0.064 mm ÷ 0.000625 mm/step ≈ **102 steps/rev**. At each end of the set width (10–80 mm, default 68 mm) the carriage decelerates and reverses with a ramp, which protects the fine wire. *Scatter* mode adds a small random offset per turn for a "vintage" coil.
4. **Safe stop.** At the target count the TRIAC phase delay is ramped to near-off over ~500 ms, *then* the relay opens. This avoids arcing at the relay contacts. If zero-cross pulses stop for more than 100 ms while the relay is on, the firmware faults and cuts the motor immediately.

## 🧪 Testing

### Bench tests (one sketch per device)

Each part is tested on its own before integration ([`firmware/tests/`](firmware/tests/)):

| # | Sketch | What it checks |
|---|---|---|
| 1 | `test_i2c_scan` | All three I²C devices answer at 0x20 / 0x27 / 0x36 |
| 2 | `test_lcd` | LCD init and screen layout |
| 3 | `test_keypad` | Every key read correctly through the PCF8574 |
| 4 | `test_encoder` | KY-040 rotation direction and long-press |
| 5 | `test_as5600` | Angle reading, turn counting, magnet distance |
| 6 | `test_stepper` | A4988 stepping, direction, endstops |
| 7 | `test_triac` | TRIAC firing (with a 60 W bulb load first, not the motor) |
| 8 | `test_dimmer_full` | Full zero-cross + phase-angle dimming |
| 9 | `test_dimmer_timer1_v2` | Timer1-based dimmer, revised after bench testing (see below) |

### Problems found and fixes

| Problem | Cause | Fix |
|---|---|---|
| Unstable dimming / false zero-cross triggers | Electrical noise produced extra zero-cross interrupts. The gate pulse was too short to latch the TRIAC reliably <!-- TODO: confirm cause from your own bench notes --> | `test_dimmer_timer1_v2`: Timer1-based firing, longer gate pulse, and a filter that ignores zero-cross events less than 8 ms apart |
| <!-- TODO: e.g. stepper missed steps at high RPM --> | | |

### Acceptance tests (end-to-end)

<!-- TODO: tick these off and add measured numbers once you run them on the real machine -->

| Test | Expected | Result |
|---|---|---|
| Power on | LCD greeting → homing → idle screen | _TODO_ |
| Set target 5000 (A, 5000, #) | LCD confirms 5000 | _TODO_ |
| Set traverse 40 mm (B, 40, #) | Width = 40 mm | _TODO_ |
| Long-press start, rotate encoder | Motor starts, speed changes live | _TODO_ |
| Wind to target | Counter climbs, traverse reverses without overshoot | _TODO_ |
| Target reached | ~500 ms slow-down → relay click → DONE summary | _TODO_ |
| Power cut during RUN | Count restored from EEPROM on reboot | _TODO_ |
| Turn count accuracy | Within ±0.5 % of reference count | _TODO_ |

The build is tracked phase by phase in [`docs/build-checklist.md`](docs/build-checklist.md).

## 📷 Gallery

<!-- TODO: add photos to assets/winding-machine/ and uncomment
| | |
|---|---|
| ![Full machine](assets/winding-machine/full-machine.jpg) | ![Traverse](assets/winding-machine/traverse.jpg) |
| *Full machine* | *Lead screw + MGN12 traverse* |
| ![Control box](assets/winding-machine/control-box.jpg) | ![Wound bobbin](assets/winding-machine/wound-bobbin.jpg) |
| *Control electronics* | *Finished bobbin* |
-->

_Photos and demo video coming soon._

## ⚠️ Safety Note

The motor circuit runs at **220 V AC**. This is a learning prototype with opto-isolation, a fuse, an E-stop and a relay cut-off. It is not a certified design. Test the dimmer with a lamp load first. Never work on the AC side while it is plugged in, and use an enclosure.

## ⚠️ Limitations

- The ATmega328P does UI, I²C polling, stepper pulses and TRIAC timing on one core, so timing headroom is tight
- Turn count is only as good as the magnet alignment and air gap (0.5–3 mm)
- No enclosure yet, so the mains section is not production-safe

## 🔮 Future Improvements

- Move to ESP32 / STM32, or split motion and UI across two MCUs
- Saved winding recipes (turns, width, mode, speed profile) per pickup type
- Wire-tension sensing
- Log each coil (turns, time, RPM) over serial/Bluetooth for quality tracking
- Enclosure with interlock

## 👨‍💻 My Contribution

<!-- TODO: edit to match exactly what you did. Be ready to explain every line of the firmware in an interview. -->
- Defined the upgrade: chose all components, designed the isolated TRIAC dimmer, power and sensor wiring
- Wrote the full hardware specification: pin map, I²C map, timing constraints and safety rules ([`docs/firmware-spec.md`](docs/firmware-spec.md))
- Developed the firmware **with AI assistance (Claude)** from that specification, then reviewed it and tested it module by module on the hardware
- Built the mechanical traverse (T8 lead screw + MGN12 rail + endstops)
- Bench-tested each subsystem and revised the dimmer after finding zero-cross noise

## 📚 References

- AS5600 magnetic rotary position sensor – datasheet (ams OSRAM)
- A4988 microstepping driver – datasheet (Allegro MicroSystems)
- MOC3021 random-phase opto-triac – datasheet (Everlight / onsemi)
- BTA16-600B TRIAC – datasheet (STMicroelectronics)
- LTV4N35 optocoupler – datasheet (Lite-On)

## 📄 Project Status

`Completed Prototype`: hardware assembled and firmware running on the machine. Measured test results and photos will be added.

## 📜 License

[MIT](LICENSE)
