// ============================================================
// TEST 7 — TRIAC Phase-Angle Dimmer + Zero-Cross Detector
//   ZCD (LTV4N35) -> D2 (INT0, RISING)
//   TRIAC fire (MOC3021) -> D3 (100µs pulse)
//   Relay -> D4 (HIGH = motor/bulb enabled)
//
// !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
// !! DANGER — 220V AC is present. Use a 60W incandescent   !!
// !! bulb as the LOAD first. Do NOT connect the motor.     !!
// !! Build and verify on LOW bench voltage before mains.   !!
// !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
//
// Tests:
//   A: ZCD only — count zero-crossings, verify ~100/s at 50 Hz
//   B: Relay ON + full brightness (TRIAC fires early = 100%)
//   C: Relay ON + dim (TRIAC fires late = ~30%)
//   D: Soft-stop ramp from current speed to near-off over 500ms
//
// KY-040 rotate: live adjust brightness 0-100%
// KY-040 long-press (2s): toggle relay ON/OFF
//
// LCD / Serial: show phase_delay, speed %, ZCD rate, relay state
//
// Requires: LiquidCrystal_I2C, Keypad, Keypad_I2C
// Upload, open Serial Monitor at 115200 baud.
// PASS: ZCD count ~100/s, bulb dims smoothly with encoder,
//       relay click audible on toggle, ramp visible ~500ms.
// ============================================================

#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <Keypad.h>
#include <Keypad_I2C.h>

// ── Pin defs ──────────────────────────────────────────────────
#define PIN_ZCD         2
#define PIN_TRIAC       3
#define PIN_RELAY       4
#define PIN_ENC_CLK     9
#define PIN_ENC_DT     10
#define PIN_ENC_SW     11

#define I2C_LCD        0x27
#define I2C_KEYPAD     0x20
#define LCD_COLS        16
#define LCD_ROWS         2

// ── TRIAC timing ─────────────────────────────────────────────
#define PHASE_MIN_US   1000    // full power
#define PHASE_MAX_US   9000    // near-off
#define PHASE_STOP_US  9500
#define TRIAC_PULSE_US  100
#define SOFT_STOP_MS    500
#define ZCD_TIMEOUT_MS  100

// ── Objects ───────────────────────────────────────────────────
LiquidCrystal_I2C lcd(I2C_LCD, LCD_COLS, LCD_ROWS);

char kmap[4][4] = {{'1','2','3','A'},{'4','5','6','B'},{'7','8','9','C'},{'*','0','#','D'}};
byte r_pins[4] = {0,1,2,3};
byte c_pins[4] = {4,5,6,7};
Keypad_I2C kpd(makeKeymap(kmap), r_pins, c_pins, 4, 4, I2C_KEYPAD);

// ── TRIAC state (volatile = accessed from ISR) ────────────────
static volatile uint16_t s_phase_delay = PHASE_MAX_US;
static volatile bool     s_relay_on    = false;
static volatile uint32_t s_last_zcd_ms = 0;
static volatile uint32_t s_zcd_count   = 0;   // total ZCDs

// Soft-stop ramp (loop context)
static bool     s_soft_stopping = false;
static uint32_t s_soft_start_ms = 0;
static uint16_t s_soft_start_us = PHASE_MAX_US;

// ── ISRs ──────────────────────────────────────────────────────
// Timer1 prescaler /8, 16 MHz → 2 ticks/µs
static void zcd_isr() {
  s_last_zcd_ms = millis();
  s_zcd_count++;

  if (!s_relay_on) return;

  uint16_t d = s_phase_delay;
  if (d < PHASE_MIN_US) d = PHASE_MIN_US;
  if (d > PHASE_MAX_US) d = PHASE_MAX_US;

  TCNT1  = 0;
  OCR1A  = (uint16_t)d * 2;
  OCR1B  = (uint16_t)(d + TRIAC_PULSE_US) * 2;
  TIFR1  = (1 << OCF1A) | (1 << OCF1B);
  TIMSK1 |= (1 << OCIE1A) | (1 << OCIE1B);
}

ISR(TIMER1_COMPA_vect) {
  PORTD |= (1 << PD3);          // D3 HIGH
  TIMSK1 &= ~(1 << OCIE1A);
}
ISR(TIMER1_COMPB_vect) {
  PORTD &= ~(1 << PD3);         // D3 LOW
  TIMSK1 &= ~(1 << OCIE1B);
}

// ── AC helpers ────────────────────────────────────────────────
static uint16_t pct_to_delay(uint8_t pct) {
  if (pct > 100) pct = 100;
  uint32_t span = PHASE_MAX_US - PHASE_MIN_US;
  return (uint16_t)(PHASE_MAX_US - (span * pct) / 100UL);
}

