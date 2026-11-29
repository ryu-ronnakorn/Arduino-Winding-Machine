// ============================================================
//  FY-180 — AC Dimmer Timer1 v2
//  แก้ไข: gate pulse นานขึ้น + noise filter zero-cross
// ============================================================

#define PIN_ZC    2
#define PIN_FIRE  3
#define PIN_RELAY 4

volatile uint16_t phaseDelay = 9500;
volatile int      brightness = 0;

// noise filter — ป้องกัน zero-cross trigger ถี่เกินไป
volatile uint32_t lastZC_us  = 0;
#define MIN_ZC_INTERVAL_US   8000UL  // ต้องห่างกันอย่างน้อย 8ms

// ============================================================
//  Timer1 ISR — fire TRIAC gate
// ============================================================
ISR(TIMER1_COMPA_vect) {
  TCCR1B  = 0;
  TIMSK1 &= ~(1 << OCIE1A);

  if (brightness > 0) {
    digitalWrite(PIN_FIRE, HIGH);
    delayMicroseconds(500);   // pulse กว้างขึ้น 500µs (เดิม 100µs)
    digitalWrite(PIN_FIRE, LOW);
  }
}

// ============================================================
//  Zero-Cross ISR — start Timer1
// ============================================================
void zcISR() {
  uint32_t now = micros();
  if (now - lastZC_us < MIN_ZC_INTERVAL_US) return; // กรอง noise
  lastZC_us = now;

  TCCR1B  = 0;
  TCNT1   = 0;
  OCR1A   = (uint32_t)phaseDelay * 2;
  TIFR1  |= (1 << OCF1A);
  TIMSK1 |= (1 << OCIE1A);
  TCCR1A  = 0;
  TCCR1B  = (1 << WGM12) | (1 << CS11);
}

void setup() {
  Serial.begin(115200);
  while (!Serial);

  pinMode(PIN_ZC,    INPUT_PULLUP);
  pinMode(PIN_FIRE,  OUTPUT);
  pinMode(PIN_RELAY, OUTPUT);
  digitalWrite(PIN_FIRE,  LOW);
  digitalWrite(PIN_RELAY, LOW);

  TCCR1A = 0; TCCR1B = 0; TCNT1 = 0;

  attachInterrupt(digitalPinToInterrupt(PIN_ZC), zcISR, FALLING);

  Serial.println(F("================================="));
  Serial.println(F("  AC Dimmer Timer1 v2"));
  Serial.println(F("================================="));
  Serial.println(F("  0-100=brightness"));
  Serial.println(F("  r=relay ON  s=relay OFF"));
  Serial.println(F("=================================\n"));
}

void setSpeed(int pct) {
  brightness = constrain(pct, 0, 100);
  phaseDelay = map(brightness, 0, 100, 9500, 1500);
  Serial.print(F("Brightness: ")); Serial.print(brightness);
  Serial.print(F("%  Delay: ")); Serial.print(phaseDelay);
  Serial.println(F(" µs"));
}

void loop() {
  if (Serial.available()) {
    char c = Serial.peek();
    if      (c=='r'||c=='R') { Serial.read(); digitalWrite(PIN_RELAY,HIGH); Serial.println(F("Relay ON")); }
    else if (c=='s'||c=='S') { Serial.read(); digitalWrite(PIN_RELAY,LOW);  Serial.println(F("Relay OFF")); }
    else if (isDigit(c)) {
      int val = Serial.parseInt();
      while (Serial.available()) Serial.read();
      setSpeed(val);
    }
    else Serial.read();
  }
}
