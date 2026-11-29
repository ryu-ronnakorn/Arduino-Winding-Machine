// ============================================================
// TEST 6 — NEMA17 Stepper + A4988 + Endstops
//   STEP -> D5   DIR -> D6
//   Endstop LEFT  -> D7 (INPUT_PULLUP, LOW = triggered)
//   Endstop RIGHT -> D8 (INPUT_PULLUP, LOW = triggered)
//
// Tests:
//   A: Homing sequence — drive LEFT until endstop, back off 1mm
//   B: Move to traverse positions (5mm, 30mm, 50mm, 68mm)
//   C: Endstop protection — moving toward triggered stop does nothing
//   D: Manual jog via keypad 1/3 = slow left/right, 4/6 = fast
//      (requires LCD + Keypad from previous tests)
//
// Requires: AccelStepper (Mike McCauley)
//           LiquidCrystal_I2C (Frank de Brabander)
//           Keypad + Keypad_I2C (Joe Young)
//
// Upload, open Serial Monitor at 115200 baud.
// PASS: homing completes without binding, positions reached
//       within ±0.5 mm, endstops stop motion immediately.
// ============================================================

#include <Wire.h>
#include <AccelStepper.h>
#include <LiquidCrystal_I2C.h>
#include <Keypad.h>
#include <Keypad_I2C.h>

// ── Pin defs ──────────────────────────────────────────────────
#define PIN_STEP        5
#define PIN_DIR         6
#define PIN_ENDSTOP_L   7
#define PIN_ENDSTOP_R   8
#define I2C_LCD        0x27
#define I2C_KEYPAD     0x20

// ── Mechanical constants ──────────────────────────────────────
#define STEPS_PER_REV  3200     // 1/16 microstepping
#define MM_PER_REV     2.0f     // T8 lead screw
#define STEPS_PER_MM   (STEPS_PER_REV / MM_PER_REV)  // 1600

#define HOMING_BACKOFF_MM  1.0f
#define START_OFFSET_MM    5.0f
#define MAX_TRAVEL_MM     80.0f

#define MAX_SPEED         4000.0f
#define ACCEL             8000.0f
#define HOMING_SPEED       600.0f
#define JOG_SLOW_SPD       400.0f
#define JOG_FAST_SPD      2000.0f
#define JOG_STEP_MM        0.1f   // per keypad press

// ── Objects ───────────────────────────────────────────────────
AccelStepper stepper(AccelStepper::DRIVER, PIN_STEP, PIN_DIR);

#define LCD_COLS 16
#define LCD_ROWS  2
LiquidCrystal_I2C lcd(I2C_LCD, LCD_COLS, LCD_ROWS);

char kmap[4][4] = {
  {'1','2','3','A'},
  {'4','5','6','B'},
  {'7','8','9','C'},
  {'*','0','#','D'},
};
byte r_pins[4] = {0,1,2,3};
byte c_pins[4] = {4,5,6,7};
Keypad_I2C kpd(makeKeymap(kmap), r_pins, c_pins, 4, 4, I2C_KEYPAD);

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
static bool endstop_l() { return digitalRead(PIN_ENDSTOP_L) == LOW; }
static bool endstop_r() { return digitalRead(PIN_ENDSTOP_R) == LOW; }
static float pos_mm()   { return (float)stepper.currentPosition() / STEPS_PER_MM; }

// ── Homing ────────────────────────────────────────────────────
enum HomingPhase { H_IDLE, H_SEEK_LEFT, H_BACKOFF, H_GOTO_START, H_DONE };
static HomingPhase homing = H_IDLE;

void homing_start() {
  homing = H_SEEK_LEFT;
  stepper.setMaxSpeed(HOMING_SPEED);
  stepper.setAcceleration(ACCEL);
  stepper.moveTo(-(long)(MAX_TRAVEL_MM * STEPS_PER_MM * 1.5f));
  Serial.println(F("[HOMING] seeking LEFT endstop..."));
  lcd_line(0, "Homing...");
  lcd_line(1, "seeking LEFT...");
}

bool homing_service() {
  switch (homing) {
    case H_SEEK_LEFT:
      if (endstop_l()) {
        stepper.stop();
        stepper.setCurrentPosition(0);
        stepper.moveTo((long)(HOMING_BACKOFF_MM * STEPS_PER_MM));
        homing = H_BACKOFF;
        Serial.println(F("[HOMING] LEFT hit, backing off..."));
        lcd_line(1, "backing off...");
      } else {
        stepper.run();
      }
      break;

    case H_BACKOFF:
      stepper.run();
      if (stepper.distanceToGo() == 0 && !endstop_l()) {
        stepper.setCurrentPosition(0);
        stepper.setMaxSpeed(MAX_SPEED);
        stepper.moveTo((long)(START_OFFSET_MM * STEPS_PER_MM));
        homing = H_GOTO_START;
        Serial.println(F("[HOMING] at origin, moving to start offset..."));
        lcd_line(1, "goto start...");
      }
      break;

    case H_GOTO_START:
      stepper.run();
      if (stepper.distanceToGo() == 0) {
        homing = H_DONE;
        homed  = true;                    // ← position is now valid
        Serial.print(F("[HOMING] DONE — pos: "));
        Serial.print(pos_mm(), 2);
        Serial.println(F(" mm"));
        lcd_line(0, "Homing DONE");
        char buf[LCD_COLS + 1];
        snprintf(buf, sizeof(buf), "pos: %.2f mm", pos_mm());
        lcd_line(1, buf);
        delay(1000);
      }
      break;

    default:
      stepper.run();
      break;
  }
  return homing == H_DONE;
}