static uint8_t s_speed_pct = 0;

static void set_speed(uint8_t pct) {
  if (pct > 100) pct = 100;
  s_speed_pct = pct;
  noInterrupts();
  s_phase_delay = pct_to_delay(pct);
  interrupts();
  s_soft_stopping = false;
}

static void relay_on() {
  noInterrupts(); s_last_zcd_ms = millis(); interrupts();
  digitalWrite(PIN_RELAY, HIGH);
  s_relay_on = true;
  Serial.println(F("[RELAY] ON"));
}

static void relay_off() {
  digitalWrite(PIN_RELAY, LOW);
  s_relay_on = false;
  noInterrupts(); TIMSK1 &= ~((1<<OCIE1A)|(1<<OCIE1B)); interrupts();
  digitalWrite(PIN_TRIAC, LOW);
  Serial.println(F("[RELAY] OFF"));
}

static void begin_soft_stop() {
  noInterrupts(); s_soft_start_us = s_phase_delay; interrupts();
  s_soft_start_ms = millis();
  s_soft_stopping = true;
  Serial.println(F("[SOFT STOP] ramping..."));
}

static bool soft_stop_service() {
  if (!s_soft_stopping) return true;
  uint32_t elapsed = millis() - s_soft_start_ms;
  if (elapsed >= SOFT_STOP_MS) {
    noInterrupts(); s_phase_delay = PHASE_STOP_US; interrupts();
    s_soft_stopping = false;
    Serial.println(F("[SOFT STOP] done"));
    return true;
  }
  uint16_t span = PHASE_STOP_US - s_soft_start_us;
  uint16_t cur  = s_soft_start_us + (uint16_t)((uint32_t)span * elapsed / SOFT_STOP_MS);
  noInterrupts(); s_phase_delay = cur; interrupts();
  return false;
}

// ── Encoder (polled) ─────────────────────────────────────────
static uint32_t s_enc_last_us = 0;
#define ENC_DEBOUNCE_US 800UL

static void poll_encoder() {
  static uint8_t last_clk = HIGH;
  uint8_t clk = digitalRead(PIN_ENC_CLK);
  if (clk == last_clk) return;
  last_clk = clk;
  if (clk != LOW) return;
  uint32_t now = micros();
  if (now - s_enc_last_us < ENC_DEBOUNCE_US) return;
  s_enc_last_us = now;
  int8_t step = digitalRead(PIN_ENC_DT) ? -1 : +1;
  int v = (int)s_speed_pct + step * 2;
  if (v < 0) v = 0; if (v > 100) v = 100;
  set_speed((uint8_t)v);
}

// ── Button (long-press = relay toggle) ───────────────────────
static bool     s_btn_pressed    = false;
static uint32_t s_btn_down_ms    = 0;
static bool     s_btn_long_fired = false;
#define BTN_DEBOUNCE_MS  20UL
#define LONG_PRESS_MS  2000UL

static void poll_button() {
  static bool     last_raw = HIGH;
  static uint32_t last_chg = 0;
  bool raw = digitalRead(PIN_ENC_SW);
  uint32_t now = millis();
  if (raw != last_raw) { last_raw = raw; last_chg = now; return; }
  if (now - last_chg < BTN_DEBOUNCE_MS) return;
  if (raw == LOW && !s_btn_pressed) {
    s_btn_pressed = true; s_btn_down_ms = now; s_btn_long_fired = false;
  } else if (raw == HIGH && s_btn_pressed) {
    s_btn_pressed = false;
  } else if (raw == LOW && s_btn_pressed && !s_btn_long_fired) {
    if (now - s_btn_down_ms >= LONG_PRESS_MS) {
      s_btn_long_fired = true;
      if (s_relay_on) {
        begin_soft_stop();
      } else {
        set_speed(s_speed_pct == 0 ? 30 : s_speed_pct);
        relay_on();
      }
    }
  }
}

// ── LCD helpers ───────────────────────────────────────────────
static void lcd_line(uint8_t row, const char* s) {
  char buf[LCD_COLS + 1];
  uint8_t i = 0;
  for (; s[i] && i < LCD_COLS; i++) buf[i] = s[i];
  for (; i < LCD_COLS; i++) buf[i] = ' ';
  buf[LCD_COLS] = '\0';
  lcd.setCursor(0, row);
  lcd.print(buf);
}

// ── ZCD rate measurement ──────────────────────────────────────
static uint32_t s_zcd_snapshot    = 0;
static uint32_t s_zcd_check_ms    = 0;
static uint16_t s_zcd_rate_hz     = 0;

