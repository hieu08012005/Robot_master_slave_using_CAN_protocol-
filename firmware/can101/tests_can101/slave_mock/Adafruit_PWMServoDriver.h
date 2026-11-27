#pragma once
#include "Wire.h"
#include <stdint.h>
extern unsigned mockWrites;
extern bool mockPWMFailure;
extern void (*mockOnWrite)();
class Adafruit_PWMServoDriver {
public:
    explicit Adafruit_PWMServoDriver(int){}
    bool begin(){Wire.begin();return true;}
    void setOscillatorFrequency(uint32_t){}
    void setPWMFreq(unsigned){}
    uint8_t setPWM(uint8_t,uint16_t,uint16_t){mockWrites++;if(mockOnWrite)mockOnWrite();return mockPWMFailure?1:0;}
};
