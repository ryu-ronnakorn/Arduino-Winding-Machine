#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>

// ===== Pin Assignment (Arduino Uno R3) =====
#define PIN_ZERO_CROSS    2     // INT0 - LTV4N35 zero-cross
#define PIN_TRIAC_FIRE    3     // MOC3021 gate via 330R
#define PIN_RELAY         4     // Relay IN (HIGH = motor enabled)
#define PIN_STEP          5     // A4988 STEP
#define PIN_DIR           6     // A4988 DIR
#define PIN_ENDSTOP_L     7     // Limit switch LEFT (NO -> GND)
#define PIN_ENDSTOP_R     8     // Limit switch RIGHT (NO -> GND)
#define PIN_ENC_CLK       9     // KY-040 CLK
#define PIN_ENC_DT        10    // KY-040 DT
#define PIN_ENC_SW        11    // KY-040 SW

// ===== I2C Addresses =====
#define I2C_LCD           0x27  // PCF8574 LCD backpack
#define I2C_KEYPAD        0x20  // PCF8574 GPIO module (keypad expander)
#define I2C_AS5600        0x36  // AS5600 magnetic encoder (fixed)

// ===== Stepper / Traverse =====
#define STEPS_PER_REV     3200      // NEMA17 with 1/16 microstepping
#define MM_PER_REV        2.0f      // T8 lead screw pitch
#define STEPS_PER_MM      (STEPS_PER_REV / MM_PER_REV)   // 1600 steps/mm
#define MM_PER_STEP       (MM_PER_REV / STEPS_PER_REV)   // 0.000625 mm/step

#define WIRE_DIAM_MM          0.064f  // AWG 42
#define DEFAULT_TRAVERSE_MM   68.0f   // Humbucker bobbin width
#define HOMING_BACKOFF_MM     1.0f
#define MIN_TRAVERSE_MM       10.0f
#define MAX_TRAVERSE_MM       80.0f
#define TRAVERSE_START_OFFSET_MM 5.0f // Distance from LEFT endstop to winding start

#define STEPPER_MAX_SPEED       4000.0f   // steps/s
#define STEPPER_ACCEL           8000.0f   // steps/s^2
#define STEPPER_HOMING_SPEED    800.0f    // steps/s (slow approach)

// ===== Winding =====
#define DEFAULT_TARGET_TURNS  8000UL
#define MIN_TARGET_TURNS      100UL
#define MAX_TARGET_TURNS      15000UL
#define DEFAULT_MAX_SPEED_PCT 75
#define MIN_SPEED_PCT         0
#define MAX_SPEED_PCT         100

// ===== TRIAC timing (50 Hz AC = 10 ms half-cycle = 10000 us) =====
#define AC_HALF_CYCLE_US  10000
#define TRIAC_PULSE_US      100
#define PHASE_MIN_US       1000   // full speed
#define PHASE_MAX_US       9000   // near stop
#define PHASE_STOP_US      9500   // soft-stop end value
#define SOFT_STOP_MS        500   // ramp duration before relay open
#define ZCD_TIMEOUT_MS      100   // > 5 missed half-cycles = stalled

// ===== LCD =====
#define LCD_COLS         16
#define LCD_ROWS          2
#define LCD_REFRESH_MS  200

// ===== Keypad =====
#define KEYPAD_ROWS       4
#define KEYPAD_COLS       4
#define KEYPAD_SCAN_MS   50

// ===== KY-040 encoder =====
#define ENC_DEBOUNCE_US  800
#define BTN_DEBOUNCE_MS   20
#define LONG_PRESS_MS   2000
#define SPEED_STEP_PCT     2    // % change per encoder detent

// ===== AS5600 =====
#define AS5600_REG_RAW_ANGLE  0x0C
#define AS5600_POLL_MS           5
#define ANGLE_ROLLOVER_THR    2048    // half a revolution -> rollover
#define EEPROM_SAVE_EVERY      100    // turns

// ===== EEPROM layout =====
#define EEPROM_ADDR_TURNS    0      // uint32_t
#define EEPROM_ADDR_TARGET   4      // uint32_t
#define EEPROM_ADDR_TRAVERSE 8      // float
#define EEPROM_ADDR_MODE    12      // uint8_t
#define EEPROM_ADDR_MAGIC   16      // uint32_t (validity marker)
#define EEPROM_MAGIC_VALUE  0xF180ACDCUL

// ===== Winding modes =====
enum WindMode : uint8_t {
  MODE_PRECISION = 0,
  MODE_SCATTER   = 1,
  MODE_MANUAL    = 2,
};
#define MODE_COUNT 3
#define SCATTER_MAX_OFFSET_MM 0.03f

// ===== Machine state =====
enum MachineState : uint8_t {
  ST_BOOT = 0,
  ST_HOMING,
  ST_IDLE,
  ST_RUNNING,
  ST_STOPPING,
  ST_DONE,
  ST_FAULT,
};

// ===== Fault codes =====
enum FaultCode : uint8_t {
  FAULT_NONE = 0,
  FAULT_ZCD_LOST,
  FAULT_AS5600_MISSING,
  FAULT_HOMING_TIMEOUT,
};

// ===== Shared machine context =====
struct WinderContext {
  MachineState state;
  FaultCode    fault;

  uint32_t target_turns;
  float    traverse_mm;
  uint8_t  current_speed_pct;   // live speed, adjusted by KY-040 rotate
  WindMode mode;

  uint32_t state_entered_ms;
};

#endif // CONFIG_H
