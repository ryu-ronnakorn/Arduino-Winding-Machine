# FY-180 Humbucker Winding Machine — Arduino Firmware Brief (v2)

## Project Overview
Upgrade an FY-180 winding machine (HC-180W AC universal motor) with Arduino-based
control covering: AC speed control via TRIAC dimmer, magnetic encoder turn counter
with auto-stop, NEMA17-driven traverse wire guide, and a keypad + LCD UI with
rotary encoder for live speed adjustment.

This is **v2** of the brief — replaces OLED display with LCD 16×2, adds 4×4 keypad
via I2C expander, and reassigns roles between input devices.

---

## Hardware Summary

### Microcontroller
- **Arduino Uno R3** (ATmega328P, 5V logic, 16MHz)

### Motor (AC side)
- **HC-180W** — AC 220V universal (brush) motor from FY-180 winder
- Original carbon-pile rheostat foot pedal removed; replaced by Arduino-controlled
  TRIAC dimmer

### AC Speed Control (TRIAC dimmer — phase-angle method)
| Component | Role |
|---|---|
| **LTV4N35** (Lite-On 4N35) | Zero-cross detector optocoupler, CTR ~100% |
| **EL MOC3021** (Everlight) | TRIAC gate driver, non-zero-crossing |
| **BTA16-600B** | Power TRIAC 16A 600V TO-220 with heatsink |
| RC snubber 100Ω + 0.01µF/400V | Across BTA16 T1↔T2 to suppress inductive spikes |
| **Relay 5V 1ch** | Safety cutoff after target turns reached |
| Fuse 3A inline | AC line protection |
| Toggle switch 250VAC | Emergency stop in AC line (manual, before TRIAC) |

### Turn Counter (DC sensor side)
- **AS5600** magnetic encoder (I2C address `0x36`), 12-bit = 4096 positions/rev
- Diametrically magnetized magnet 6×2.5mm on spindle, 0.5–3mm air gap

### Traverse Guide (DC motor side)
- **NEMA17 stepper** (1.8°/step = 200 step/rev)
- **A4988 driver**, microstepping 1/16 → 3200 step/rev
- **T8 lead screw** pitch 2mm/rev → resolution = 0.000625 mm/step
- **MGN12 linear rail** 200mm with carriage
- 2× mechanical endstops (limit switches at both ends)
- Effective traverse range: 10–80mm (Humbucker default 68mm, single coil ~18mm)

### User Interface
- **LCD 16×2** with **PCF8574 I2C backpack** (address `0x27`)
- **4×4 Matrix Keypad** wired via **PCF8574 I2C GPIO module** (address `0x20`)
  - PCF8574 P0–P3 = ROW 1–4 of keypad
  - PCF8574 P4–P7 = COL 1–4 of keypad
- **KY-040 rotary encoder** (CLK, DT, SW direct to Uno pins)

### Power
- AC 220V → **PSU 12V 5A** → A4988 VMOT (stepper) and LM2596 input
- **LM2596 buck converter** 12V→5V → Arduino, LCD, AS5600, PCF8574, KY-040, relay

---

## Pin Assignment — Arduino Uno

| Pin | Direction | Connected to | Notes |
|---|---|---|---|
| D0 (RX) | — | reserved (USB Serial) | do not use |
| D1 (TX) | — | reserved (USB Serial) | do not use |
| D2 (INT0) | INPUT | LTV4N35 collector (via 10kΩ pull-up to 5V) | Zero-cross interrupt, RISING edge |
| D3 (PWM) | OUTPUT | MOC3021 anode via 330Ω | TRIAC fire pulse, 100µs HIGH |
| D4 | OUTPUT | Relay module IN | HIGH = relay ON = motor enabled |
| D5 (PWM) | OUTPUT | A4988 STEP | Step pulse |
| D6 (PWM) | OUTPUT | A4988 DIR | Direction (HIGH/LOW) |
| D7 | INPUT_PULLUP | Endstop LEFT (NO contact to GND) | LOW = triggered |
| D8 | INPUT_PULLUP | Endstop RIGHT (NO contact to GND) | LOW = triggered |
| D9 | INPUT_PULLUP | KY-040 CLK | encoder A |
| D10 | INPUT_PULLUP | KY-040 DT | encoder B |
| D11 | INPUT_PULLUP | KY-040 SW | push button |
| D12 | — | spare (future buzzer) | available |
| D13 | — | spare (on-board LED) | available |
| A0–A3 | — | spare | available |
| A4 (SDA) | I2C | shared bus | LCD + AS5600 + PCF8574 |
| A5 (SCL) | I2C | shared bus | shared |

### I2C Address Table
| Address | Device |
|---|---|
| `0x20` | PCF8574 GPIO module (keypad expander) |
| `0x27` | PCF8574 LCD backpack |
| `0x36` | AS5600 magnetic encoder (fixed in chip) |

---

## Input Device Roles — IMPORTANT

The three input devices have distinct, non-overlapping roles:

