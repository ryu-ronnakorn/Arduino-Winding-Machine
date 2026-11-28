# Firmware

Put the Arduino sketch here, e.g.:

```
firmware/
└── winding_machine/
    ├── winding_machine.ino   # setup() / loop(), state machine
    ├── config.h              # pin numbers, steps/mm, wire diameter
    ├── ui.cpp / ui.h         # LCD + keypad + rotary encoder
    ├── spindle.cpp / .h      # zero-cross ISR + TRIAC phase control
    ├── counter.cpp / .h      # AS5600 turn counting / RPM
    └── traverse.cpp / .h     # stepper traverse sync
```

You don't have to split it this way. A single `.ino` is fine. Splitting by function shows an interviewer that you structure code.

## Build

1. Open `winding_machine/winding_machine.ino` in Arduino IDE
2. Install the libraries: <!-- TODO: list -->
3. Board: **Arduino Uno**, upload

## Pin map

| Pin | Connected to |
|---|---|
| D2 | Zero-cross input (4N25) – INT0 |
| D? | TRIAC trigger (MOC3021) |
| D? / D? | A4988 STEP / DIR |
| A4 / A5 | I²C SDA / SCL (AS5600, LCD) |
| ... | Keypad rows/cols, rotary encoder |

<!-- TODO: fill with the real pins -->
