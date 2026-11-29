// ============================================================
//  STEP 2: AC Dimmer Full Test กับหลอดไฟ
//  ⚠️ ทดสอบกับหลอดไฟ 60W เท่านั้น ห้ามต่อมอเตอร์!
//
//  คำสั่ง Serial (115200 baud):
//    0-100  = ปรับ brightness
//    's'    = sweep 0→100→0 อัตโนมัติ
//    'o'    = off (0%)
//    'f'    = full (100%)
//    'z'    = แสดงค่า zero-cross
//    Enter  = แสดง status
// ============================================================
#define PIN_ZC   2
#define PIN_FIRE 3

volatile bool    zcFlag      = false;
volatile uint32_t zcCount   = 0;
volatile uint32_t lastZC_us = 0;

uint16_t phaseDelay   = 9000;  // µs — 9000=off, 1000=full
int      brightness   = 0;     // 0-100%
bool     sweeping     = false;
int      sweepVal     = 0;
int      sweepDir     = 1;
uint32_t sweepTimer   = 0;
uint32_t reportTimer  = 0;

void zcISR() {
  zcFlag = true;
  zcCount++;
  lastZC_us = micros();
}

void setSpeed(int pct) {
  brightness  = constrain(pct, 0, 100);
  phaseDelay = map(brightness, 0, 100, 500, 9800);
}

void setup() {
  Serial.begin(115200);
  while (!Serial);
  pinMode(PIN_ZC,   INPUT_PULLUP);
  pinMode(PIN_FIRE, OUTPUT);
  digitalWrite(PIN_FIRE, LOW);
  attachInterrupt(digitalPinToInterrupt(PIN_ZC), zcISR, FALLING);

  Serial.println(F("==========================================="));
  Serial.println(F("  AC Dimmer Full Test (หลอดไฟ 60W)"));
  Serial.println(F("==========================================="));
  Serial.println(F("  0-100 = brightness % "));
  Serial.println(F("  s = sweep อัตโนมัติ"));
  Serial.println(F("  o = ดับ  f = สว่างสุด"));
  Serial.println(F("  z = ดู zero-cross"));
  Serial.println(F("===========================================\n"));
}

void loop() {
  // Fire TRIAC
  if (zcFlag) {
    zcFlag = false;
    if (brightness > 0) {
      delayMicroseconds(phaseDelay);
      digitalWrite(PIN_FIRE, HIGH);
      delayMicroseconds(100);
      digitalWrite(PIN_FIRE, LOW);
    }
  }

  // Sweep mode
  if (sweeping && millis() - sweepTimer >= 50) {
    sweepTimer = millis();
    sweepVal  += sweepDir * 2;
    if (sweepVal >= 100) { sweepVal = 100; sweepDir = -1; }
    if (sweepVal <= 0)   { sweepVal = 0;   sweepDir =  1; }
    setSpeed(sweepVal);
  }

  // Serial command
  if (Serial.available()) {
    char c = Serial.peek();

    if (c == 's' || c == 'S') {
      Serial.read();
      sweeping = !sweeping;
      sweepVal = 0;
      sweepDir = 1;
      Serial.println(sweeping ? F("Sweep ON") : F("Sweep OFF"));
    }
    else if (c == 'o' || c == 'O') {
      Serial.read(); sweeping = false; setSpeed(0);
      Serial.println(F("OFF (0%)"));
    }
    else if (c == 'f' || c == 'F') {
      Serial.read(); sweeping = false; setSpeed(100);
      Serial.println(F("FULL (100%)"));
    }
    else if (c == 'z' || c == 'Z') {
      Serial.read();
      noInterrupts(); uint32_t cnt = zcCount; zcCount = 0; interrupts();
      Serial.print(F("ZC count (1 sec): ")); Serial.println(cnt);
    }
    else if (c == '\n' || c == '\r') {
      Serial.read();
      Serial.print(F("Brightness: ")); Serial.print(brightness);
      Serial.print(F("%  Phase delay: ")); Serial.print(phaseDelay);
      Serial.println(F(" µs"));
    }
    else if (isDigit(c) || c == '-') {
      int val = Serial.parseInt();
      while (Serial.available()) Serial.read();
      sweeping = false;
      setSpeed(val);
      Serial.print(F("Set: ")); Serial.print(brightness);
      Serial.print(F("%  Delay: ")); Serial.print(phaseDelay);
      Serial.println(F(" µs"));
    }
    else { Serial.read(); }
  }

  // Report ทุก 2 วินาที
  if (millis() - reportTimer >= 2000) {
    reportTimer = millis();
    Serial.print(F("[AUTO] Brightness: ")); Serial.print(brightness);
    Serial.print(F("%  Delay: ")); Serial.print(phaseDelay);
    Serial.println(F(" µs"));
  }
}
