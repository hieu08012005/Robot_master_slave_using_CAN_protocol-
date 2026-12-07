#pragma once
#include <Arduino.h>

// Active buzzer input, HIGH = on. Millis-based patterns leave CAN/UART responsive.
class PanelBuzzer {
public:
    enum Pattern : uint8_t { SILENT, PERMIT, RUN, STOP, EMERGENCY };
    explicit PanelBuzzer(uint8_t pin) : pin_(pin) {}

    void begin() {
        digitalWrite(pin_, LOW);
        pinMode(pin_, OUTPUT);
    }

    void play(Pattern pattern, uint32_t now) {
        pattern_ = pattern;
        started_ = now;
        service(now);
    }

    void service(uint32_t now) {
        const uint32_t elapsed = now - started_;
        bool on = false;
        switch (pattern_) {
        case PERMIT: on = elapsed < 85; break;
        case RUN: on = elapsed < 90 || (elapsed >= 170 && elapsed < 310); break;
        case STOP: on = elapsed < 240; break;
        case EMERGENCY: on = elapsed % 1000U < 500U; break;
        default: break;
        }
        if (on != on_) {
            digitalWrite(pin_, on ? HIGH : LOW);
            on_ = on;
        }
    }

private:
    uint8_t pin_;
    Pattern pattern_ = SILENT;
    uint32_t started_ = 0;
    bool on_ = false;
};
