// FY-180 Humbucker Winding Machine - Main Sketch (v2)
// Arduino Uno R3 (ATmega328P)
//
// Modules:
//   ac_dimmer    - TRIAC phase-angle, zero-cross sync, soft-stop
//   turn_counter - AS5600 polling, RPM, EEPROM persistence
//   traverse     - NEMA17 + A4988 + endstop homing, RPM sync
//   ui           - LCD 16x2, 4x4 keypad on PCF8574, KY-040 encoder

#include <Arduino.h>
#include <Wire.h>
#include <EEPROM.h>

#include "config.h"
#include "ac_dimmer.h"
#include "turn_counter.h"
#include "traverse.h"
#include "ui.h"

static WinderContext ctx;

// ===== EEPROM helpers =====
static void eeprom_load_settings() {
  uint32_t magic;
  EEPROM.get(EEPROM_ADDR_MAGIC, magic);
  if (magic != EEPROM_MAGIC_VALUE) {
    // First boot - write defaults
    ctx.target_turns = DEFAULT_TARGET_TURNS;
    ctx.traverse_mm  = DEFAULT_TRAVERSE_MM;
    ctx.mode         = MODE_PRECISION;
    EEPROM.put(EEPROM_ADDR_TARGET,   ctx.target_turns);
    EEPROM.put(EEPROM_ADDR_TRAVERSE, ctx.traverse_mm);
    EEPROM.put(EEPROM_ADDR_MODE,     (uint8_t)ctx.mode);
    uint32_t zero = 0;
    EEPROM.put(EEPROM_ADDR_TURNS, zero);
    EEPROM.put(EEPROM_ADDR_MAGIC, (uint32_t)EEPROM_MAGIC_VALUE);
    return;
  }
  EEPROM.get(EEPROM_ADDR_TARGET,   ctx.target_turns);
  EEPROM.get(EEPROM_ADDR_TRAVERSE, ctx.traverse_mm);
  uint8_t mode;
  EEPROM.get(EEPROM_ADDR_MODE, mode);
  ctx.mode = (WindMode)((mode < MODE_COUNT) ? mode : MODE_PRECISION);

  if (ctx.target_turns < MIN_TARGET_TURNS || ctx.target_turns > MAX_TARGET_TURNS)
    ctx.target_turns = DEFAULT_TARGET_TURNS;
  if (ctx.traverse_mm < MIN_TRAVERSE_MM || ctx.traverse_mm > MAX_TRAVERSE_MM)
    ctx.traverse_mm = DEFAULT_TRAVERSE_MM;
}

static void eeprom_save_settings() {
  EEPROM.put(EEPROM_ADDR_TARGET,   ctx.target_turns);
  EEPROM.put(EEPROM_ADDR_TRAVERSE, ctx.traverse_mm);
  EEPROM.put(EEPROM_ADDR_MODE,     (uint8_t)ctx.mode);
}

// ===== State transitions =====
static void enter_state(MachineState s) {
  ctx.state = s;
  ctx.state_entered_ms = millis();
}

static void enter_fault(FaultCode f) {
  ctx.fault = f;
  AC_emergency_off();
  Traverse_stop();
  enter_state(ST_FAULT);
}

// Begin a wind: relay on, motor running, traverse pattern active.
static void begin_run() {
  ctx.current_speed_pct = DEFAULT_MAX_SPEED_PCT;
  AC_set_speed_pct(ctx.current_speed_pct);
  AC_relay_on();
  Traverse_start_winding(ctx.traverse_mm, ctx.mode);
  enter_state(ST_RUNNING);
}

static void begin_stop() {
  AC_begin_soft_stop();
  Traverse_stop();
  enter_state(ST_STOPPING);
}

// ===== UI callbacks =====
static void on_ui_start_stop() {
  switch (ctx.state) {
    case ST_IDLE:
      begin_run();
      break;
    case ST_DONE:
      // Auto-reset counter and start next coil
      TurnCounter_reset();
      begin_run();
      break;
    case ST_RUNNING:
      begin_stop();
      break;
    default:
      break;
  }
}

static void on_ui_speed_delta(int8_t delta_pct) {
  // Only meaningful while running. Live tweak inside [0, 100].
  if (ctx.state != ST_RUNNING) return;
  int v = (int)ctx.current_speed_pct + delta_pct;
  if (v < MIN_SPEED_PCT) v = MIN_SPEED_PCT;
  if (v > MAX_SPEED_PCT) v = MAX_SPEED_PCT;
  ctx.current_speed_pct = (uint8_t)v;
  AC_set_speed_pct(ctx.current_speed_pct);
}

static void on_ui_settings_changed() {
  eeprom_save_settings();
}

static void on_ui_reset_counter() {
  TurnCounter_reset();
}

// ===== Setup =====
void setup() {
  Serial.begin(115200);

  Wire.begin();
  Wire.setClock(400000);  // 400 kHz fast-mode I2C

  eeprom_load_settings();

  // Restore persisted turn count for power-loss recovery
  uint32_t saved_turns;
  EEPROM.get(EEPROM_ADDR_TURNS, saved_turns);
  if (saved_turns > ctx.target_turns) saved_turns = 0;

  ctx.fault = FAULT_NONE;
  ctx.current_speed_pct = DEFAULT_MAX_SPEED_PCT;
  ctx.state = ST_BOOT;

  AC_init();
  TurnCounter_init(saved_turns);
  Traverse_init();
  UI_init(&ctx);

  UI_set_callbacks(on_ui_start_stop, on_ui_speed_delta,
                   on_ui_settings_changed, on_ui_reset_counter);

  // Auto-home at boot
  enter_state(ST_HOMING);
  Traverse_start_homing();
}

// ===== Main loop =====
void loop() {
  const uint32_t now = millis();

  // Always service hardware modules
  TurnCounter_service();
  Traverse_service();
  UI_service();

  // ZCD watchdog: if relay is on and no zero-cross seen recently, fault.
  if (AC_is_relay_on() && (now - AC_last_zcd_ms()) > ZCD_TIMEOUT_MS) {
    enter_fault(FAULT_ZCD_LOST);
  }

  switch (ctx.state) {
    case ST_BOOT:
      // setup() transitions out; nothing to do.
      break;

    case ST_HOMING:
      if (Traverse_homing_done()) {
        enter_state(ST_IDLE);
      } else if ((now - ctx.state_entered_ms) > 30000UL) {
        enter_fault(FAULT_HOMING_TIMEOUT);
      }
      break;

    case ST_IDLE:
      // Awaiting user start (long-press) or settings input via keypad.
      break;

    case ST_RUNNING: {
      // Drive traverse one wire-pitch on each completed forward rev.
      if (TurnCounter_consume_rev_event()) {
        Traverse_on_spindle_rev();
      }
      // Auto-stop on target reached
      if (TurnCounter_turns() >= ctx.target_turns) {
        begin_stop();
      }
      break;
    }

    case ST_STOPPING:
      if (AC_soft_stop_done()) {
        AC_relay_off();
        TurnCounter_persist();
        if (TurnCounter_turns() >= ctx.target_turns) enter_state(ST_DONE);
        else                                         enter_state(ST_IDLE);
      }
      break;

    case ST_DONE:
      // Latched. User: long-press to start next coil (auto-resets), or
      // press 'C' to reset counter manually, then long-press to start.
      break;

    case ST_FAULT:
      if (UI_fault_clear_requested()) {
        ctx.fault = FAULT_NONE;
        // Re-home before going idle: traverse position may be unknown.
        enter_state(ST_HOMING);
        Traverse_start_homing();
      }
      break;
  }
}
