#include <algorithm>
#include <cassert>
#include <cstdio>
#include <iostream>
#include <SPI.h>
#define word(high,low) ((uint16_t)(((uint16_t)(high)<<8)|(low)))
#define PSTR(text) text
#define snprintf_P snprintf
using std::min;
#include "../gateway_nano/gateway_nano.ino"
#include "slave_state.h"
uint32_t mockTime=0;
uint8_t MCUSR=0;
int mockOE=HIGH;
FakeSerial Serial;FakeSPI SPI;FakeEEPROM EEPROM;
static slave_state_t robot;
static assembly_t assembler;
static uint32_t hostSeq=0;
static unsigned tracks=0;
static void feed(const char *op){
    char body[100],frame[110];
    snprintf(body,sizeof(body),"C %u %u %u %s",bootId,epoch,++hostSeq,op);
    uint8_t sum=0;for(const char *p=body;*p;p++)sum^=*p;
    snprintf(frame,sizeof(frame),"@%s*%02X\n",body,sum);
    for(const char *p=frame;*p;p++)Serial.rx.push_back(*p);
}
static void step(unsigned ms,bool keep=true){
    for(unsigned k=0;k<ms;k++,mockTime++){
        if(mockTime%50==0){
            uint8_t low=(uint8_t)robot.token,high=(uint8_t)(robot.token>>8);
            bus.rx.push_back({CAN_STATUS,8,{1,low,high,(uint8_t)robot.armed,robot.reason,0,0,1}});
            bus.rx.push_back({CAN_CAPABILITIES,4,{1,low,high,1}});
            for(uint8_t h=0;h<2;h++){
                can_frame f={};f.can_id=h?CAN_ANGLES_B:CAN_ANGLES_A;f.can_dlc=8;
                f.data[1]=h;f.data[6]=low;f.data[7]=high;
                for(uint8_t j=0;j<4;j++)f.data[2+j]=(uint8_t)robot.current[h*4+j];
                bus.rx.push_back(f);
            }
            if(keep && moving()){feed("HB");feed("TRACK 12 0 0 0 0 0 0 6 40");}
        }
        loop();
        for(const auto &f:bus.tx){
            if(f.can_id==CAN_STOP){slave_lock(&robot,LOCK_STOP);assembly_reset(&assembler);}
            if(f.can_id==CAN_HEARTBEAT)slave_heartbeat(&robot,word(f.data[2],f.data[1]),f.data[3],mockTime);
            if(f.can_id==CAN_MOVE || f.can_id==CAN_TRACK){
                pose_t p;int result=assembly_feed(&assembler,f.data,f.can_dlc,robot.token,mockTime,&p);
                assert(result>=0);
                if(result==1){
                    if(f.can_id==CAN_TRACK){tracks++;assert(slave_accept_track(&robot,&p,true,mockTime));}
                    else assert(slave_accept_pose(&robot,&p,true,mockTime));
                }
            }
        }
        bus.tx.clear();slave_step(&robot,mockTime);
    }
}
int main(){
    slave_init(&robot,12);assembly_reset(&assembler);setup();step(200);
    assert(!moving() && !robot.armed && Serial.text.find("@G1 ")!=std::string::npos);
    assert(!localPermit && !programBlocked);
    feed("START MANUAL");step(100);assert(!moving());
    feed("START PLAYBACK");step(1500);assert(moving() && home && robot.current[0]==0 && tracks==0);
    step(4000);assert(!home && trackReady && tracks && robot.current[0]==12 && robot.current[7]==6);
    Serial.rx.push_back('!');step(200);assert(!moving() && !programBlocked && !localPermit);
    // Recovery starts at the held pose, with no HOME waypoint.
    mockPins[PERMIT_PIN]=HIGH;step(40);mockPins[PERMIT_PIN]=LOW;step(40);
    feed("START RESUME PLAYBACK");step(300);
    assert(moving() && !home && robot.current[0]==12 && robot.current[7]==6);
    Serial.rx.push_back('!');step(200);
    mockPins[PERMIT_PIN]=HIGH;step(40);mockPins[PERMIT_PIN]=LOW;step(40);
    feed("START RESUME ENCODER");step(300);
    assert(moving() && !home && robot.current[0]==12 && robot.current[7]==6);
    feed("MOVE 13 0 0 0 0 0 0 6 20");step(100);
    assert(robot.current[0]>=12 && robot.current[0]<=13);
    feed("FAULT");step(200);
    feed("START RESUME PLAYBACK");step(100);assert(!moving());
    mockPins[PERMIT_PIN]=HIGH;step(40);mockPins[PERMIT_PIN]=LOW;step(40);
    feed("START HOME");step(6000);
    assert(!moving() && !robot.armed && why==1);
    for(unsigned i=0;i<8;i++)assert(robot.current[i]==0);
    feed("START PLAYBACK");step(300);assert(moving()); // Fresh explicit play needs no permit.
    mockPins[ESTOP_PIN]=HIGH;step(1);
    assert(!moving() && !localPermit && !robot.armed && why==7 && mockPins[BUZZER_PIN]==HIGH);
    mockPins[ESTOP_PIN]=LOW;step(60);
    assert(!localEstop && !localPermit && mockPins[BUZZER_PIN]==LOW);
    feed("START PLAYBACK");step(100);assert(!moving());
    mockPins[PERMIT_PIN]=HIGH;step(40);mockPins[PERMIT_PIN]=LOW;step(40);
    feed("START PLAYBACK");step(300);assert(moving());
    step(700,false);assert(!moving() && !robot.armed && why==2);
    feed("HB");step(200,false);assert(!moving() && programBlocked);
    feed("START PLAYBACK");step(100);assert(!moving());
    mockPins[PERMIT_PIN]=HIGH;step(40);mockPins[PERMIT_PIN]=LOW;step(40);
    assert(!programBlocked);
    feed("START RECORD_FOLLOW");step(300);assert(moving());
    feed("FAULT");step(100);assert(!moving() && programBlocked && why==8);
    Serial.rx.push_back('!');step(100);
    feed("START PLAYBACK");step(100);assert(!moving() && programBlocked);
    std::cout<<"PASS: real gateway sketch UART -> CAN -> slave, no-permit programs, HOME/TRACK, E-stop/watchdog/FAULT latch\n";
}
