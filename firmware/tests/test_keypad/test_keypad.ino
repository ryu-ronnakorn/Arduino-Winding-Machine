// ============================================================
// TEST 3 — 4×4 Keypad via PCF8574 (@ 0x20)
//
// Tests:
//   - All 16 keys: 0-9, A B C D * #
//   - Prints every key press to Serial and LCD line 2
//   - LCD line 1 shows press count
//   - Numeric input buffer demo (type digits → # confirms)
//
// Requires: Keypad (Mark Stanley), Keypad_I2C (Joe Young)
// PCF8574 P0-P3 = ROW 1-4,  P4-P7 = COL 1-4
// Upload, open Serial Monitor at 115200 baud.
// PASS: every key press echoed correctly on Serial + LCD.
// ============================================================

#include <Wire.h>
#include <Keypad.h>
#include <Keypad_I2C.h>
#include <LiquidCrystal_I2C.h>

#define I2C_KEYPAD  0x20
#define I2C_LCD     0x27
#define LCD_COLS    16
#define LCD_ROWS     2
#define KP_ROWS      4
#define KP_COLS      4

char keys[KP_ROWS][KP_COLS] = {
  {'1','2','3','A'},
  {'4','5','6','B'},
  {'7','8','9','C'},
  {'*','0','#','D'},
};
byte row_pins[KP_ROWS] = {0, 1, 2, 3};
byte col_pins[KP_COLS] = {4, 5, 6, 7};

Keypad_I2C kpd(makeKeymap(keys), row_pins, col_pins, KP_ROWS, KP_COLS, I2C_KEYPAD);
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

// ── numeric input buffer ──────────────────────────────────────
char   input_buf[8]  = {0};
uint8_t input_len    = 0;

void input_push(char c) {
  if (input_len < 7) { input_buf[input_len++] = c; input_buf[input_len] = '\0'; }
}
void input_pop() {
  if (input_len > 0) input_buf[--input_len] = '\0';
}
void input_clear() { input_len = 0; input_buf[0] = '\0'; }

// ── state ─────────────────────────────────────────────────────
uint16_t press_count = 0;

void setup() {
  Serial.begin(115200);
  while (!Serial) {}

  Wire.begin();
  Wire.setClock(400000);

  lcd.init();
  lcd.backlight();
  lcd_line(0, "Keypad test");
  lcd_line(1, "press any key...");

  kpd.begin();

  Serial.println(F("=== Keypad Test ==="));
  Serial.println(F("Press any key. '#' confirms number, '*' backspace."));
  Serial.println();
}

void loop() {
  char k = kpd.getKey();
  if (k == NO_KEY) return;

  press_count++;
  Serial.print(F("Key ["));
  Serial.print(k);
  Serial.print(F("]  presses: "));
  Serial.println(press_count);

  // Numeric input demo
  if (k >= '0' && k <= '9') {
    input_push(k);
  } else if (k == '*') {
    input_pop();
    Serial.println(F("  <backspace>"));
  } else if (k == '#') {
    unsigned long val = (input_len > 0) ? strtoul(input_buf, nullptr, 10) : 0;
    Serial.print(F("  CONFIRMED value: "));
    Serial.println(val);
    input_clear();
  } else {
    // Function key A/B/C/D
    char msg[24];
    snprintf(msg, sizeof(msg), "  FN key: %c", k);
    Serial.println(msg);
    input_clear();
  }

  // Update LCD
  char l0[LCD_COLS + 1];
  char l1[LCD_COLS + 1];
  snprintf(l0, sizeof(l0), "Key:%-3c  cnt:%-3u", k, press_count);
  if (input_len > 0) {
    snprintf(l1, sizeof(l1), "> %s_", input_buf);
  } else {
    snprintf(l1, sizeof(l1), "press any key...");
  }
  lcd_line(0, l0);
  lcd_line(1, l1);
}
