#ifndef TEST_SPI_H
#define TEST_SPI_H
#include "Arduino.h"
constexpr uint8_t MSBFIRST=1,SPI_MODE0=0;
struct SPISettings { SPISettings(uint32_t,uint8_t,uint8_t){} };
class SPIClass {
public:
    uint8_t regs[256]={};
    uint8_t instruction=0,address=0,mask=0;
    unsigned phase=0;
    bool absent=false,ignoreOSM=false,ignoreNormal=false;
    uint8_t absentValue=0xFF;
    void (*afterRx0Clear)()=nullptr;
    void (*duringRx0Read)()=nullptr;
    void begin(){}
    void beginTransaction(SPISettings){}
    void endTransaction(){}
    uint8_t transfer(uint8_t);
    void select(){phase=0;}
    void reset();
    void write(uint8_t,uint8_t);
};
extern SPIClass SPI;
#endif
