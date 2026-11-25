#ifndef SLAVE_CONFIG_H
#define SLAVE_CONFIG_H
// Default requested mode: no external ARM/STOP button is required.
// Set to 1 only if a normally-closed STOP contact is wired D3 -> GND.
#define USE_PHYSICAL_STOP 0
#define STOP_PIN 3
#define PWM_OE 5
// One degree per interval; floor applies even to a faster incoming MOVE.
#define SLAVE_MIN_STEP_MS 40U
#if SLAVE_MIN_STEP_MS < 5 || SLAVE_MIN_STEP_MS > 40
#error "SLAVE_MIN_STEP_MS must be 5..40"
#endif
#if USE_PHYSICAL_STOP != 0 && USE_PHYSICAL_STOP != 1
#error "USE_PHYSICAL_STOP must be 0 or 1"
#endif
#endif