static void update_zcd_rate() {
  uint32_t now = millis();
  if (now - s_zcd_check_ms >= 1000) {
    uint32_t cur;
    noInterrupts(); cur = s_zcd_count; interrupts();
    s_zcd_rate_hz = (uint16_t)(cur - s_zcd_snapshot);
    s_zcd_snapshot = cur;
    s_zcd_check_ms = now;
  }
}

// ── setup / loop ─────────────────────────────────────────────
static uint32_t s_last_draw   = 0;
static uint32_t s_last_serial = 0;

void setup() {
  Serial.begin(115200);
  while (!Serial) {}

  pinMode(PIN_TRIAC, OUTPUT); digitalWrite(PIN_TRIAC, LOW);
  pinMode(PIN_RELAY, OUTPUT); digitalWrite(PIN_RELAY, LOW);
  pinMode(PIN_ZCD,   INPUT);
  pinMode(PIN_ENC_CLK, INPUT_PULLUP);
  pinMode(PIN_ENC_DT,  INPUT_PULLUP);
  pinMode(PIN_ENC_SW,  INPUT_PULLUP);

  // Timer1: normal mode, /8 prescaler (2 ticks/µs at 16 MHz)
  noInterrupts();
  TCCR1A = 0;
  TCCR1B = (1 << CS11);
  TCNT1  = 0;
  TIMSK1 = 0;
  interrupts();

  attachInterrupt(digitalPinToInterrupt(PIN_ZCD), zcd_isr, RISING);

  Wire.begin();
  Wire.setClock(400000);

  lcd.init(); lcd.backlight();
  lcd_line(0, "TRIAC test");
  lcd_line(1, "!!! 220V !!!");
  delay(1500);
  lcd_line(1, "long-press=ON");

  kpd.begin();

  Serial.println(F("=== TRIAC Phase-Angle Dimmer Test ==="));
  Serial.println(F("!!! TEST WITH 60W INCANDESCENT BULB ONLY !!!"));
  Serial.println(F("!!! DO NOT CONNECT MOTOR DURING THIS TEST !!!"));
  Serial.println();
  Serial.println(F("KY-040 rotate : adjust brightness 0-100%"));
  Serial.println(F("KY-040 long press (2s) : toggle relay ON/OFF"));
  Serial.println(F("Keypad A: preset 100%  B: 75%  C: 50%  D: soft-stop"));
  Serial.println();

  s_speed_pct = 30;  // start at 30% (safe default)
  noInterrupts(); s_phase_delay = pct_to_delay(30); interrupts();
}

void loop() {
  poll_encoder();
  poll_button();
  update_zcd_rate();

  // ZCD watchdog
  if (s_relay_on) {
    uint32_t last;
    noInterrupts(); last = s_last_zcd_ms; interrupts();
    if (millis() - last > ZCD_TIMEOUT_MS) {
      relay_off();
      Serial.println(F("FAULT: ZCD lost — relay opened for safety"));
    }
  }

  // After soft-stop completes, open relay
  if (s_soft_stopping) {
    if (soft_stop_service()) {
      relay_off();
    }
  }

  // Keypad shortcuts
  char k = kpd.getKey();
  if (k != NO_KEY) {
    switch (k) {
      case 'A': set_speed(100); if (!s_relay_on) relay_on(); break;
      case 'B': set_speed(75);  if (!s_relay_on) relay_on(); break;
      case 'C': set_speed(50);  if (!s_relay_on) relay_on(); break;
      case 'D': if (s_relay_on) begin_soft_stop(); break;
      default:  break;
    }
  }

  // LCD refresh
  if (millis() - s_last_draw >= 200) {
    s_last_draw = millis();
    char l0[LCD_COLS+1], l1[LCD_COLS+1];
    snprintf(l0, sizeof(l0), "%s spd:%3u%% ZCD:%u",
             s_relay_on ? "ON " : "off",
             s_speed_pct, s_zcd_rate_hz);
    uint16_t d;
    noInterrupts(); d = s_phase_delay; interrupts();
    snprintf(l1, sizeof(l1), "dly:%4uus%s",
             d, s_soft_stopping ? " RAMP" : "     ");
    lcd_line(0, l0);
    lcd_line(1, l1);
  }

  // Serial report
  if (millis() - s_last_serial >= 500) {
    s_last_serial = millis();
    uint16_t d; uint32_t c;
    noInterrupts(); d = s_phase_delay; c = s_zcd_count; interrupts();
    Serial.print(F("relay:")); Serial.print(s_relay_on ? F("ON") : F("off"));
    Serial.print(F("  spd:")); Serial.print(s_speed_pct);
    Serial.print(F("%  delay:")); Serial.print(d);
    Serial.print(F("us  ZCD/s:")); Serial.print(s_zcd_rate_hz);
    Serial.print(F("  total_zcd:")); Serial.println(c);
  }
}