// ── Move to absolute mm position ─────────────────────────────
void move_to_mm(float mm) {
  if (mm < 0) mm = 0;
  if (mm > MAX_TRAVEL_MM) mm = MAX_TRAVEL_MM;
  stepper.setMaxSpeed(MAX_SPEED);
  stepper.setAcceleration(ACCEL);
  stepper.moveTo((long)(mm * STEPS_PER_MM));
  Serial.print(F("[MOVE] -> "));
  Serial.print(mm, 1);
  Serial.println(F(" mm"));
  while (stepper.distanceToGo() != 0) {
    // Safety: endstop kills motion
    if (endstop_l() && stepper.distanceToGo() < 0) { stepper.stop(); Serial.println(F("  L-stop!")); break; }
    if (endstop_r() && stepper.distanceToGo() > 0) { stepper.stop(); Serial.println(F("  R-stop!")); break; }
    stepper.run();
  }
  Serial.print(F("  arrived at: ")); Serial.print(pos_mm(), 2); Serial.println(F(" mm"));
}

// ── state ─────────────────────────────────────────────────────
bool homed = false;
uint32_t last_draw = 0;

void setup() {
  Serial.begin(115200);
  while (!Serial) {}

  Wire.begin();
  Wire.setClock(400000);

  pinMode(PIN_ENDSTOP_L, INPUT_PULLUP);
  pinMode(PIN_ENDSTOP_R, INPUT_PULLUP);

  stepper.setMaxSpeed(MAX_SPEED);
  stepper.setAcceleration(ACCEL);

  lcd.init(); lcd.backlight();
  lcd_line(0, "Stepper test");
  lcd_line(1, "press A to home");

  kpd.begin();

  Serial.println(F("=== Stepper Test ==="));
  Serial.println(F("A=home  B=goto 68mm  C=goto 30mm  D=goto 5mm"));
  Serial.println(F("1/3=jog slow L/R    4/6=jog fast L/R"));
  Serial.println(F("Endstops: D7=LEFT  D8=RIGHT (LOW when triggered)"));
  Serial.print(F("L endstop now: ")); Serial.println(endstop_l() ? F("TRIGGERED") : F("open"));
  Serial.print(F("R endstop now: ")); Serial.println(endstop_r() ? F("TRIGGERED") : F("open"));
}

void loop() {
  // Service homing state machine
  if (homing != H_IDLE && homing != H_DONE) {
    homing_service();
    return;
  }

  // Non-blocking run for jog
  if (stepper.distanceToGo() != 0) {
    if (endstop_l() && stepper.distanceToGo() < 0) stepper.stop();
    if (endstop_r() && stepper.distanceToGo() > 0) stepper.stop();
    stepper.run();
  }

  // Keypad dispatch
  char k = kpd.getKey();
  if (k != NO_KEY) {
    switch (k) {
      case 'A':
        homed = false;
        homing = H_IDLE;
        homing_start();
        break;
      case 'B': if (homed) move_to_mm(68.0f); break;
      case 'C': if (homed) move_to_mm(30.0f); break;
      case 'D': if (homed) move_to_mm( 5.0f); break;
      case '1': { long t = stepper.currentPosition() - (long)(JOG_STEP_MM*STEPS_PER_MM);
                  stepper.setMaxSpeed(JOG_SLOW_SPD); stepper.moveTo(t); break; }
      case '3': { long t = stepper.currentPosition() + (long)(JOG_STEP_MM*STEPS_PER_MM);
                  stepper.setMaxSpeed(JOG_SLOW_SPD); stepper.moveTo(t); break; }
      case '4': { long t = stepper.currentPosition() - (long)(JOG_STEP_MM*STEPS_PER_MM*5);
                  stepper.setMaxSpeed(JOG_FAST_SPD); stepper.moveTo(t); break; }
      case '6': { long t = stepper.currentPosition() + (long)(JOG_STEP_MM*STEPS_PER_MM*5);
                  stepper.setMaxSpeed(JOG_FAST_SPD); stepper.moveTo(t); break; }
      default: break;
    }
  }

  // LCD refresh
  if (millis() - last_draw >= 200) {
    last_draw = millis();
    char l0[LCD_COLS+1], l1[LCD_COLS+1];
    snprintf(l0, sizeof(l0), "pos:%.2f mm", pos_mm());
    snprintf(l1, sizeof(l1), "L:%s R:%s spd:%.0f",
             endstop_l() ? "T" : "-",
             endstop_r() ? "T" : "-",
             stepper.speed());
    lcd_line(0, l0);
    lcd_line(1, l1);
  }
}
