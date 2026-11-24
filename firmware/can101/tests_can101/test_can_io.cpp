// Link the real autowp driver against an MCP2515 SPI/register model.
#include <cassert>
#include <cstdio>
#include "can_io.h"
SPIClass SPI;
static unsigned long ticks=0;
void pinMode(uint8_t,uint8_t){}
void digitalWrite(uint8_t,uint8_t level){if(level==LOW)SPI.select();}
unsigned long millis(){return ticks++;}
void delay(unsigned long ms){ticks+=ms;}
void SPIClass::reset(){
    std::memset(regs,0,sizeof(regs));regs[0x0E]=0x80;regs[0x0F]=0x87;
}
void SPIClass::write(uint8_t reg,uint8_t value){
    if(reg==0x0F && ignoreOSM)value&=~0x08;
    regs[reg]=value;
    // CANSTAT reports operating mode; it does not echo CANCTRL.OSM.
    if(reg==0x0F && !(ignoreNormal && (value&0xE0)==0))regs[0x0E]=value&0xE0;
}
uint8_t SPIClass::transfer(uint8_t value){
    if(absent)return absentValue;
    unsigned p=phase++;
    if(p==0){instruction=value;if(value==0xC0)reset();return 0;}
    if(instruction==0xA0){
        return ((regs[0x30]&8)?4:0)|((regs[0x50]&8)?0x40:0);
    }
    if(p==1){address=value;return 0;}
    if(instruction==0x03)return regs[address++];
    if(instruction==0x02){write(address++,value);return 0;}
    if(instruction==0x05){
        if(p==2)mask=value;
        else if(p==3)write(address,(regs[address]&~mask)|(value&mask));
        return 0;
    }
    assert(false && "Unsupported SPI instruction");return 0;
}
int main(){
    SPI.reset();
    MCP2515 upstream(10,1000000,&SPI);
    assert(upstream.reset()==MCP2515::ERROR_OK);
    assert(upstream.setBitrate(CAN_125KBPS,MCP_8MHZ)==MCP2515::ERROR_OK);
    // Reproduce the installed 1.3.1 bug: chip is normal/OSM, API says FAIL.
    assert(upstream.setNormalOneShotMode()==MCP2515::ERROR_FAIL);
    assert((SPI.regs[0x0F]&0xE8)==8 && (SPI.regs[0x0E]&0xE0)==0);
    RobotCAN bus(10);
    assert(bus.begin());
    RobotCAN::Diagnostic d=bus.diagnostic();
    assert(d.stage==RobotCAN::INIT_OK && d.libraryError==MCP2515::ERROR_OK);
    assert(d.cnf1==1 && d.cnf2==0xB1 && d.cnf3==0x85);
    assert((SPI.regs[0x0F]&0xE8)==8 && (SPI.regs[0x0E]&0xE0)==0);
    assert(SPI.regs[0x2A]==1 && SPI.regs[0x29]==0xB1 && SPI.regs[0x28]==0x85);
    uint8_t stop[]={0xE5,0x7A};
    assert(bus.send(0x080,stop,2,true));
    SPI.regs[0x2D]=0x15;SPI.regs[0x1C]=128;
    d=bus.diagnostic();assert(d.errorFlags==0x15 && d.txErrors==128);
    assert((SPI.regs[0x50]&8)!=0 && SPI.regs[0x55]==2);
    assert(SPI.regs[0x56]==0xE5 && SPI.regs[0x57]==0x7A);
    assert(!bus.send(0x080,stop,2,true)); // Busy STOP buffer is not overwritten.
    assert(bus.send(0x100,stop,2));
    assert((SPI.regs[0x30]&8)!=0);
    bus.abortMotion();
    assert((SPI.regs[0x30]&8)==0 && (SPI.regs[0x50]&8)!=0);
    SPI.ignoreOSM=true;
    assert(!bus.begin()); // Never silently accept normal auto-retry mode.
    assert(bus.diagnostic().stage==RobotCAN::INIT_ONE_SHOT);
    SPI.ignoreOSM=false;SPI.ignoreNormal=true;
    assert(!bus.begin());
    d=bus.diagnostic();assert(d.stage==RobotCAN::INIT_NORMAL && (d.status&0xE0)==0x80);
    SPI.ignoreNormal=false;
    SPI.ignoreOSM=false;SPI.absent=true;
    assert(!bus.begin());
    d=bus.diagnostic();assert(d.stage==RobotCAN::INIT_RESET && d.control==0xFF && d.status==0xFF);
    SPI.absentValue=0;
    assert(!bus.begin());
    d=bus.diagnostic();assert(d.stage==RobotCAN::INIT_RESET && d.control==0 && d.status==0);
    std::puts("PASS: actual autowp driver init/OSM/TX/abort; diagnostics distinguish OK, NORMAL/OSM failure and SPI FF/00");
}
