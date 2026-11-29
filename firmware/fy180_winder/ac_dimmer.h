#ifndef AC_DIMMER_H
#define AC_DIMMER_H

#include <Arduino.h>

// TRIAC phase-angle dimmer for HC-180W AC universal motor.
//   LTV4N35  zero-cross  -> D2 (INT0, RISING)
//   MOC3021  TRIAC gate  -> D3 (active-high pulse)
//   Relay                -> D4 (HIGH = enabled)
//
// Zero-cross ISR is minimal (records timestamp + arms Timer1).
// Timer1 OCR1A fires the TRIAC; OCR1B clears it 100 us later.

void AC_init();

// Set output power 0-100% (maps inversely to phase delay).
void AC_set_speed_pct(uint8_t pct);
uint8_t AC_get_speed_pct();

// Begin a soft-stop ramp (~500 ms). Caller polls AC_soft_stop_done().
void AC_begin_soft_stop();
bool AC_soft_stop_done();

// Relay control. Always ramp down BEFORE opening relay on AC.
void AC_relay_on();
void AC_relay_off();
bool AC_is_relay_on();

// Hard cutoff (fault path) - immediately disables TRIAC and opens relay.
void AC_emergency_off();

// Diagnostics - last zero-cross timestamp (ms).
uint32_t AC_last_zcd_ms();

#endif // AC_DIMMER_H
