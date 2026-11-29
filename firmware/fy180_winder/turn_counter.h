#ifndef TURN_COUNTER_H
#define TURN_COUNTER_H

#include <Arduino.h>

// AS5600 magnetic encoder polling, turn counting, and RPM calculation.
// Reads the 12-bit RAW_ANGLE register and accumulates signed delta to
// detect both forward and reverse rollovers (motor may briefly back-spin
// during stop). Persists turn count to EEPROM every EEPROM_SAVE_EVERY turns.

void TurnCounter_init(uint32_t restored_turns);

// Call frequently from loop(). Polls AS5600 every AS5600_POLL_MS,
// updates turn count, RPM, and persists to EEPROM every 100 turns.
void TurnCounter_service();

uint32_t TurnCounter_turns();
uint16_t TurnCounter_rpm();
bool     TurnCounter_present();   // true if AS5600 last responded

void TurnCounter_reset();         // counter -> 0, also persists

// One-shot event: returns true once per completed forward revolution and clears.
// Used by the main loop to drive traverse stepping.
bool TurnCounter_consume_rev_event();

// Persist current turn count to EEPROM immediately.
void TurnCounter_persist();

#endif // TURN_COUNTER_H
