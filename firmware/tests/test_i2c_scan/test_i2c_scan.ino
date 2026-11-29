// ============================================================
// TEST 1 — I2C Bus Scan
// Scans addresses 1-127 and reports which devices respond.
//
// Expected devices (FY-180 winder):
//   0x20 — PCF8574 (keypad expander)
//   0x27 — PCF8574 (LCD backpack)
//   0x36 — AS5600  (magnetic encoder)
//
// Upload, open Serial Monitor at 115200 baud.
// PASS: all 3 addresses print "FOUND".
// ============================================================

#include <Wire.h>

void setup() {
  Serial.begin(115200);
  while (!Serial) {}

  Wire.begin();
  Wire.setClock(100000);  // 100 kHz for initial scan

  Serial.println(F("=== I2C Bus Scan ==="));
  Serial.println(F("Scanning 1..127 ..."));
  Serial.println();

  uint8_t found = 0;
  for (uint8_t addr = 1; addr < 128; addr++) {
    Wire.beginTransmission(addr);
    uint8_t err = Wire.endTransmission();

    if (err == 0) {
      Serial.print(F("  FOUND  0x"));
      if (addr < 16) Serial.print('0');
      Serial.print(addr, HEX);

      // Annotate expected devices
      switch (addr) {
        case 0x20: Serial.print(F("  <- PCF8574 keypad")); break;
        case 0x27: Serial.print(F("  <- PCF8574 LCD"));    break;
        case 0x36: Serial.print(F("  <- AS5600 encoder")); break;
        default:   Serial.print(F("  (unknown)"));         break;
      }
      Serial.println();
      found++;
    } else if (err == 4) {
      Serial.print(F("  ERROR  0x"));
      if (addr < 16) Serial.print('0');
      Serial.println(addr, HEX);
    }
  }

  Serial.println();
  Serial.print(F("Total devices found: "));
  Serial.println(found);
  Serial.println();

  // Summary
  bool ok_keypad  = false, ok_lcd = false, ok_as5600 = false;
  // Re-scan only the 3 expected addresses for final verdict
  uint8_t targets[3] = {0x20, 0x27, 0x36};
  for (uint8_t i = 0; i < 3; i++) {
    Wire.beginTransmission(targets[i]);
    if (Wire.endTransmission() == 0) {
      if (targets[i] == 0x20) ok_keypad = true;
      if (targets[i] == 0x27) ok_lcd    = true;
      if (targets[i] == 0x36) ok_as5600 = true;
    }
  }

  Serial.println(F("--- Required devices ---"));
  Serial.print(F("0x20 PCF8574 keypad : ")); Serial.println(ok_keypad ? F("PASS") : F("FAIL - not found"));
  Serial.print(F("0x27 PCF8574 LCD    : ")); Serial.println(ok_lcd    ? F("PASS") : F("FAIL - not found"));
  Serial.print(F("0x36 AS5600 encoder : ")); Serial.println(ok_as5600 ? F("PASS") : F("FAIL - not found"));
  Serial.println();
  Serial.println((ok_keypad && ok_lcd && ok_as5600) ? F(">>> ALL PRESENT — OK") : F(">>> MISSING DEVICE(S)"));
}

void loop() {}
