#ifndef SLAVE_CONFIG_H
#define SLAVE_CONFIG_H
// Default requested mode: no external ARM/STOP button is required.
// Set to 1 only if a normally-closed STOP contact is wired D3 -> GND.
#define USE_PHYSICAL_STOP 0
#define STOP_PIN 3
#define PWM_OE 5
#if USE_PHYSICAL_STOP != 0 && USE_PHYSICAL_STOP != 1
#error "USE_PHYSICAL_STOP must be 0 or 1"
#endif
#endif
