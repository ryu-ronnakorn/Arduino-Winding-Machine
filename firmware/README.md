# Firmware

```
firmware/
├── fy180_winder/          # main sketch, open fy180_winder.ino in Arduino IDE
│   ├── fy180_winder.ino   # state machine, EEPROM, faults
│   ├── config.h           # pins, I²C addresses, constants
│   ├── ac_dimmer.*        # zero-cross ISR, TRIAC phase control, soft-stop
│   ├── turn_counter.*     # AS5600 turn counting, RPM
│   ├── traverse.*         # stepper homing + spindle-synced traverse
│   └── ui.*               # LCD, I²C keypad, KY-040
└── tests/                 # one stand-alone sketch per device
```

## Build

1. Install the libraries (Arduino Library Manager): **LiquidCrystal_I2C** (Frank de Brabander), **Keypad** (Mark Stanley, Alexander Brevig), **Keypad_I2C** (Joe Young), **AS5600** (Rob Tillaart), **AccelStepper** (Mike McCauley)
2. Open `fy180_winder/fy180_winder.ino`
3. Board: **Arduino Uno**, upload

## Recommended test order

`test_i2c_scan` → `test_lcd` → `test_keypad` → `test_encoder` → `test_as5600` → `test_stepper` → `test_triac` (**60 W bulb, not the motor**) → `test_dimmer_full` / `test_dimmer_timer1_v2` → main firmware with a 100-turn target.

## Pin map

| Pin | Connected to |
|---|---|
| D2 (INT0) | Zero-cross, LTV4N35 collector, 10 kΩ pull-up |
| D3 | MOC3021 anode via 330 Ω (TRIAC fire, 100 µs pulse) |
| D4 | Relay IN (HIGH = motor enabled) |
| D5 / D6 | A4988 STEP / DIR |
| D7 / D8 | Endstop left / right (INPUT_PULLUP, LOW = hit) |
| D9 / D10 / D11 | KY-040 CLK / DT / SW |
| A4 / A5 | I²C SDA / SCL: LCD 0x27, keypad PCF8574 0x20, AS5600 0x36 |
