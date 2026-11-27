#include <cassert>
#include <iostream>
#include <SPI.h>
#include "../code_slave_101/code_slave_101.ino"
uint32_t mockTime=0;
uint8_t MCUSR=0;
int mockOE=HIGH;
unsigned mockWrites=0;
bool mockPWMFailure=false;
void (*mockOnWrite)()=nullptr;
FakeSerial Serial;FakeWire Wire;FakeSPI SPI;FakeEEPROM EEPROM;

static void arm(){
    pose_t pose={{30,20,20,30,30,30,30,10},20};
    assert(slave_heartbeat(&state,state.token,0,mockTime));
    assert(slave_accept_pose(&state,&pose,true,mockTime));
    mockTime+=150; // One tick into curve, enough to change a duty cycle.
    for(unsigned i=0;i<10;i++){mockTime+=15;loop();}
}

static void injectStop(){
    can_frame stop={};stop.can_id=CAN_STOP;stop.can_dlc=2;
    stop.data[0]=0xE5;stop.data[1]=0x7A;canbus.rx.push_back(stop);
    mockOnWrite=nullptr;
}

static void keepalive(){
    assert(slave_heartbeat(&state,state.token,(uint8_t)(state.hb_seq+1),mockTime));
    assert(slave_pose(&state,&state.target,mockTime));
}

int main(){
    setup();
    assert(Wire.clock==400000); // PWM library begin deliberately resets it.
    assert(mockOE==HIGH && !state.armed && mockWrites==8);
    unsigned writes=mockWrites;writeJoint(0);assert(mockWrites==writes);
    arm();
    for(unsigned n=0;n<12;n++){
        writes=mockWrites;mockTime+=15;keepalive();loop();
        assert(mockWrites-writes<=1); // CAN polled between PWM transactions.
    }
    mockOnWrite=injectStop;
    while(mockOnWrite){mockTime++;keepalive();loop();}
    writes=mockWrites;mockTime++;loop();
    assert(!state.armed && !pendingPWM && mockWrites==writes);
    for(unsigned i=0;i<8;i++)assert(state.position[i]==outputPosition[i]);
    assert(Serial.text.find("[LOCK] reason=2")!=std::string::npos);
    canbus.error=0;arm();canbus.error=0x40;mockTime++;loop();
    assert(!state.armed && !pendingPWM);
    assert(Serial.text.find("CAN=0x40")!=std::string::npos);
    assert(canbus.error==0);
    // Rearm with fresh heartbeat after the CAN error was serviced.
    arm();mockPWMFailure=true;
    pose_t reverse=state.target;reverse.angle[0]=-30;
    assert(slave_pose(&state,&reverse,mockTime));
    for(unsigned n=0;n<1000 && state.armed;n++){mockTime++;keepalive();loop();}
    assert(!state.armed && !pendingPWM && mockOE==HIGH && !pwmOK);
    for(unsigned i=0;i<8;i++)assert(state.position[i]==outputPosition[i]);
    std::cout<<"PASS: actual slave .ino restores400kHz, caches duties, polls CAN between writes, cancels pending PWM on STOP/CAN/PWM faults and logs first lock\n";
}
