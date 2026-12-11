// Link the real autowp driver against an MCP2515 SPI/register model.
#include <cassert>
#include <cstdio>
#include "can_io.h"
#include "protocol.h"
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
    bool rx0Cleared=reg==0x2C && (regs[reg]&1) && !(value&1);
    regs[reg]=value;
    // CANSTAT reports operating mode; it does not echo CANCTRL.OSM.
    if(reg==0x0F && !(ignoreNormal && (value&0xE0)==0))regs[0x0E]=value&0xE0;
    if(rx0Cleared && afterRx0Clear){auto callback=afterRx0Clear;afterRx0Clear=nullptr;callback();}
}
uint8_t SPIClass::transfer(uint8_t value){
    if(absent)return absentValue;
    unsigned p=phase++;
    if(p==0){instruction=value;if(value==0xC0)reset();return 0;}
    if(instruction==0xA0){
        return (regs[0x2C]&3)|((regs[0x30]&8)?4:0)|((regs[0x50]&8)?0x40:0);
    }
    if(p==1){address=value;return 0;}
    if(instruction==0x03){
        uint8_t reg=address++;
        if(reg==0x66 && duringRx0Read){auto callback=duringRx0Read;duringRx0Read=nullptr;callback();}
        return regs[reg];
    }
    if(instruction==0x02){write(address++,value);return 0;}
    if(instruction==0x05){
        if(p==2)mask=value;
        else if(p==3)write(address,(regs[address]&~mask)|(value&mask));
        return 0;
    }
    assert(false && "Unsupported SPI instruction");return 0;
}
static void fillRx(unsigned buffer,uint8_t marker){
    unsigned base=buffer?0x71:0x61;
    SPI.regs[base]=0x40;SPI.regs[base+1]=0; // Standard ID0x200.
    SPI.regs[base+2]=SPI.regs[base+3]=0;SPI.regs[base+4]=1;
    SPI.regs[base+5]=marker;SPI.regs[0x2C]|=(uint8_t)(1U<<buffer);
}
static void refillRx0(){fillRx(0,2);}
static void rolloverDuringRead(){fillRx(1,1);}
static can_frame rolloverFragment;
static void fillRxFrame(unsigned buffer,const can_frame &frame){
    unsigned base=buffer?0x71:0x61;
    SPI.regs[base]=(uint8_t)(frame.can_id>>3);SPI.regs[base+1]=(uint8_t)(frame.can_id<<5);
    SPI.regs[base+2]=SPI.regs[base+3]=0;SPI.regs[base+4]=frame.can_dlc;
    memcpy(SPI.regs+base+5,frame.data,frame.can_dlc);SPI.regs[0x2C]|=(uint8_t)(1U<<buffer);
}
static void refillFragment(){fillRxFrame(0,rolloverFragment);}
static void assembledRollover(RobotCAN &bus,MCP2515 &upstream,bool fixed){
    pose_t pose={{10,20,20,-10,5,6,7,8},20},result;
    uint8_t packet[WIRE_CAP];size_t length=pose_packet(&pose,packet);assert(length);
    can_frame fragments[20]={};unsigned count=0;
    for(size_t offset=0;offset<length;offset+=4){
        can_frame &f=fragments[count];unsigned size=length-offset>4?4:(unsigned)(length-offset);
        f.can_id=CAN_MOVE;f.can_dlc=(uint8_t)(size+4);f.data[0]=123;f.data[2]=9;
        f.data[3]=(uint8_t)(count|(offset+size==length?0x80:0));memcpy(f.data+4,packet+offset,size);count++;
    }
    fillRxFrame(0,fragments[0]);fillRxFrame(1,fragments[1]);
    rolloverFragment=fragments[2];SPI.afterRx0Clear=refillFragment;
    assembly_t assembly;assembly_reset(&assembly);bool failed=false,complete=false;
    for(unsigned i=0;i<count;i++){
        if(i>=3)fillRxFrame(0,fragments[i]);
        can_frame frame={};
        assert(fixed?bus.receive(frame):upstream.readMessage(&frame)==MCP2515::ERROR_OK);
        int status=assembly_feed(&assembly,frame.data,frame.can_dlc,123,i,&result);
        if(status<0){failed=true;assert(assembly.error==RX_FAULT_ORDER);}
        if(status==1)complete=true;
    }
    assert(SPI.regs[0x2D]==0 && failed!=fixed && complete==fixed);
    if(fixed)assert(!memcmp(pose.angle,result.angle,sizeof(pose.angle)));
    can_frame frame={};assert(!bus.receive(frame));
}
static void rxOrdering(RobotCAN &bus,MCP2515 &upstream){
    // Older fragment1 waits in RXB1. Fragment2 arrives as fragment0 is read.
    // Installed readMessage(frame*) then returns 0,2,1 despite no overflow.
    fillRx(0,0);fillRx(1,1);SPI.afterRx0Clear=refillRx0;
    can_frame frame={};
    assert(upstream.readMessage(&frame)==MCP2515::ERROR_OK && frame.data[0]==0);
    assert(upstream.readMessage(&frame)==MCP2515::ERROR_OK && frame.data[0]==2);
    assert(upstream.readMessage(&frame)==MCP2515::ERROR_OK && frame.data[0]==1);
    assert(SPI.regs[0x2D]==0); // This defect does not require EFLG overflow.
    fillRx(0,0);fillRx(1,1);SPI.afterRx0Clear=refillRx0;
    for(uint8_t expected=0;expected<3;expected++){
        assert(bus.receive(frame) && frame.data[0]==expected);
    }
    assert(!bus.receive(frame));
    // RXB1 fills after the initial READ STATUS, during the SPI read of RXB0.
    fillRx(0,0);SPI.duringRx0Read=rolloverDuringRead;SPI.afterRx0Clear=refillRx0;
    for(uint8_t expected=0;expected<3;expected++)assert(bus.receive(frame) && frame.data[0]==expected);
    assert(!bus.receive(frame));
    fillRx(0,3);fillRx(1,4); // Empty-queue observation resets preference.
    assert(bus.receive(frame) && frame.data[0]==3);
    assert(bus.receive(frame) && frame.data[0]==4);
    assert(!bus.receive(frame));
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
    rxOrdering(bus,upstream);
    assembledRollover(bus,upstream,false); // Old reader: valid MOVE -> ORDER fault.
    assembledRollover(bus,upstream,true);  // Fixed reader: same bytes -> valid pose.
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
    std::puts("PASS: actual autowp init/OSM/TX/abort; RX rollover0,2,1 reproduced and fixed through real MOVE assembly with EFLG00; SPI diagnostics");
}