### KY-040 Rotary Encoder — Speed control only
- **Rotate** (any state): adjust AC motor speed in real-time, range 0–100%
- **Press**: START / STOP toggle (long-press 2s required as dead-man safety)

### 4×4 Keypad — Numeric entry for setpoints
- `0`–`9`: numeric input
- `*`: backspace / delete last digit
- `#`: confirm value / enter-exit menu
- `A`: select **Target Turns** field for AC motor
- `B`: select **Traverse Distance** field for DC motor (NEMA17)
- `C`: Reset turn counter to 0
- `D`: cycle Winding Mode (Precision / Scatter / Manual)

### Endstops + AS5600 — Sensors only (no user interaction)

---

## Software Requirements

### 1. AC Speed Control (Phase-angle dimmer)
- ISR on D2 (zero-cross, fires 100× per second at 50Hz AC)
- After zero-cross, delay `phase_delay` µs, then fire 100µs pulse on D3
- `phase_delay` range: ~1000µs (full speed) to ~9000µs (near stop)
- Speed value (0–100%) maps inversely to phase_delay
- Speed is settable via KY-040 rotation while running (real-time tweak)
- **Soft-stop**: ramp phase_delay from current → 9500µs over ~500ms,
  then open relay (D4 LOW)

### 2. Turn Counter
- Poll AS5600 via I2C every ~5ms, read 16-bit RAW_ANGLE register (0x0C)
- Track angle transitions to count full revolutions (handle 4095→0 rollover both
  directions — needed for if motor briefly reverses on stop)
- Compute RPM from time delta between revolutions
- On reaching `target_turns` → trigger soft-stop sequence
- Save current turn count to EEPROM every 100 turns for power-loss recovery

### 3. Traverse Guide
- **Homing on startup**: drive LEFT until endstop_L triggers, set position = 0,
  back off 1mm, treat as origin
- **During winding**: synchronize traverse step rate to spindle RPM
  - Steps per spindle rev = wire_diameter_mm / 0.000625
  - Default AWG 42 wire = 0.064mm → ~102 steps per spindle rev
- **At traverse limits**: decelerate, reverse direction with ramp profile
  (use AccelStepper, not instant flip — protects fine wire)
- **Scatter mode**: add ±random(0–0.03mm) offset per revolution for vintage tone
- **Configurable**: traverse width 10–80mm and start offset

### 4. UI — LCD 16×2 + Keypad

#### Main screen (winding or idle)
```
Line 1: RPM:450  [RUN]
Line 2: 4521/8000  75%
```
- During RUN: rotate KY-040 = adjust speed live, shown on line 2
- During IDLE: press any keypad key to enter setup mode
- Long-press KY-040 SW (2s) = START/STOP toggle

#### Setup mode (entered via keypad A or B)

**Press A — Set Target Turns:**
```
Line 1: Target Turns:
Line 2: > 8000_       
```
Type digits, press `#` to confirm, `*` to backspace.

**Press B — Set Traverse Distance:**
```
Line 1: Traverse mm:
Line 2: > 68_         
```
Same input pattern.

**Press C — Reset counter** (with confirmation):
```
Line 1: Reset count?
Line 2: # = YES * = NO
```

**Press D — Cycle winding mode:**
```
Line 1: Mode: SCATTER
Line 2: D=next #=save
```

### 5. Safety & State Machine

States: `IDLE` → `HOMING` → `READY` → `RUNNING` → `STOPPING` → `DONE`

- In `RUNNING`: monitor both endstops; trigger traverse reversal on hit
- On `STOPPING`: always ramp TRIAC down (~500ms), then open relay
- On power-up: restore last turn count from EEPROM, state = `IDLE`
- If zero-cross ISR stops firing for >100ms while RUNNING (motor stalled?),
  open relay immediately for safety

---

## Libraries to Use

| Library | Purpose | Author |
|---|---|---|
| `Wire.h` | I2C bus | built-in |
| `LiquidCrystal_I2C` | LCD over PCF8574 | Frank de Brabander |
| `Keypad` | 4×4 keypad scan | Mark Stanley & Alexander Brevig |
| `Keypad_I2C` | Run keypad over PCF8574 | Joe Young |
| `AS5600` | Magnetic encoder driver | Rob Tillaart |
| `AccelStepper` | Stepper motion with ramping | Mike McCauley |
| `EEPROM.h` | Save state | built-in |

---

## Key Timing Constraints

- Zero-cross ISR must complete in < 50µs — set a flag only, do work in main loop
- TRIAC fire pulse: 100µs HIGH on D3, then LOW
- LCD update: max every 200ms — never block zero-cross timing
- Keypad scan: poll every 50ms in main loop
- AS5600 poll: every 5ms via non-blocking millis() timer

---

## AC Safety Notes (must be enforced in code)

- TRIAC and motor side carry 220V — relay on D4 is the only DC-side hardware
  control path that can disconnect the motor
- Never fire TRIAC without zero-cross sync (prevents inductive voltage spike)
- Always perform soft-stop before opening relay (prevents inductive arc at
  relay contact)
