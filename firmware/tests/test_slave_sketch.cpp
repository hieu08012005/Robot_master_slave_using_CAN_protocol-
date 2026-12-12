#include <cassert>
#include <iostream>
#include <SPI.h>
#include "../slave_uno/slave_uno.ino"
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

static void checkShoulderAndElbowPwmLimits(){
    const uint16_t endpointPulses[2][3]={{443,202,172},{202,443,414}};
    for(uint8_t end=0;end<2;end++){
        for(uint8_t joint=1;joint<=3;joint++){
            state.position[joint]=end?70:-70;
            assert(writeJoint(joint));
            assert(lastPulse[joint]==endpointPulses[end][joint-1]);
        }
    }
    for(uint8_t joint=1;joint<=3;joint++){
        state.position[joint]=0;
        assert(writeJoint(joint));
    }
}

static void queuePose(const char *command,uint16_t token,uint8_t seq,int skipped=-1,
                      bool badCRC=false,uint16_t id=CAN_MOVE){
    uint8_t packet[WIRE_CAP];
    size_t length=strlen(command);assert(length+2<=sizeof(packet));
    memcpy(packet,command,length);
    uint16_t crc=text_crc(packet,length);
    packet[length++]=(uint8_t)crc;
    packet[length++]=(uint8_t)(crc>>8)^badCRC;
    for(size_t offset=0;offset<length;offset+=4){
        if((int)(offset/4)==skipped)continue;
        uint8_t count=(uint8_t)(length-offset>4?4:length-offset);
        can_frame fragment={};fragment.can_id=id;fragment.can_dlc=count+4;
        fragment.data[0]=(uint8_t)token;fragment.data[1]=(uint8_t)(token>>8);
        fragment.data[2]=seq;fragment.data[3]=(uint8_t)((offset/4)|(offset+count==length?0x80:0));
        memcpy(fragment.data+4,packet+offset,count);canbus.rx.push_back(fragment);
    }
}

static void fragmentDiagnostics(){
    arm();canbus.tx.clear();Serial.txFree=0;
    const char goal[]="MOVE -20 0 0 0 0 0 0 0 40\n";
    const uint16_t token=state.token;
    const uint32_t acceptedAt=state.move_at;
    const unsigned writes=mockWrites;
    queuePose(goal,token,7,1);
    loop();
    assert(state.armed && state.token==token && waitingForPose && rxLogPending);
    assert(state.move_at==acceptedAt && mockWrites==writes && droppedPoses==1);
    bool diagnostic=false;
    for(const auto &frame:canbus.tx)if(frame.can_id==CAN_RX_DIAGNOSTIC){
        diagnostic=true;assert(frame.data[3]==RX_FAULT_ORDER && frame.data[4]==7);
        assert(frame.data[5]==2 && frame.data[6]==1 && frame.data[7]==0);
    }
    assert(diagnostic);
    Serial.txFree=63;
    queuePose(goal,token,7); // Never replay the dropped sequence.
    mockTime+=15;loop();
    assert(waitingForPose && mockWrites==writes && state.move_at==acceptedAt);
    assert(!rxLogPending && Serial.text.find("[RX] fault=2 seq=7 got=2 need=1 dropped=1")!=std::string::npos);
    assert(slave_heartbeat(&state,token,1,mockTime));
    queuePose(goal,token,8);mockTime+=15;loop();
    assert(state.armed && !waitingForPose && lastMoveSequence==8);
    assert(state.target.angle[0]==-20 && state.move_at==mockTime);

    uint32_t lastGood=state.move_at;
    queuePose(goal,token,9,-1,true);mockTime+=15;loop();
    assert(state.armed && waitingForPose && droppedPoses==2 && state.move_at==lastGood);
    queuePose("MOVE 98 0 0 0 0 0 0 0 40\n",token,10);mockTime+=15;loop();
    assert(state.armed && waitingForPose && droppedPoses==3 && state.move_at==lastGood);
    queuePose("MOVE 0 0 0 0 0 0 0 0 20\n",token,11,-1,false,CAN_TRACK);mockTime+=15;loop();
    assert(state.armed && waitingForPose && droppedPoses==4 && state.move_at==lastGood);
    queuePose(goal,token,12);
    canbus.rx[1].can_id=CAN_TRACK; // The rest of a MOVE cannot be reinterpreted as TRACK.
    loop();assert(droppedPoses==5 && state.move_at==lastGood);
    queuePose(goal,token,13);
    canbus.rx.erase(canbus.rx.begin()+1,canbus.rx.end()); // Lose the entire tail.
    loop();assert(assembly.active);
    mockTime+=ASSEMBLY_TIMEOUT_MS+1;loop();
    assert(!assembly.active && droppedPoses==6 && state.move_at==lastGood);
    // Continued heartbeat and bad poses cannot keep the motion lease alive.
    mockTime=lastGood+CONTROL_TIMEOUT_MS-1;
    assert(slave_heartbeat(&state,token,2,mockTime));
    queuePose(goal,token,14,1);loop();
    assert(state.armed && state.move_at==lastGood && droppedPoses==7);
    mockTime+=2;loop();
    assert(!state.armed && state.reason==LOCK_TIMEOUT && state.token!=token && !pendingPWM);
    assert(slave_heartbeat(&state,state.token,0,mockTime));
    queuePose(goal,token,15);loop();
    assert(!state.armed); // An old pose cannot restart after watchdog lock.
    queuePose(goal,state.token,0,1);loop();
    assert(!state.armed); // Nor can a broken packet from the current session.
    stopRobot(LOCK_STOP); // Prepare the unrelated motion tests for a fresh heartbeat.
    canbus.tx.clear();
}

static void directGripperPwm(){
    const uint16_t token=state.token;
    assert(slave_heartbeat(&state,token,0,mockTime));
    unsigned writes=mockWrites;
    const char open[]="MOVE 30 0 0 0 0 0 0 87 40\n";
    queuePose(open,token,1);
    loop();
    assert(state.armed && state.phase==1 && outputPosition[7]==87);
    assert(mockWrites==writes+1); // J7 PWM is written on the first pass, during arm motion.
    queuePose(open,token,2);
    loop();
    assert(mockWrites==writes+1);
    queuePose("MOVE 30 0 0 0 0 0 0 88 40\n",token,3);
    loop();
    assert(outputPosition[7]==87 && mockWrites==writes+1);
    queuePose("MOVE 30 0 0 0 0 0 0 -76 40\n",token,4);
    injectStop();
    loop();
    assert(!state.armed && outputPosition[7]==87 && mockWrites==writes+1 && !pendingPWM);
}

int main(){
    setup();
    assert(Wire.clock==400000); // PWM library begin deliberately resets it.
    assert(mockOE==HIGH && !state.armed && mockWrites==8);
    checkShoulderAndElbowPwmLimits();
    coherentTelemetry();
    fragmentDiagnostics();
    directGripperPwm();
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
    std::cout<<"PASS: slave .ino drops bad poses, holds PWM, recovers next sequence, preserves watchdog and STOP/CAN/PWM locks\n";
}
