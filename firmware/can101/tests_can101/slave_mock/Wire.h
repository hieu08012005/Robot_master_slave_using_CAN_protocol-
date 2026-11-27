#pragma once
#include <stdint.h>
struct FakeWire {
    uint32_t clock=0;
    void begin(){clock=100000;}
    void setClock(uint32_t value){clock=value;}
    void setWireTimeout(uint32_t,bool){}
};
extern FakeWire Wire;
