#pragma once
#include <Arduino.h>

// Only a debounced press after a stable release generates an event.
class MomentaryButton {
    bool raw = true, stable = true;
    uint32_t changedAt = 0;
public:
    bool pressed(bool level, uint32_t now) {
        if (level != raw) {
            raw = level;
            changedAt = now;
        }
        if (raw == stable || now - changedAt < 30U) return false;
        stable = raw;
        return stable;
    }
};
