#include "traverse.h"
#include "config.h"
#include <AccelStepper.h>

static AccelStepper s_stepper(AccelStepper::DRIVER, PIN_STEP, PIN_DIR);

// Homing sub-state
enum HomingPhase : uint8_t {
  H_IDLE = 0,
  H_SEEK_LEFT,    // Move toward LEFT endstop
  H_BACKOFF,      // Back off so the switch releases
  H_GOTO_START,   // Move to start offset
  H_DONE,
};
static HomingPhase s_homing = H_IDLE;

static int32_t s_steps_per_wire    = 0;   // ~102 steps for AWG42
static int32_t s_left_limit_steps  = 0;
static int32_t s_right_limit_steps = 0;
static int8_t  s_direction         = +1;  // +1 = toward right
static WindMode s_mode             = MODE_PRECISION;
static bool    s_winding_active    = false;

static bool endstop_left()  { return digitalRead(PIN_ENDSTOP_L) == LOW; }
static bool endstop_right() { return digitalRead(PIN_ENDSTOP_R) == LOW; }

void Traverse_init() {
  pinMode(PIN_ENDSTOP_L, INPUT_PULLUP);
  pinMode(PIN_ENDSTOP_R, INPUT_PULLUP);

  s_stepper.setMaxSpeed(STEPPER_MAX_SPEED);
  s_stepper.setAcceleration(STEPPER_ACCEL);
  s_stepper.setCurrentPosition(0);

  s_homing = H_IDLE;
  s_winding_active = false;
}

void Traverse_start_homing() {
  s_winding_active = false;
  s_homing = H_SEEK_LEFT;
  s_stepper.setMaxSpeed(STEPPER_HOMING_SPEED);
  s_stepper.setAcceleration(STEPPER_ACCEL);
  // Drive far left; abort on endstop.
  s_stepper.moveTo(-(int32_t)(MAX_TRAVERSE_MM * STEPS_PER_MM * 1.5f));
}

bool Traverse_homing_done() { return s_homing == H_DONE; }

void Traverse_service() {
  switch (s_homing) {
    case H_SEEK_LEFT:
      if (endstop_left()) {
        s_stepper.stop();                  // ramped halt
        s_stepper.setCurrentPosition(0);
        // Back off in +X until switch releases
        s_stepper.moveTo((int32_t)(HOMING_BACKOFF_MM * STEPS_PER_MM));
        s_homing = H_BACKOFF;
      } else {
        s_stepper.run();
      }
      break;

    case H_BACKOFF:
      s_stepper.run();
      if (s_stepper.distanceToGo() == 0 && !endstop_left()) {
        // Treat backed-off position as logical zero (origin).
        s_stepper.setCurrentPosition(0);
        s_stepper.setMaxSpeed(STEPPER_MAX_SPEED);
        s_stepper.moveTo((int32_t)(TRAVERSE_START_OFFSET_MM * STEPS_PER_MM));
        s_homing = H_GOTO_START;
      }
      break;

    case H_GOTO_START:
      s_stepper.run();
      if (s_stepper.distanceToGo() == 0) {
        s_homing = H_DONE;
      }
      break;

    case H_DONE:
    case H_IDLE:
      s_stepper.run();
      break;
  }
}

void Traverse_start_winding(float traverse_width_mm, WindMode mode) {
  if (traverse_width_mm < MIN_TRAVERSE_MM) traverse_width_mm = MIN_TRAVERSE_MM;
  if (traverse_width_mm > MAX_TRAVERSE_MM) traverse_width_mm = MAX_TRAVERSE_MM;

  s_mode = mode;
  s_steps_per_wire = (int32_t)(WIRE_DIAM_MM * STEPS_PER_MM + 0.5f);  // ~102
  if (s_steps_per_wire < 1) s_steps_per_wire = 1;

  // Limits relative to current position (start offset = LEFT edge of wind).
  s_left_limit_steps  = s_stepper.currentPosition();
  s_right_limit_steps = s_left_limit_steps + (int32_t)(traverse_width_mm * STEPS_PER_MM);

  s_direction = +1;
  s_winding_active = (mode != MODE_MANUAL);

  s_stepper.setMaxSpeed(STEPPER_MAX_SPEED);
  s_stepper.setAcceleration(STEPPER_ACCEL);
}

void Traverse_on_spindle_rev() {
  if (!s_winding_active) return;

  int32_t step = s_steps_per_wire;
  if (s_mode == MODE_SCATTER) {
    int32_t jitter = (int32_t)(SCATTER_MAX_OFFSET_MM * STEPS_PER_MM);
    if (jitter > 0) {
      step += (int32_t)random(-jitter, jitter + 1);
      if (step < 1) step = 1;
    }
  }

  int32_t cur = s_stepper.currentPosition();
  int32_t next = cur + (int32_t)s_direction * step;

  // Hard endstop fallback: forced reverse
  if (endstop_left())  { s_direction = +1; next = cur + step; }
  if (endstop_right()) { s_direction = -1; next = cur - step; }

  // Soft-limit reversal at configured traverse width
  if (s_direction > 0 && next >= s_right_limit_steps) {
    next = s_right_limit_steps;
    s_direction = -1;
  } else if (s_direction < 0 && next <= s_left_limit_steps) {
    next = s_left_limit_steps;
    s_direction = +1;
  }

  s_stepper.moveTo(next);
}

void Traverse_stop() {
  s_winding_active = false;
  s_stepper.stop();   // ramped stop
}
