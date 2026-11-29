#include "ui.h"
#include "config.h"
#include "ac_dimmer.h"
#include "turn_counter.h"

#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <Keypad.h>
#include <Keypad_I2C.h>

// ===== Hardware objects =====
static LiquidCrystal_I2C s_lcd(I2C_LCD, LCD_COLS, LCD_ROWS);

static char s_keymap[KEYPAD_ROWS][KEYPAD_COLS] = {
  {'1','2','3','A'},
  {'4','5','6','B'},
  {'7','8','9','C'},
  {'*','0','#','D'},
};
static byte s_row_pins[KEYPAD_ROWS] = {0, 1, 2, 3};   // PCF8574 P0..P3
static byte s_col_pins[KEYPAD_COLS] = {4, 5, 6, 7};   // PCF8574 P4..P7

static Keypad_I2C s_kpd(makeKeymap(s_keymap),
                        s_row_pins, s_col_pins,
                        KEYPAD_ROWS, KEYPAD_COLS,
                        I2C_KEYPAD);

// ===== Module state =====
static WinderContext* s_ctx = nullptr;

static UI_StartStopCb       cb_start_stop = nullptr;
static UI_SpeedDeltaCb      cb_speed_delta = nullptr;
static UI_SettingsChangedCb cb_settings    = nullptr;
static UI_ResetCounterCb    cb_reset       = nullptr;

// ===== Encoder (polled — D9 is not a hardware-interrupt pin on Uno) =====
static int8_t s_enc_delta = 0;

static void poll_encoder() {
  static uint8_t  last_clk = 1;
  static uint32_t last_us  = 0;
  uint8_t clk = digitalRead(PIN_ENC_CLK);
  if (clk == last_clk) return;
  last_clk = clk;
  if (clk != LOW) return;  // act only on falling edge of CLK

  uint32_t now = micros();
  if ((now - last_us) < ENC_DEBOUNCE_US) return;
  last_us = now;

  uint8_t dt = digitalRead(PIN_ENC_DT);
  s_enc_delta += dt ? -1 : +1;
}

static int8_t consume_delta() {
  int8_t d = s_enc_delta;
  s_enc_delta = 0;
  return d;
}

// ===== Encoder push-button =====
static bool     s_btn_pressed    = false;
static uint32_t s_btn_down_ms    = 0;
static bool     s_btn_long_fired = false;
static bool     s_short_press    = false;
static bool     s_long_press     = false;
static bool     s_fault_clear_req = false;

static void poll_button() {
  static uint32_t last_change = 0;
  static bool     last_raw    = HIGH;
  bool raw = digitalRead(PIN_ENC_SW);
  uint32_t now = millis();
  if (raw != last_raw) {
    last_raw = raw;
    last_change = now;
    return;
  }
  if ((now - last_change) < BTN_DEBOUNCE_MS) return;

  if (raw == LOW && !s_btn_pressed) {
    s_btn_pressed    = true;
    s_btn_down_ms    = now;
    s_btn_long_fired = false;
  } else if (raw == HIGH && s_btn_pressed) {
    s_btn_pressed = false;
    if (!s_btn_long_fired) s_short_press = true;
  } else if (raw == LOW && s_btn_pressed && !s_btn_long_fired) {
    if ((now - s_btn_down_ms) >= LONG_PRESS_MS) {
      s_long_press     = true;
      s_btn_long_fired = true;
    }
  }
}

// ===== Screen state =====
enum UiScreen : uint8_t {
  SCR_BOOT = 0,
  SCR_HOMING,
  SCR_MAIN,
  SCR_INPUT_TURNS,
  SCR_INPUT_TRAVERSE,
  SCR_RESET_CONFIRM,
  SCR_MODE_SELECT,
  SCR_FAULT,
};

static UiScreen s_screen = SCR_BOOT;
static bool     s_force_redraw = true;
static MachineState s_last_state = ST_BOOT;
static uint32_t s_last_draw_ms = 0;
static uint32_t s_last_keypad_ms = 0;

