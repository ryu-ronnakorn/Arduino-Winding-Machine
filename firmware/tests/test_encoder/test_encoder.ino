// ============================================================
// TEST 4 — KY-040 Rotary Encoder + Push Button
//   CLK -> D9   DT -> D10   SW -> D11
//
// Tests:
//   - Rotation: increment/decrement a speed counter 0-100%
//   - Button: short press and long press (2 s) detection
//   - Debounce: rapid spin should NOT produce double counts
//
// No extra library required — fully polled.
// Upload, open Serial Monitor at 115200 baud.
// PASS: rotation changes value cleanly, short/long press
//       reported distinctly with no phantom events.
// ============================================================

#include <Wire.h>
#include <LiquidCrystal_I2C.h>

#define PIN_CLK  9
#define PIN_DT  10
#define PIN_SW  11

#define I2C_LCD        0x27
#define LCD_COLS       16
#define LCD_ROWS        2

#define ENC_DEBOUNCE_US  800UL
#define BTN_DEBOUNCE_MS   20UL
#define LONG_PRESS_MS   2000UL
#define LCD_REFRESH_MS   150UL

LiquidCrystal_I2C lcd(I2C_LCD, LCD_COLS, LCD_ROWS);

// ── helpers ──────────────────────────────────────────────────
static void lcd_line(uint8_t row, const char* s) {
  char buf[LCD_COLS + 1];
  uint8_t i = 0;
  for (; s[i] && i < LCD_COLS; i++) buf[i] = s[i];
  for (; i < LCD_COLS; i++) buf[i] = ' ';
  buf[LCD_COLS] = '\0';
  lcd.setCursor(0, row);
  lcd.print(buf);
}

// ── Encoder (polled — D9 is not INT0/1 on Uno) ───────────────
static int16_t  s_speed_pct  = 50;   // 0–100
static int8_t   s_enc_delta  = 0;    // since last display refresh
static uint32_t s_enc_last_us = 0;

void poll_encoder() {
  static uint8_t last_clk = HIGH;
  uint8_t clk = digitalRead(PIN_CLK);
  if (clk == last_clk) return;
  last_clk = clk;
  if (clk != LOW) return;                      // falling edge only

  uint32_t now = micros();
  if (now - s_enc_last_us < ENC_DEBOUNCE_US) return;
  s_enc_last_us = now;

  int8_t step = digitalRead(PIN_DT) ? -1 : +1;
  s_enc_delta += step;
  s_speed_pct  += step;
  if (s_speed_pct < 0)   s_speed_pct = 0;
  if (s_speed_pct > 100) s_speed_pct = 100;

  Serial.print(F("ENC  dir:")); Serial.print(step > 0 ? '+' : '-');
  Serial.print(F("  speed:")); Serial.println(s_speed_pct);
}

// ── Button (debounced + long-press) ───────────────────────────
static bool     s_btn_pressed    = false;
static uint32_t s_btn_down_ms    = 0;
static bool     s_btn_long_fired = false;
static bool     s_short_press    = false;
static bool     s_long_press     = false;
static uint16_t s_short_count    = 0;
static uint16_t s_long_count     = 0;

void poll_button() {
  static bool     last_raw  = HIGH;
  static uint32_t last_chg  = 0;
  bool     raw = digitalRead(PIN_SW);
  uint32_t now = millis();

  if (raw != last_raw) { last_raw = raw; last_chg = now; return; }
  if (now - last_chg < BTN_DEBOUNCE_MS) return;

  if (raw == LOW && !s_btn_pressed) {
    s_btn_pressed    = true;
    s_btn_down_ms    = now;
    s_btn_long_fired = false;
  } else if (raw == HIGH && s_btn_pressed) {
    s_btn_pressed = false;
    if (!s_btn_long_fired) { s_short_press = true; s_short_count++; }
  } else if (raw == LOW && s_btn_pressed && !s_btn_long_fired) {
    if (now - s_btn_down_ms >= LONG_PRESS_MS) {
      s_long_press     = true;
      s_btn_long_fired = true;
      s_long_count++;
    }
  }
}

// ── Display ───────────────────────────────────────────────────
static uint32_t s_last_draw = 0;

void update_display() {
  char l0[LCD_COLS + 1];
  char l1[LCD_COLS + 1];

  // Line 0: speed + accumulated delta since last refresh
  snprintf(l0, sizeof(l0), "Speed: %3d%%  d:%+d", s_speed_pct, s_enc_delta);
  s_enc_delta = 0;

  // Line 1: press counts + hold indicator
  const char* hold_str = "    ";
  if (s_btn_pressed) {
    hold_str = (millis() - s_btn_down_ms >= LONG_PRESS_MS) ? "LONG" : "hold";
  }
  snprintf(l1, sizeof(l1), "S:%-3u L:%-3u %s", s_short_count, s_long_count, hold_str);

  lcd_line(0, l0);
  lcd_line(1, l1);
}

// ── setup / loop ─────────────────────────────────────────────
void setup() {
  Serial.begin(115200);
  while (!Serial) {}

  Wire.begin();
  Wire.setClock(400000);

  pinMode(PIN_CLK, INPUT_PULLUP);
  pinMode(PIN_DT,  INPUT_PULLUP);
  pinMode(PIN_SW,  INPUT_PULLUP);

  lcd.init();
  lcd.backlight();
  lcd_line(0, "Encoder test");
  lcd_line(1, "rotate + press");

  Serial.println(F("=== Encoder Test ==="));
  Serial.println(F("Rotate -> speed 0-100%  |  Short press  |  Long press 2s"));
}

void loop() {
  poll_encoder();
  poll_button();

  if (s_short_press) {
    s_short_press = false;
    Serial.print(F("SHORT PRESS #")); Serial.println(s_short_count);
  }
  if (s_long_press) {
    s_long_press = false;
    Serial.print(F("LONG  PRESS #")); Serial.println(s_long_count);
    Serial.println(F("  -> START/STOP would trigger here"));
  }

  if (millis() - s_last_draw >= LCD_REFRESH_MS) {
    s_last_draw = millis();
    update_display();
  }
}
