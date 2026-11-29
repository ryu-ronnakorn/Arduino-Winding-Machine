#ifndef UI_H
#define UI_H

#include <Arduino.h>
#include "config.h"

// LCD 16x2 (PCF8574 @ 0x27) + 4x4 keypad (PCF8574 @ 0x20) + KY-040 encoder.
//
// Roles:
//   KY-040 rotate     -> live AC speed adjust (any state)
//   KY-040 long-press -> START/STOP toggle (2s dead-man)
//   Keypad A          -> set Target Turns (numeric entry)
//   Keypad B          -> set Traverse mm (numeric entry)
//   Keypad C          -> Reset turn counter (with confirm)
//   Keypad D          -> Cycle winding mode
//   0-9               -> digits
//   *                 -> backspace / cancel
//   #                 -> confirm

typedef void (*UI_StartStopCb)();
typedef void (*UI_SpeedDeltaCb)(int8_t delta_pct);
typedef void (*UI_SettingsChangedCb)();
typedef void (*UI_ResetCounterCb)();

void UI_init(WinderContext* ctx);

void UI_set_callbacks(UI_StartStopCb on_start_stop,
                      UI_SpeedDeltaCb on_speed_delta,
                      UI_SettingsChangedCb on_settings_changed,
                      UI_ResetCounterCb on_reset_counter);

void UI_service();

// Latched signal: '#' while in FAULT to clear and return to IDLE.
bool UI_fault_clear_requested();

// Force a redraw on next service tick (e.g. after state change in main).
void UI_request_redraw();

#endif // UI_H
