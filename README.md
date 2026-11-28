# Arduino Guitar Humbucker Bobbin Winding Machine

> A semi-automatic coil winder for guitar humbucker pickup bobbins, with adjustable spindle speed, magnetic-encoder turn counting, and a stepper-driven wire traverse.

![Status](https://img.shields.io/badge/status-prototype%20%2F%20in%20progress-yellow)
![Platform](https://img.shields.io/badge/platform-Arduino%20Uno-00979D)
![Language](https://img.shields.io/badge/language-C%2B%2B-blue)

<!-- TODO: put your best photo of the machine here -->
![Winding machine prototype](assets/winding-machine/prototype.jpg)

## 📌 Overview

Hand-winding a humbucker bobbin means laying thousands of turns of very thin magnet wire (≈ 42–43 AWG) evenly across a narrow bobbin. Doing it by hand gives inconsistent turn counts and uneven layers, and both change the pickup's sound.

This machine automates the repetitive part:

- the **spindle** turns the bobbin at a speed the operator sets,
- an **AS5600 magnetic encoder** counts every turn,
- a **stepper-driven traverse** moves the wire guide back and forth across the bobbin width in sync with the spindle,
- the machine **stops automatically** at the target turn count.

## 🎯 Objectives

- Wind to a target turn count set from the keypad (e.g. 5,000 turns)
- Keep spindle speed adjustable and stable across the run
- Lay wire evenly by synchronizing the traverse with spindle rotation
- Make the traverse width adjustable for different bobbin sizes
- Keep the mains-voltage motor circuit fully isolated from the low-voltage logic

## ⚙️ System Architecture

```mermaid
flowchart TD
    UI["User Interface<br/>Keypad · Rotary Encoder · LCD"] --> MCU["Arduino Uno"]
    ENC["AS5600 Magnetic Encoder<br/>(turn count / speed)"] -->|I²C| MCU
    ZC["Zero-Cross Detector<br/>4N25 / 4N35"] -->|interrupt| MCU
    MCU -->|phase-delayed trigger| OPTO["MOC3021<br/>opto-triac driver"]
    OPTO --> TRIAC["BTA16-600B TRIAC"]
    TRIAC --> MOTOR["AC Spindle Motor"]
    MCU -->|STEP / DIR| DRV["A4988 Driver"]
    DRV --> STEP["NEMA 17 Stepper"]
    STEP --> TRAV["Traverse<br/>T8 lead screw + MGN12 rail"]
```

<!-- TODO: optional — export a cleaner diagram to assets/diagrams/system-block.png -->

**Isolation boundary:** everything to the right of the MOC3021 and to the left of the 4N25 is at mains potential. The Arduino side never shares a ground with the AC side.

## 🔩 Hardware Components

| Component | Function |
|---|---|
| Arduino Uno | Main controller: UI, encoder reading, motor timing |
| AC motor | Spindle drive (turns the bobbin) |
| BTA16-600B TRIAC | Switches AC to the spindle motor |
| MOC3021 | Opto-isolated TRIAC gate driver (random-phase, needed for phase control) |
| 4N25 / 4N35 | Opto-isolated zero-cross detection for phase-angle timing |
| AS5600 | Contactless magnetic angle sensor on the spindle → turn count + RPM |
| NEMA 17 stepper | Traverse drive |
| A4988 | Stepper driver (microstepping) |
| T8 lead screw | Converts stepper rotation to linear traverse motion |
| MGN12 linear guide | Keeps the wire guide aligned and rigid |
| LCD <!-- TODO: 16x2 / 20x4, I²C? --> | Shows turns, target, speed, traverse width |
| 4×4 keypad | Enter target turns and parameters |
| Rotary encoder | Fine speed adjustment while running |

## 💻 Software & Technologies

- **Language:** C/C++ (Arduino framework)
- **IDE:** Arduino IDE <!-- TODO: or PlatformIO -->
- **Libraries:** <!-- TODO: e.g. AccelStepper, Keypad, LiquidCrystal_I2C, Wire, AS5600 lib — list the real ones -->
- **Interfaces:** I²C (AS5600, LCD), GPIO STEP/DIR (A4988), external interrupt (zero-cross)

Firmware lives in [`firmware/`](firmware/).

## 🔄 Working Principle

1. **Setup:** the operator enters target turns, traverse width and start position on the keypad.
2. **Speed control:** on each AC zero-cross (from the 4N25), the Arduino waits a delay, then fires the MOC3021 → TRIAC. A shorter delay means more of each half-cycle reaches the motor, so it spins faster. The rotary encoder changes that delay.
3. **Turn counting:** the AS5600 reads the spindle magnet's absolute angle over I²C. Each 360° wrap counts as one turn. The change in angle over time gives RPM.
4. **Traverse sync:** the stepper advances a fixed distance per spindle turn (≈ one wire diameter). At each end of the bobbin width it reverses direction, building even layers.
5. **Stop:** when the count reaches the target, the TRIAC stops firing, the traverse stops, and the LCD shows the final count.

<!-- TODO: add a flowchart image of the main loop: assets/diagrams/firmware-flow.png -->

## 📐 Circuit

<!-- TODO: add the schematic once it has been checked. See the safety note below. -->
![Schematic](assets/diagrams/schematic.png)

> ⚠️ **Safety note.** The spindle circuit runs at mains voltage (220 V AC). The schematic here shows opto-isolation between logic and mains (MOC3021 for triggering, 4N25 for zero-cross). It is a learning prototype, not a certified design. Do not build the mains section without proper isolation, fusing, an enclosure, and supervision from someone qualified.

## 📷 Project Gallery

| | |
|---|---|
| ![Full machine](assets/winding-machine/full-machine.jpg) | ![Traverse mechanism](assets/winding-machine/traverse.jpg) |
| *Full machine* | *Lead screw + MGN12 traverse* |
| ![Control box](assets/winding-machine/control-box.jpg) | ![Wound bobbin](assets/winding-machine/wound-bobbin.jpg) |
| *Control electronics* | *Finished bobbin* |

<!-- TODO: demo video link or GIF -->
🎥 Demo video: [YOUTUBE_LINK](https://youtube.com/)

## 🧪 Testing & Results

<!-- TODO: fill in with numbers you actually measured. Delete rows you did not test. -->

| Test | Expected Result | Actual Result |
|---|---|---|
| Turn count accuracy (target 5,000) | ±0.5 % vs. manual/reference count | _TODO_ |
| Spindle speed range | Adjustable, stable at set speed | _TODO_ RPM min – max |
| Traverse repeatability | Reverses at the same position every pass | _TODO_ |
| Layer evenness | No visible bunching at bobbin ends | _TODO_ |
| Auto-stop at target | Motor stops within a few turns of target | _TODO_ |

### Problems found and how I addressed them

| Problem | Cause (suspected / confirmed) | Fix / Status |
|---|---|---|
| Stepper missed steps / ran rough | _TODO_ (e.g. blocking LCD/keypad code delaying step pulses) | _TODO_ |
| Arduino too slow to do UI + motor timing together | Single-core ATmega, blocking I²C calls | _TODO_ (e.g. non-blocking loop, timer interrupts) |
| Mechanical misalignment of traverse | _TODO_ | _TODO_ |

## ⚠️ Limitations

- Arduino Uno has limited speed and timers, so UI updates, I²C reads and step generation compete for time
- Stepper motion is still not fully smooth at some speeds
- Mechanical alignment of the traverse affects layer quality
- No enclosure yet, and the mains section is not production-safe

## 🔮 Future Improvements

- Move to a faster controller (e.g. ESP32 / STM32) or split UI and motion onto separate MCUs
- Generate step pulses from a hardware timer, not the main loop
- Saved winding profiles (turns, width, pattern: plain / scatter)
- Proper enclosure, fuse, E-stop and safety interlock
- Log each winding run (turns, speed, time) over serial for quality tracking

## 👨‍💻 My Contribution

<!-- TODO: keep only what you actually did. Interviewers will ask about each line. -->
- Selected components and integrated the hardware
- Designed the opto-isolated TRIAC phase-control and zero-cross circuit
- Wrote the Arduino firmware: UI, turn counting, speed control, traverse sync
- Built the mechanical traverse (T8 lead screw + MGN12 rail)
- Tested and debugged the whole system

## 📚 References

<!-- TODO: replace with the exact datasheet links/PDFs you used -->
- AS5600 Magnetic Rotary Position Sensor – datasheet (ams OSRAM)
- A4988 Microstepping Motor Driver – datasheet (Allegro MicroSystems)
- MOC3021 Random-Phase Opto-Triac Driver – datasheet (onsemi / Vishay)
- BTA16-600B Snubberless TRIAC – datasheet (STMicroelectronics)
- 4N25 / 4N35 Optocoupler – datasheet (Vishay)
- <!-- TODO: any tutorials / papers you used -->

## 📄 Project Status

`Prototype / In Progress`

## 📜 License

[MIT](LICENSE)