// Numeric input buffer (max 5 digits = 99999)
static char    s_input_buf[6] = {0};
static uint8_t s_input_len    = 0;

// Mode being edited (committed on '#')
static WindMode s_edit_mode = MODE_PRECISION;

static void input_clear() { s_input_len = 0; s_input_buf[0] = '\0'; }
static void input_push(char c) {
  if (s_input_len < 5) {
    s_input_buf[s_input_len++] = c;
    s_input_buf[s_input_len] = '\0';
  }
}
static void input_pop() {
  if (s_input_len > 0) s_input_buf[--s_input_len] = '\0';
}

static const char* mode_name(WindMode m) {
  switch (m) {
    case MODE_PRECISION: return "PRECISION";
    case MODE_SCATTER:   return "SCATTER  ";
    case MODE_MANUAL:    return "MANUAL   ";
  }
  return "?";
}

static const char* state_tag(MachineState st) {
  switch (st) {
    case ST_BOOT:     return "BOOT";
    case ST_HOMING:   return "HOME";
    case ST_IDLE:     return "IDLE";
    case ST_RUNNING:  return "RUN ";
    case ST_STOPPING: return "STOP";
    case ST_DONE:     return "DONE";
    case ST_FAULT:    return "FALT";
  }
  return "????";
}

// ===== Drawing =====
static void lcd_print_line(uint8_t row, const char* s) {
  s_lcd.setCursor(0, row);
  uint8_t i = 0;
  while (s[i] && i < LCD_COLS) { s_lcd.print(s[i]); i++; }
  while (i < LCD_COLS) { s_lcd.print(' '); i++; }
}

static void draw_main() {
  char buf[LCD_COLS + 1];
  // Line 1: "RPM:450  [RUN] "
  snprintf(buf, sizeof(buf), "RPM:%-4u [%s]", TurnCounter_rpm(), state_tag(s_ctx->state));
  lcd_print_line(0, buf);

  // Line 2: "4521/8000  75%"
  uint32_t turns = TurnCounter_turns();
  uint32_t target = s_ctx->target_turns;
  uint8_t spd = s_ctx->current_speed_pct;
  snprintf(buf, sizeof(buf), "%lu/%lu %u%%", (unsigned long)turns, (unsigned long)target, spd);
  // Left-align, pad with spaces to 16 cols
  lcd_print_line(1, buf);
}

static void draw_homing() {
  lcd_print_line(0, "Homing...");
  lcd_print_line(1, "");
}

static void draw_input_turns() {
  char buf[LCD_COLS + 1];
  lcd_print_line(0, "Target Turns:");
  if (s_input_len == 0) {
    snprintf(buf, sizeof(buf), "> %lu_", (unsigned long)s_ctx->target_turns);
  } else {
    snprintf(buf, sizeof(buf), "> %s_", s_input_buf);
  }
  lcd_print_line(1, buf);
}

static void draw_input_traverse() {
  char buf[LCD_COLS + 1];
  lcd_print_line(0, "Traverse mm:");
  if (s_input_len == 0) {
    snprintf(buf, sizeof(buf), "> %d_", (int)(s_ctx->traverse_mm + 0.5f));
  } else {
    snprintf(buf, sizeof(buf), "> %s_", s_input_buf);
  }
  lcd_print_line(1, buf);
}

static void draw_reset_confirm() {
  lcd_print_line(0, "Reset count?");
  lcd_print_line(1, "# = YES * = NO");
}

static void draw_mode_select() {
  char buf[LCD_COLS + 1];
  snprintf(buf, sizeof(buf), "Mode: %s", mode_name(s_edit_mode));
  lcd_print_line(0, buf);
  lcd_print_line(1, "D=next #=save");
}

static void draw_fault() {
  const char* msg = "FAULT";
  switch (s_ctx->fault) {
    case FAULT_ZCD_LOST:       msg = "FAULT: ZCD lost"; break;
    case FAULT_AS5600_MISSING: msg = "FAULT: encoder";  break;
    case FAULT_HOMING_TIMEOUT: msg = "FAULT: homing";   break;
    default: break;
  }
  lcd_print_line(0, msg);
  lcd_print_line(1, "press # to clr");
}

