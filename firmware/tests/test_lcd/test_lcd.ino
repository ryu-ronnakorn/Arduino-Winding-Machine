// ============================================================
// TEST 2 — LCD 16x2 (LiquidCrystal_I2C, PCF8574 @ 0x27)
//
// Tests:
//   - I2C init, backlight ON/OFF toggle
//   - Print characters at all 32 positions
//   - Scroll long string
//   - Custom character (degree symbol)
//   - Uptime counter on line 2 every second
//
// Requires: LiquidCrystal_I2C (Frank de Brabander)
// Upload, open Serial Monitor at 115200 baud.
// PASS: LCD shows text clearly; no I2C errors printed.
// ============================================================

#include <Wire.h>
#include <LiquidCrystal_I2C.h>

#define I2C_LCD   0x27
#define LCD_COLS  16
#define LCD_ROWS   2

LiquidCrystal_I2C lcd(I2C_LCD, LCD_COLS, LCD_ROWS);

// Custom glyph: degree symbol (°)
uint8_t glyph_degree[8] = {
  0b00110,
  0b01001,
  0b01001,
  0b00110,
  0b00000,
  0b00000,
  0b00000,
  0b00000,
};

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

static void test_fill_all_cells() {
  Serial.println(F("[1] Filling all 32 cells A-Z+0-5"));
  lcd.clear();
  char c = 'A';
  for (uint8_t row = 0; row < LCD_ROWS; row++) {
    lcd.setCursor(0, row);
    for (uint8_t col = 0; col < LCD_COLS; col++) {
      lcd.write(c);
      if (++c > 'Z') c = '0';
    }
  }
  delay(2000);
}

static void test_backlight_blink() {
  Serial.println(F("[2] Backlight blink x3"));
  lcd.clear();
  lcd_line(0, "Backlight test");
  for (uint8_t i = 0; i < 3; i++) {
    lcd.noBacklight(); delay(400);
    lcd.backlight();   delay(400);
  }
  delay(500);
}

static void test_custom_char() {
  Serial.println(F("[3] Custom char (degree symbol)"));
  lcd.createChar(0, glyph_degree);
  lcd.clear();
  lcd_line(0, "Custom char:");
  lcd.setCursor(0, 1);
  lcd.print(F("25"));
  lcd.write((uint8_t)0);   // degree
  lcd.print(F("C  RPM:450"));
  delay(2000);
}

static void test_main_screen_format() {
  Serial.println(F("[4] Main screen format preview"));
  lcd.clear();
  // Simulate real display layout
  char l0[LCD_COLS + 1], l1[LCD_COLS + 1];
  snprintf(l0, sizeof(l0), "RPM:%-4u [%s]", 450, "RUN ");
  snprintf(l1, sizeof(l1), "%-5lu/%-5lu %3u%%", 4521UL, 8000UL, 75);
  lcd_line(0, l0);
  lcd_line(1, l1);
  delay(3000);
}

// ── setup/loop ───────────────────────────────────────────────
uint32_t last_sec = 0;
uint32_t uptime   = 0;

void setup() {
  Serial.begin(115200);
  while (!Serial) {}

  Wire.begin();
  Wire.setClock(400000);

  Serial.println(F("=== LCD Test ==="));

  lcd.init();
  lcd.backlight();

  lcd_line(0, "FY-180 LCD test");
  lcd_line(1, "initialising...");
  delay(1000);

  test_fill_all_cells();
  test_backlight_blink();
  test_custom_char();
  test_main_screen_format();

  lcd.clear();
  lcd_line(0, "Uptime counter:");
  Serial.println(F("Done. Loop shows uptime counter."));
}

void loop() {
  uint32_t now = millis();
  if (now - last_sec >= 1000) {
    last_sec = now;
    uptime++;
    char buf[LCD_COLS + 1];
    snprintf(buf, sizeof(buf), "%lu s", uptime);
    lcd_line(1, buf);
    Serial.print(F("uptime: ")); Serial.print(uptime); Serial.println(F("s"));
  }
}
