#include "ac_dimmer.h"
#include "config.h"

// ===== Module state =====
static volatile uint16_t s_phase_delay_us = PHASE_MAX_US;  // start near-stop
static volatile bool     s_relay_on       = false;
static volatile uint32_t s_last_zcd_ms    = 0;
static uint8_t           s_speed_pct      = 0;

// Soft-stop ramp state (loop context, not ISR)
static bool     s_soft_stopping  = false;
static uint32_t s_soft_start_ms  = 0;
static uint16_t s_soft_start_us  = PHASE_MAX_US;

// ===== Helpers =====
static inline uint16_t pct_to_delay(uint8_t pct) {
  if (pct > 100) pct = 100;
  // 0% -> PHASE_MAX_US (latest fire = least power)
  // 100% -> PHASE_MIN_US (earliest fire = most power)
  uint32_t span = (uint32_t)(PHASE_MAX_US - PHASE_MIN_US);
  return (uint16_t)(PHASE_MAX_US - (span * pct) / 100UL);
}

// ===== ISRs =====
// Zero-cross: schedule TRIAC fire via Timer1 compare A, fire-end via compare B.
// Timer1 prescaler /8, F_CPU=16MHz -> 0.5us/tick -> 2 ticks/us.
static void zcd_isr() {
  s_last_zcd_ms = millis();

  if (!s_relay_on) return;  // Don't fire when relay is open

  uint16_t d = s_phase_delay_us;
  if (d > PHASE_MAX_US) d = PHASE_MAX_US;
  if (d < PHASE_MIN_US) d = PHASE_MIN_US;

  TCNT1  = 0;
  OCR1A  = (uint16_t)(d) * 2;
  OCR1B  = (uint16_t)(d + TRIAC_PULSE_US) * 2;
  TIFR1  = (1 << OCF1A) | (1 << OCF1B);
  TIMSK1 |= (1 << OCIE1A) | (1 << OCIE1B);
}

ISR(TIMER1_COMPA_vect) {
  // D3 = PD3 on ATmega328P
  PORTD |= (1 << PD3);
  TIMSK1 &= ~(1 << OCIE1A);
}

ISR(TIMER1_COMPB_vect) {
  PORTD &= ~(1 << PD3);
  TIMSK1 &= ~(1 << OCIE1B);
}

// ===== Public API =====
void AC_init() {
  pinMode(PIN_TRIAC_FIRE, OUTPUT);
  digitalWrite(PIN_TRIAC_FIRE, LOW);

  pinMode(PIN_RELAY, OUTPUT);
  digitalWrite(PIN_RELAY, LOW);

  pinMode(PIN_ZERO_CROSS, INPUT);

  noInterrupts();
  TCCR1A = 0;
  TCCR1B = (1 << CS11);   // /8 prescaler
  TCNT1  = 0;
  TIMSK1 = 0;
  interrupts();

  attachInterrupt(digitalPinToInterrupt(PIN_ZERO_CROSS), zcd_isr, RISING);

  s_phase_delay_us = PHASE_MAX_US;
  s_speed_pct      = 0;
  s_relay_on       = false;
  s_last_zcd_ms    = 0;
  s_soft_stopping  = false;
}

void AC_set_speed_pct(uint8_t pct) {
  if (pct > 100) pct = 100;
  s_speed_pct = pct;
  uint16_t d = pct_to_delay(pct);
  noInterrupts();
  s_phase_delay_us = d;
  interrupts();
  s_soft_stopping = false;
}

uint8_t AC_get_speed_pct() { return s_speed_pct; }

void AC_begin_soft_stop() {
  noInterrupts();
  s_soft_start_us = s_phase_delay_us;
  interrupts();
  s_soft_start_ms = millis();
  s_soft_stopping = true;
}

bool AC_soft_stop_done() {
  if (!s_soft_stopping) return true;
  uint32_t elapsed = millis() - s_soft_start_ms;
  if (elapsed >= SOFT_STOP_MS) {
    noInterrupts();
    s_phase_delay_us = PHASE_STOP_US;
    interrupts();
    s_soft_stopping = false;
    return true;
  }
  uint16_t span = PHASE_STOP_US - s_soft_start_us;
  uint16_t cur  = s_soft_start_us + (uint16_t)((uint32_t)span * elapsed / SOFT_STOP_MS);
  noInterrupts();
  s_phase_delay_us = cur;
  interrupts();
  return false;
}

void AC_relay_on() {
  // Prime the ZCD watchdog so it doesn't false-fault before the first half-cycle.
  noInterrupts();
  s_last_zcd_ms = millis();
  interrupts();
  digitalWrite(PIN_RELAY, HIGH);
  s_relay_on = true;
}

void AC_relay_off() {
  digitalWrite(PIN_RELAY, LOW);
  s_relay_on = false;
  noInterrupts();
  TIMSK1 &= ~((1 << OCIE1A) | (1 << OCIE1B));
  interrupts();
  digitalWrite(PIN_TRIAC_FIRE, LOW);
}

bool AC_is_relay_on() { return s_relay_on; }

void AC_emergency_off() {
  noInterrupts();
  TIMSK1 &= ~((1 << OCIE1A) | (1 << OCIE1B));
  s_phase_delay_us = PHASE_STOP_US;
  s_soft_stopping  = false;
  interrupts();
  digitalWrite(PIN_TRIAC_FIRE, LOW);
  digitalWrite(PIN_RELAY, LOW);
  s_relay_on = false;
  s_speed_pct = 0;
}

uint32_t AC_last_zcd_ms() {
  uint32_t v;
  noInterrupts();
  v = s_last_zcd_ms;
  interrupts();
  return v;
}
