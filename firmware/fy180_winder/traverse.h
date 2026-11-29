#ifndef TRAVERSE_H
#define TRAVERSE_H

#include <Arduino.h>
#include "config.h"

// NEMA17 + A4988 traverse with AccelStepper ramping.
// Steps per spindle revolution = WIRE_DIAM_MM / MM_PER_STEP.
// Reverses on soft limits (configured traverse width) and as a safety
// fallback if a hardware endstop is hit.

void Traverse_init();

// Service stepper. Call from loop() as fast as possible.
void Traverse_service();

// Begin homing toward LEFT endstop, back off HOMING_BACKOFF_MM, then move
// to TRAVERSE_START_OFFSET_MM. Done when Traverse_homing_done() returns true.
void Traverse_start_homing();
bool Traverse_homing_done();

// Configure soft limits and mode at the start of a wind. Direction is
// reset to +X (toward right). Call after homing, before RUNNING.
void Traverse_start_winding(float traverse_width_mm, WindMode mode);

// Called by main loop when a forward spindle revolution completes.
// Advances traverse by one wire diameter; reverses near the soft limits.
void Traverse_on_spindle_rev();

// Decelerated stop. Used on stop / fault.
void Traverse_stop();

#endif // TRAVERSE_H