static void draw_boot() {
  lcd_print_line(0, "FY-180 winder");
  lcd_print_line(1, "booting...");
}

static void redraw_now() {
  switch (s_screen) {
    case SCR_BOOT:           draw_boot(); break;
    case SCR_HOMING:         draw_homing(); break;
    case SCR_MAIN:           draw_main(); break;
    case SCR_INPUT_TURNS:    draw_input_turns(); break;
    case SCR_INPUT_TRAVERSE: draw_input_traverse(); break;
    case SCR_RESET_CONFIRM:  draw_reset_confirm(); break;
    case SCR_MODE_SELECT:    draw_mode_select(); break;
    case SCR_FAULT:          draw_fault(); break;
  }
}

// ===== Auto screen-switching driven by machine state =====
static void sync_screen_to_state() {
  MachineState st = s_ctx->state;
  if (st == s_last_state) return;
  s_last_state = st;
  s_force_redraw = true;

  // Auto-jump on important state changes
  if (st == ST_FAULT) {
    s_screen = SCR_FAULT;
    return;
  }
  if (st == ST_HOMING) {
    s_screen = SCR_HOMING;
    return;
  }
  // Returning to IDLE/RUNNING/STOPPING/DONE from a transient screen:
  // if currently on a setup screen, leave it; otherwise show MAIN.
  if (s_screen == SCR_BOOT || s_screen == SCR_HOMING || s_screen == SCR_FAULT) {
    s_screen = SCR_MAIN;
  }
}

// ===== Key handling =====
static void commit_turns_input() {
  if (s_input_len == 0) return;
  uint32_t v = strtoul(s_input_buf, nullptr, 10);
  if (v < MIN_TARGET_TURNS) v = MIN_TARGET_TURNS;
  if (v > MAX_TARGET_TURNS) v = MAX_TARGET_TURNS;
  s_ctx->target_turns = v;
  if (cb_settings) cb_settings();
}

static void commit_traverse_input() {
  if (s_input_len == 0) return;
  long v = strtol(s_input_buf, nullptr, 10);
  if (v < (long)MIN_TRAVERSE_MM) v = (long)MIN_TRAVERSE_MM;
  if (v > (long)MAX_TRAVERSE_MM) v = (long)MAX_TRAVERSE_MM;
  s_ctx->traverse_mm = (float)v;
  if (cb_settings) cb_settings();
}

static void enter_screen(UiScreen s) {
  s_screen = s;
  s_force_redraw = true;
  if (s == SCR_INPUT_TURNS || s == SCR_INPUT_TRAVERSE) input_clear();
  if (s == SCR_MODE_SELECT) s_edit_mode = s_ctx->mode;
}

// Keypad shortcut: A/B/C/D switch screens from anywhere except FAULT.
static bool route_field_select(char key) {
  if (s_ctx->state == ST_RUNNING) return false; // settings locked while running
  switch (key) {
    case 'A': enter_screen(SCR_INPUT_TURNS);    return true;
    case 'B': enter_screen(SCR_INPUT_TRAVERSE); return true;
    case 'C': enter_screen(SCR_RESET_CONFIRM);  return true;
    case 'D': enter_screen(SCR_MODE_SELECT);    return true;
  }
  return false;
}

static void handle_key_main(char k) {
  route_field_select(k);
}

static void handle_key_input_turns(char k) {
  if (k >= '0' && k <= '9') { input_push(k); s_force_redraw = true; return; }
  if (k == '*') { input_pop(); s_force_redraw = true; return; }
  if (k == '#') { commit_turns_input(); enter_screen(SCR_MAIN); return; }
  route_field_select(k);
}

static void handle_key_input_traverse(char k) {
  if (k >= '0' && k <= '9') { input_push(k); s_force_redraw = true; return; }
  if (k == '*') { input_pop(); s_force_redraw = true; return; }
  if (k == '#') { commit_traverse_input(); enter_screen(SCR_MAIN); return; }
  route_field_select(k);
}

