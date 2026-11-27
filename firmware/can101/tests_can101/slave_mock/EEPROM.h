#pragma once
#include <stdint.h>
struct FakeEEPROM {
    uint16_t token=10;
    void get(int,uint16_t &out){out=token;}
    void put(int,uint16_t value){token=value;}
};
extern FakeEEPROM EEPROM;
