#include "turn_counter.h"
#include "config.h"
#include <Wire.h>
#include <EEPROM.h>

static uint32_t s_turns       = 0;
static uint32_t s_last_saved  = 0;
static uint16_t s_rpm         = 0;
static bool     s_present     = false;

static uint16_t s_last_angle  = 0;
static bool     s_have_prev   = false;
static int32_t  s_delta_accum = 0;   // signed sub-revolution accumulator

static uint32_t s_last_poll_ms = 0;
static uint32_t s_last_rev_us  = 0;

static volatile bool s_rev_event = false;  // forward revs only

// Read 12-bit raw angle. Returns 0xFFFF on I2C error.
static uint16_t as5600_read_angle() {
  Wire.beginTransmission(I2C_AS5600);
  Wire.write(AS5600_REG_RAW_ANGLE);
  if (Wire.endTransmission(false) != 0) return 0xFFFF;
  if (Wire.requestFrom((uint8_t)I2C_AS5600, (uint8_t)2) != 2) return 0xFFFF;
  uint16_t hi = Wire.read();
  uint16_t lo = Wire.read();
  return ((hi << 8) | lo) & 0x0FFF;
}

// Wrap signed delta into [-2048, +2047] so direction is preserved across rollover.
static inline int16_t wrap_delta(uint16_t now_a, uint16_t prev_a) {
  int16_t d = (int16_t)now_a - (int16_t)prev_a;
  if (d >  ANGLE_ROLLOVER_THR) d -= 4096;
  if (d < -ANGLE_ROLLOVER_THR) d += 4096;
  return d;
}

void TurnCounter_init(uint32_t restored_turns) {
  s_turns        = restored_turns;
  s_last_saved   = restored_turns;
  s_rpm          = 0;
  s_have_prev    = false;
  s_present      = false;
  s_delta_accum  = 0;
  s_last_poll_ms = 0;
  s_last_rev_us  = 0;
  s_rev_event    = false;
}

void TurnCounter_service() {
  uint32_t now = millis();
  if ((now - s_last_poll_ms) < AS5600_POLL_MS) return;
  s_last_poll_ms = now;

  uint16_t a = as5600_read_angle();
  if (a == 0xFFFF) {
    s_present = false;
    return;
  }
  s_present = true;

  if (!s_have_prev) {
    s_last_angle = a;
    s_have_prev  = true;
    return;
  }

  s_delta_accum += wrap_delta(a, s_last_angle);
  s_last_angle = a;

  // Forward turn(s) crossed
  while (s_delta_accum >= 4096) {
    s_delta_accum -= 4096;
    s_turns++;
    s_rev_event = true;

    uint32_t now_us = micros();
    if (s_last_rev_us != 0) {
      uint32_t dt = now_us - s_last_rev_us;
      if (dt > 0) {
        uint32_t rpm = 60000000UL / dt;
        if (rpm > 65535UL) rpm = 65535UL;
        s_rpm = (uint16_t)((s_rpm * 3 + rpm) / 4);  // EMA smoothing
      }
    }
    s_last_rev_us = now_us;

    if (s_turns - s_last_saved >= EEPROM_SAVE_EVERY) {
      EEPROM.put(EEPROM_ADDR_TURNS, s_turns);
      s_last_saved = s_turns;
    }
  }
  // Reverse rollover - decrement (motor briefly back-spinning on stop)
  while (s_delta_accum <= -4096) {
    s_delta_accum += 4096;
    if (s_turns > 0) s_turns--;
  }

  // RPM decay if spindle stalls (>500 ms since last forward rev)
  if (s_last_rev_us != 0 && (micros() - s_last_rev_us) > 500000UL) {
    s_rpm = 0;
  }
}

uint32_t TurnCounter_turns()   { return s_turns; }
uint16_t TurnCounter_rpm()     { return s_rpm; }
bool     TurnCounter_present() { return s_present; }

void TurnCounter_reset() {
  s_turns       = 0;
  s_last_saved  = 0;
  s_rpm         = 0;
  s_delta_accum = 0;
  s_have_prev   = false;
  s_last_rev_us = 0;
  s_rev_event   = false;
  EEPROM.put(EEPROM_ADDR_TURNS, s_turns);
}

bool TurnCounter_consume_rev_event() {
  if (s_rev_event) {
    s_rev_event = false;
    return true;
  }
  return false;
}

void TurnCounter_persist() {
  EEPROM.put(EEPROM_ADDR_TURNS, s_turns);
  s_last_saved = s_turns;
}