- If zero-cross ISR loses signal while in RUNNING, immediately open relay and
  set state to STOPPING

---

## Suggested File Structure

```
fy180_winder/
├── fy180_winder.ino   # Main sketch: setup(), loop(), state machine
├── config.h           # Pin definitions, all default values, I2C addresses
├── ac_dimmer.h/.cpp   # TRIAC phase-angle control + zero-cross ISR + soft stop
├── turn_counter.h/.cpp # AS5600 I2C polling, rev counting, RPM, EEPROM save
├── traverse.h/.cpp    # AccelStepper traverse, homing, RPM-sync logic
└── ui.h/.cpp          # LCD output, keypad input, KY-040 input, menu state
```

---

## config.h — Starting Constants

```cpp
#ifndef CONFIG_H
#define CONFIG_H

// ---------- Pin Assignment ----------
#define PIN_ZERO_CROSS    2
#define PIN_TRIAC_FIRE    3
#define PIN_RELAY         4
#define PIN_STEP          5
#define PIN_DIR           6
#define PIN_ENDSTOP_L     7
#define PIN_ENDSTOP_R     8
#define PIN_ENC_CLK       9
#define PIN_ENC_DT        10
#define PIN_ENC_SW        11

// ---------- I2C Addresses ----------
#define I2C_LCD           0x27
#define I2C_KEYPAD        0x20
#define I2C_AS5600        0x36

// ---------- Stepper / Traverse ----------
#define STEPS_PER_REV     3200      // NEMA17 with 1/16 microstepping
#define MM_PER_REV        2.0       // T8 lead screw pitch
#define WIRE_DIAM_MM      0.064     // AWG 42
#define DEFAULT_TRAVERSE_MM   68.0  // Humbucker bobbin width
#define HOMING_BACKOFF_MM      1.0
#define MAX_TRAVERSE_MM       80.0
#define MIN_TRAVERSE_MM       10.0

// ---------- Winding ----------
#define DEFAULT_TARGET_TURNS  8000
#define MAX_TARGET_TURNS     15000
#define MIN_TARGET_TURNS       100
#define DEFAULT_MAX_SPEED_PCT   75

// ---------- TRIAC timing (50Hz AC = 10ms half-cycle = 10000us) ----------
#define AC_HALF_CYCLE_US  10000
#define TRIAC_PULSE_US      100
#define PHASE_MIN_US       1000   // full speed
#define PHASE_MAX_US       9000   // near stop
#define SOFT_STOP_MS        500   // ramp duration before relay open

// ---------- LCD ----------
#define LCD_COLS  16
#define LCD_ROWS   2
#define LCD_REFRESH_MS  200

// ---------- Keypad ----------
#define KEYPAD_ROWS  4
#define KEYPAD_COLS  4
#define KEYPAD_SCAN_MS  50

// ---------- AS5600 ----------
#define AS5600_POLL_MS    5
#define EEPROM_SAVE_EVERY 100   // turns

// ---------- Encoder Long-press ----------
#define LONG_PRESS_MS  2000

// ---------- EEPROM addresses ----------
#define EEPROM_ADDR_TURNS    0   // uint32_t = 4 bytes
#define EEPROM_ADDR_TARGET   4   // uint32_t
#define EEPROM_ADDR_TRAVERSE 8   // float = 4 bytes
#define EEPROM_ADDR_MODE    12   // uint8_t

#endif
```

---

## Implementation Order Suggestion

Build and verify one module at a time before integrating:

1. **`config.h`** + skeleton `fy180_winder.ino` (state enum, setup, empty loop)
2. **I2C scan utility** — confirm all 3 addresses respond
3. **`ui.h/.cpp`** — LCD greeting, keypad reads, encoder reads (no menus yet)
4. **`turn_counter.h/.cpp`** — AS5600 angle read, rev count, RPM calc
5. **`traverse.h/.cpp`** — A4988 step, endstop homing, manual position commands
6. **`ac_dimmer.h/.cpp`** — zero-cross ISR, TRIAC fire, soft-stop ramp
   (test with a 60W incandescent bulb FIRST, not the motor)
7. **Integrate state machine** in `fy180_winder.ino` connecting all modules
8. **End-to-end test** with motor at low target (e.g. 100 turns)

---

## Acceptance Tests

A working firmware should pass these tests:

- Power on → LCD shows greeting → enters HOMING → returns to IDLE main screen
- Press A, type `5000`, press `#` → LCD confirms target turns = 5000
- Press B, type `40`, press `#` → traverse width = 40mm
- Long-press KY-040 → state = RUNNING; motor starts at default speed
- Rotate KY-040 → speed % changes live, motor responds
- Counter increments visibly; traverse reverses at limits without overshoot
- Reaching target → soft-stop ramp visible (motor slows ~500ms) → relay click
  → state = DONE → LCD shows summary
- Power loss during RUN → on next boot, last count is restored from EEPROM
