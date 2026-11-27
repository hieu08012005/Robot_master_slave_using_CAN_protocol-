#ifndef SLAVE_CONFIG_H
#define SLAVE_CONFIG_H
// Default requested mode: no external ARM/STOP button is required.
// Set to 1 only if a normally-closed STOP contact is wired D3 -> GND.
#define USE_PHYSICAL_STOP 0
#define STOP_PIN 3
#define PWM_OE 5
// Nominal milliseconds per degree before applying the S-curve speed scale.
#define SLAVE_MIN_STEP_MS 20U
// 1.5 shortens nominal travel time to 1/1.5. Valid range: 0.05..10.
// The 150ms minimum segment duration still applies. Recompile/reflash to change.
#ifndef SPEED_SCALE
#define SPEED_SCALE 1.5f
#endif
#define SLAVE_UPDATE_INTERVAL_MS 15U
#define SLAVE_MIN_DURATION_MS 150U
#if SLAVE_MIN_STEP_MS < 5 || SLAVE_MIN_STEP_MS > 40
#error "SLAVE_MIN_STEP_MS must be 5..40"
#endif
#if USE_PHYSICAL_STOP != 0 && USE_PHYSICAL_STOP != 1
#error "USE_PHYSICAL_STOP must be 0 or 1"
#endif
#endif