static void handle_key_reset_confirm(char k) {
  if (k == '#') {
    if (cb_reset) cb_reset();
    enter_screen(SCR_MAIN);
    return;
  }
  if (k == '*') { enter_screen(SCR_MAIN); return; }
  route_field_select(k);
}

static void handle_key_mode_select(char k) {
  if (k == 'D') {
    s_edit_mode = (WindMode)(((uint8_t)s_edit_mode + 1) % MODE_COUNT);
    s_force_redraw = true;
    return;
  }
  if (k == '#') {
    s_ctx->mode = s_edit_mode;
    if (cb_settings) cb_settings();
    enter_screen(SCR_MAIN);
    return;
  }
  if (k == '*') { enter_screen(SCR_MAIN); return; }
  if (k == 'A' || k == 'B' || k == 'C') route_field_select(k);
}

static void handle_key_fault(char k) {
  if (k == '#') s_fault_clear_req = true;
}

static void dispatch_key(char k) {
  switch (s_screen) {
    case SCR_MAIN:           handle_key_main(k); break;
    case SCR_INPUT_TURNS:    handle_key_input_turns(k); break;
    case SCR_INPUT_TRAVERSE: handle_key_input_traverse(k); break;
    case SCR_RESET_CONFIRM:  handle_key_reset_confirm(k); break;
    case SCR_MODE_SELECT:    handle_key_mode_select(k); break;
    case SCR_FAULT:          handle_key_fault(k); break;
    default: break;
  }
}

// ===== Public API =====
void UI_init(WinderContext* ctx) {
  s_ctx = ctx;

  pinMode(PIN_ENC_CLK, INPUT_PULLUP);
  pinMode(PIN_ENC_DT,  INPUT_PULLUP);
  pinMode(PIN_ENC_SW,  INPUT_PULLUP);

  s_kpd.begin();

  s_lcd.init();
  s_lcd.backlight();
  s_lcd.clear();
  s_screen = SCR_BOOT;
  draw_boot();
  s_last_state = ctx->state;
}

void UI_set_callbacks(UI_StartStopCb on_start_stop,
                      UI_SpeedDeltaCb on_speed_delta,
                      UI_SettingsChangedCb on_settings_changed,
                      UI_ResetCounterCb on_reset_counter) {
  cb_start_stop  = on_start_stop;
  cb_speed_delta = on_speed_delta;
  cb_settings    = on_settings_changed;
  cb_reset       = on_reset_counter;
}

void UI_service() {
  uint32_t now = millis();

  // 1) Encoder rotation -> live speed delta (any state, only meaningful in RUNNING)
  poll_encoder();
  int8_t d = consume_delta();
  if (d != 0 && cb_speed_delta) cb_speed_delta(d * SPEED_STEP_PCT);

  // 2) Encoder push button (debounced + long-press)
  poll_button();
  bool sp = s_short_press; s_short_press = false;
  bool lp = s_long_press;  s_long_press  = false;
  (void)sp;  // reserved for future short-press use
  if (lp && cb_start_stop) cb_start_stop();

  // 3) Keypad scan (rate-limited)
  if ((now - s_last_keypad_ms) >= KEYPAD_SCAN_MS) {
    s_last_keypad_ms = now;
    char k = s_kpd.getKey();
    if (k != NO_KEY) dispatch_key(k);
  }

  // 4) Track machine-state changes for screen auto-switching
  sync_screen_to_state();

  // 5) Refresh LCD (rate-limited; force on screen change)
  if (s_force_redraw || (now - s_last_draw_ms) >= LCD_REFRESH_MS) {
    s_last_draw_ms = now;
    s_force_redraw = false;
    redraw_now();
  }
}

bool UI_fault_clear_requested() {
  bool r = s_fault_clear_req;
  s_fault_clear_req = false;
  return r;
}

void UI_request_redraw() { s_force_redraw = true; }
