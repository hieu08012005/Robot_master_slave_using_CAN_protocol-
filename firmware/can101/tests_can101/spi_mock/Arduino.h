#ifndef TEST_ARDUINO_H
#define TEST_ARDUINO_H
#include <cstdint>
#include <cstring>
constexpr uint8_t LOW=0,HIGH=1,OUTPUT=1;
void pinMode(uint8_t,uint8_t);
void digitalWrite(uint8_t,uint8_t);
unsigned long millis();
void delay(unsigned long);
#endif
