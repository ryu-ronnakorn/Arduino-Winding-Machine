// ============================================================
// TEST 5 — AS5600 Magnetic Encoder (I2C @ 0x36)
//
// Tests:
//   - Read RAW_ANGLE register (12-bit, 0-4095)
//   - Convert to degrees (0–360)
//   - Count complete revolutions (bidirectional)
//   - Compute RPM from inter-revolution timing
//   - EEPROM-safety: does NOT write anything
//
// Setup: magnet must be mounted 0.5–3 mm above AS5600.
//        Rotate the spindle by hand to verify angle changes.
//
// Upload, open Serial Monitor at 115200 baud.
// LCD line 1: angle in degrees
// LCD line 2: turns and RPM
// PASS: angle changes smoothly 0-359, turns increment on
//       each full CW revolution, RPM within ±20% of tachometer.
// ============================================================

#include <Wire.h>
#include <LiquidCrystal_I2C.h>

#define I2C_AS5600        0x36
#define AS5600_REG_STATUS 0x0B
#define AS5600_REG_ANGLE  0x0C

#define I2C_LCD   0x27
#define LCD_COLS  16
#define LCD_ROWS   2

#define POLL_MS          5
#define ROLLOVER_THR  2048
#define LCD_REFRESH_MS 200
#define SERIAL_MS      500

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

// Read 12-bit raw angle. Returns 0xFFFF on error.
static uint16_t read_angle() {
  Wire.beginTransmission(I2C_AS5600);
  Wire.write(AS5600_REG_ANGLE);
  if (Wire.endTransmission(false) != 0) return 0xFFFF;
  if (Wire.requestFrom((uint8_t)I2C_AS5600, (uint8_t)2) != 2) return 0xFFFF;
  uint16_t h = Wire.read();
  uint16_t l = Wire.read();
  return ((h << 8) | l) & 0x0FFF;
}

// Read AS5600 status byte. Bit 5=MH (mag too strong), 4=ML (too weak), 3=MD (OK).
static uint8_t read_status() {
  Wire.beginTransmission(I2C_AS5600);
  Wire.write(AS5600_REG_STATUS);
  if (Wire.endTransmission(false) != 0) return 0;
  if (Wire.requestFrom((uint8_t)I2C_AS5600, (uint8_t)1) != 1) return 0;
  return Wire.read();
}

// ── Counter state ─────────────────────────────────────────────
static int32_t  s_delta_accum  = 0;
static uint32_t s_turns        = 0;
static bool     s_reverse_turn = false;  // last rev was reverse
static uint16_t s_rpm          = 0;
static uint16_t s_last_angle   = 0;
static bool     s_have_prev    = false;
static uint32_t s_last_rev_us  = 0;
static uint32_t s_last_poll    = 0;
static uint32_t s_last_draw    = 0;
static uint32_t s_last_serial  = 0;
static bool     s_present      = false;
static uint8_t  s_status       = 0;

static inline int16_t wrap_delta(uint16_t a, uint16_t b) {
  int16_t d = (int16_t)a - (int16_t)b;
  if (d >  ROLLOVER_THR) d -= 4096;
  if (d < -ROLLOVER_THR) d += 4096;
  return d;
}

void poll_as5600() {
  uint32_t now = millis();
  if (now - s_last_poll < POLL_MS) return;
  s_last_poll = now;

  uint16_t a = read_angle();
  if (a == 0xFFFF) { s_present = false; return; }
  s_present = true;
  s_status  = read_status();

  if (!s_have_prev) { s_last_angle = a; s_have_prev = true; return; }

  s_delta_accum += wrap_delta(a, s_last_angle);
  s_last_angle = a;

  // Forward turn
  while (s_delta_accum >= 4096) {
    s_delta_accum -= 4096;
    s_turns++;
    s_reverse_turn = false;
    uint32_t us = micros();
    if (s_last_rev_us > 0) {
      uint32_t dt = us - s_last_rev_us;
      if (dt > 0) {
        uint32_t r = 60000000UL / dt;
        if (r > 65535) r = 65535;
        s_rpm = (s_rpm * 3 + r) / 4;
      }
    }
    s_last_rev_us = us;
  }
  // Reverse turn
  while (s_delta_accum <= -4096) {
    s_delta_accum += 4096;
    if (s_turns > 0) s_turns--;
    s_reverse_turn = true;
    s_last_rev_us = 0;  // reset so RPM doesn't spike on direction change
  }
  // RPM decay on stall
  if (s_last_rev_us > 0 && (micros() - s_last_rev_us) > 500000UL) s_rpm = 0;
}

// ── setup / loop ─────────────────────────────────────────────
void setup() {
  Serial.begin(115200);
  while (!Serial) {}

  Wire.begin();
  Wire.setClock(400000);

  lcd.init();
  lcd.backlight();
  lcd_line(0, "AS5600 test");
  lcd_line(1, "checking...");
  delay(500);

  Serial.println(F("=== AS5600 Test ==="));
  Serial.println(F("Rotate spindle by hand. CW = turns++"));
  Serial.println(F("ang=raw angle (0-4095)  deg=degrees  turn=count  rpm"));
  Serial.println();

  // Verify device presence
  Wire.beginTransmission(I2C_AS5600);
  if (Wire.endTransmission() != 0) {
    Serial.println(F("FAIL: AS5600 not found at 0x36!"));
    lcd_line(0, "AS5600 NOT FOUND");
    lcd_line(1, "check wiring");
    while (true) {}
  }

  uint8_t st = read_status();
  Serial.print(F("Status byte: 0b"));
  Serial.println(st, BIN);
  if (st & (1 << 3)) Serial.println(F("Magnet: OK (MD=1)"));
  else if (st & (1 << 4)) Serial.println(F("WARNING: magnet too weak (ML=1)"));
  else if (st & (1 << 5)) Serial.println(F("WARNING: magnet too strong (MH=1)"));
  else Serial.println(F("WARNING: no magnet detected"));
}

void loop() {
  poll_as5600();

  uint32_t now = millis();

  // LCD refresh
  if (now - s_last_draw >= LCD_REFRESH_MS) {
    s_last_draw = now;
    char l0[LCD_COLS + 1];
    char l1[LCD_COLS + 1];

    if (!s_present) {
      lcd_line(0, "AS5600 ERROR");
      lcd_line(1, "I2C fail");
    } else {
      // Angle in degrees
      uint16_t deg = (uint16_t)((uint32_t)s_last_angle * 360UL / 4096UL);
      const char* dir = s_reverse_turn ? "REV" : "FWD";
      snprintf(l0, sizeof(l0), "Ang:%4u(%3u%c) %s",
               s_last_angle, deg, '\xDF', dir);  // 0xDF = degree on HD44780
      snprintf(l1, sizeof(l1), "T:%-5lu RPM:%-4u", (unsigned long)s_turns, s_rpm);
      lcd_line(0, l0);
      lcd_line(1, l1);
    }
  }

  // Serial report
  if (now - s_last_serial >= SERIAL_MS) {
    s_last_serial = now;
    if (!s_present) {
      Serial.println(F("AS5600 not responding"));
    } else {
      uint16_t deg = (uint16_t)((uint32_t)s_last_angle * 360UL / 4096UL);
      Serial.print(F("ang:")); Serial.print(s_last_angle);
      Serial.print(F("  deg:")); Serial.print(deg);
      Serial.print(F("  turns:")); Serial.print(s_turns);
      Serial.print(F("  rpm:")); Serial.print(s_rpm);
      Serial.print(F("  accum:")); Serial.print(s_delta_accum);
      Serial.println();
    }
  }
}
