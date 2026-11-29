#pragma once
#include <stdint.h>
struct FakeEEPROM {
    uint16_t token=10;
    uint32_t boot=100;
    void get(int,uint32_t &out){out=boot;}
    void put(int,uint32_t value){boot=value;}
    void get(int,uint16_t &out){out=token;}
    void put(int,uint16_t value){token=value;}
};
extern FakeEEPROM EEPROM;
