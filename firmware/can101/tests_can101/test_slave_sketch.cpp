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

static void verifyPanel(){
    loop();mockTime+=50;loop();
    assert(!localPermit && !state.heartbeat_seen);
    canbus.rx.push_back({CAN_HEARTBEAT,4,{1,(uint8_t)state.token,(uint8_t)(state.token>>8),0}});
    loop();assert(!state.heartbeat_seen);
    mockPins[PERMIT_PIN]=LOW;loop();mockTime+=31;loop();
    assert(localPermit && !state.armed && mockOE==HIGH);
    injectStop();loop();assert(localPermit);
    uint16_t token=state.token;
    canbus.rx.push_back({CAN_STOP,3,{0xe5,0x7a,STOP_REVOKE}});
    loop();assert(!localPermit && state.token!=token);
    mockTime+=100;loop();assert(!localPermit); // A held button cannot re-grant.
    mockPins[PERMIT_PIN]=HIGH;loop();mockTime+=31;loop();
    mockPins[PERMIT_PIN]=LOW;loop();mockTime+=31;loop();assert(localPermit);
    const pose_t target={{10,0,0,0,0,0,0,0},40};
    uint8_t wire[WIRE_CAP];
    const size_t length=pose_packet(&target,wire);
    assert(length);
    const uint8_t low=(uint8_t)state.token, high=(uint8_t)(state.token>>8);
    canbus.rx.push_back({CAN_HEARTBEAT,4,{1,low,high,0}});
    for(size_t offset=0;offset<length;offset+=4){
        const uint8_t count=(uint8_t)(length-offset>4 ? 4 : length-offset);
        const uint8_t part=(uint8_t)((offset/4) | (offset+count==length ? 0x80 : 0));
        can_frame fragment={CAN_MOVE,(uint8_t)(count+4),{low,high,1,part}};
        memcpy(fragment.data+4,wire+offset,count);
        canbus.rx.push_back(fragment);
    }
    loop();assert(state.armed && mockOE==LOW);
    mockPins[STOP_PIN]=HIGH;canOK=false;
    loop();assert(localEstop && !localPermit && !state.armed && !pendingPWM);
    mockPins[STOP_PIN]=LOW;mockTime+=31;loop();
    assert(!localEstop && !localPermit);
    mockPins[PERMIT_PIN]=HIGH;canOK=true;loop();mockTime+=31;loop();
}

static void keepalive(){
    assert(slave_heartbeat(&state,state.token,(uint8_t)(state.hb_seq+1),mockTime));
    assert(slave_pose(&state,&state.target,mockTime));
}

static void coherentTelemetry(){
    canbus.tx.clear();telemetryPhase=0;
    outputPosition[1]=10;outputPosition[2]=9;
    sendAngles(mockTime);
    assert(canbus.tx.empty() && telemetryPhase==0);
    // Once both shoulders agree, transmit the actual snapshot unchanged.
    outputPosition[2]=10;
    sendAngles(mockTime+20);
    assert(canbus.tx.size()==1 && telemetryPhase==1);
    assert(canbus.tx.back().data[3]==10 && canbus.tx.back().data[4]==10);
    outputPosition[3]=25; // Second half must still use the captured pose.
    sendAngles(mockTime+40);
    assert(canbus.tx.size()==2 && telemetryPhase==0);
    assert(telemetryPose[3]==0);
    for(unsigned i=0;i<8;i++)outputPosition[i]=0;
    canbus.tx.clear();
}

static void checkTelemetryPairs(){
    for(const auto &frame:canbus.tx){
        if(frame.can_id==CAN_ANGLES_A)assert(frame.data[3]==frame.data[4]);
    }
    canbus.tx.clear();
}
static void fragmentDiagnostics(){
    arm();canbus.tx.clear();Serial.txFree=0;
    can_frame fragment={};fragment.can_id=CAN_MOVE;fragment.can_dlc=8;
    fragment.data[0]=(uint8_t)state.token;fragment.data[1]=(uint8_t)(state.token>>8);
    fragment.data[2]=7;fragment.data[3]=0;memcpy(fragment.data+4,"MOVE",4);
    canbus.rx.push_back(fragment);fragment.data[3]=2;canbus.rx.push_back(fragment);
    loop();
    assert(!state.armed && lockLogPending && rxLogPending);
    bool diagnostic=false;
    for(const auto &frame:canbus.tx)if(frame.can_id==CAN_RX_DIAGNOSTIC){
        diagnostic=true;assert(frame.data[3]==RX_FAULT_ORDER && frame.data[4]==7);
        assert(frame.data[5]==2 && frame.data[6]==1 && frame.data[7]==0);
    }
    assert(diagnostic);
    stopRobot(LOCK_STOP); // Later STOP must not overwrite the captured cause.
    Serial.txFree=63;loop();loop();
    assert(!rxLogPending && Serial.text.find("[RX] fault=2 seq=7 got=2 need=1")!=std::string::npos);
    arm();canbus.tx.clear();
    uint8_t packet[WIRE_CAP];size_t length=pose_packet(&state.target,packet);assert(length);
    packet[length-1]^=1; // Same valid angles, incorrect CRC.
    for(size_t offset=0;offset<length;offset+=4){
        uint8_t count=(uint8_t)(length-offset>4?4:length-offset);
        fragment={};fragment.can_id=CAN_MOVE;fragment.can_dlc=count+4;
        fragment.data[0]=(uint8_t)state.token;fragment.data[1]=(uint8_t)(state.token>>8);
        fragment.data[2]=8;fragment.data[3]=(uint8_t)((offset/4)|(offset+count==length?0x80:0));
        memcpy(fragment.data+4,packet+offset,count);canbus.rx.push_back(fragment);
    }
    loop();assert(!state.armed && rxDiagnostic[3]==RX_FAULT_CRC);
    canbus.tx.clear();
}

int main(){
    setup();
    assert(Wire.clock==400000); // PWM library begin deliberately resets it.
    assert(mockOE==HIGH && !state.armed && mockWrites==8);
    verifyPanel();
    coherentTelemetry();
    fragmentDiagnostics();
    unsigned writes=mockWrites;writeJoint(0);assert(mockWrites==writes);
    arm();
    for(unsigned n=0;n<12;n++){
        writes=mockWrites;mockTime+=15;keepalive();loop();
        assert(mockWrites-writes<=1); // CAN polled between PWM transactions.
        checkTelemetryPairs();
    }
    // Exercise all telemetry phases while both shoulder duties cross many
    // integer boundaries, including reversals and a newer goal during motion.
    for(unsigned n=0;n<3000;n++){
        mockTime++;keepalive();loop();checkTelemetryPairs();
        if(n==1000){pose_t reverse=state.target;reverse.angle[1]=reverse.angle[2]=-20;assert(slave_pose(&state,&reverse,mockTime));}
        if(n==2000){pose_t positive=state.target;positive.angle[1]=positive.angle[2]=20;assert(slave_pose(&state,&positive,mockTime));}
    }
    pose_t stopTest=state.target;stopTest.angle[0]=-30;
    assert(slave_pose(&state,&stopTest,mockTime));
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
