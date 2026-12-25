#include "../master_esp32/master_esp32.ino"
#include "slave_state.h"
#include <cassert>
#include <iostream>
uint32_t mockTime=0;FakeSerial Serial;FakeSPI SPI;
static slave_state_t slave;
static assembly_t assembly;
static uint8_t accepted=0,hbSeqTest=0;
static uint32_t pcSeq=0;
static bool injectSensorError=false,statusEnabled=true;
static bool pwmStatusOK=true;
static uint16_t encoder0Raw=100;
static uint16_t gripperRaw=100;
static unsigned motionFrames=0,trackFrames=0;
static pose_t playbackTarget={{0,0,0,0,0,0,0,0},40};
extern "C" bool platform_esp32_init(parallel_i2c_io_t*){return true;}
extern "C" bool parallel_i2c_init(parallel_i2c_t*,const parallel_i2c_io_t*,uint8_t,uint32_t,uint32_t){return true;}
extern "C" void as5600_read_all(parallel_i2c_t*,as5600_sample_t out[7]){
    for(unsigned i=0;i<7;i++){out[i].raw=100;out[i].result=AS5600_OK;}
    out[0].raw=encoder0Raw;
    out[6].raw=gripperRaw;
    if(injectSensorError)out[2].result=AS5600_MAGNET_WEAK;
}
extern "C" const char *as5600_result_text(as5600_result_t){return "MAG_WEAK";}
static std::string cmd(const std::string &op,uint32_t ep){
    std::string p="C "+std::to_string(bootID)+" "+std::to_string(ep)+" "+std::to_string(++pcSeq)+" "+op;
    unsigned crc=0;for(char c:p)crc^=(unsigned char)c;char tail[8];snprintf(tail,sizeof(tail),"*%02X\n",crc);
    return "@"+p+tail;
}
static void status(){
    can_frame f={};f.can_id=CAN_STATUS;f.can_dlc=8;
    f.data[0]=1;f.data[1]=(uint8_t)slave.token;f.data[2]=(uint8_t)(slave.token>>8);
    f.data[3]=slave.armed;f.data[4]=slave.reason;f.data[5]=accepted;f.data[7]=pwmStatusOK;canbus.rx.push_back(f);
    for(unsigned half=0;half<2;half++){
        f={};f.can_id=half?CAN_ANGLES_B:CAN_ANGLES_A;f.can_dlc=8;f.data[0]=hbSeqTest;f.data[1]=(uint8_t)half;
        for(unsigned i=0;i<4;i++)f.data[2+i]=(uint8_t)(int8_t)slave.current[half*4+i];
        f.data[6]=(uint8_t)slave.token;f.data[7]=(uint8_t)(slave.token>>8);canbus.rx.push_back(f);
    }
    hbSeqTest++;
    f={};f.can_id=CAN_CAPABILITIES;f.can_dlc=4;
    f.data[0]=PROTOCOL_VERSION;f.data[1]=(uint8_t)slave.token;f.data[2]=(uint8_t)(slave.token>>8);f.data[3]=1;
    canbus.rx.push_back(f);
}
static void run(unsigned duration,bool heartbeat=false){
    uint32_t end=mockTime+duration;
    while(mockTime<end){
        if(slave_watchdog(&slave,mockTime))assembly_reset(&assembly);
        if(mockTime%100==0){if(statusEnabled)status();if(heartbeat)Serial.feed(cmd("HB",epoch));}
        if(active() && source==PC_PLAYBACK && mockTime%40==0){
            char text[TEXT_CAP];size_t size=pose_text(&playbackTarget,text,sizeof(text));assert(size>0);text[size-1]=0;
            Serial.feed(cmd(std::string("TRACK ")+std::string(text+5),epoch));
        }
        loop();
        for(const auto &f:canbus.tx){
            if(f.can_id==CAN_STOP){slave_lock(&slave,LOCK_STOP);slave.heartbeat_seen=false;assembly_reset(&assembly);}
            else if(f.can_id==CAN_HEARTBEAT)slave_heartbeat(&slave,(uint16_t)f.data[1]|((uint16_t)f.data[2]<<8),f.data[3],mockTime);
            else if(f.can_id==CAN_MOVE || f.can_id==CAN_TRACK){
                motionFrames++;if(f.can_id==CAN_TRACK)trackFrames++;
                pose_t p;int n=assembly_feed(&assembly,f.data,f.can_dlc,slave.token,mockTime,&p);
                if(n==1){assert(f.can_id==CAN_TRACK?slave_accept_track(&slave,&p,true,mockTime):slave_accept_pose(&slave,&p,true,mockTime));accepted=assembly.sequence;}}
        }
        canbus.tx.clear();slave_step(&slave,mockTime);
    }
}
int main(){
    slave_init(&slave,99);assembly_reset(&assembly);setup();run(5000);
    assert(Serial.txCapacity==2048);
    auto count=Serial.lines.size();Serial.txFree=0;sendState(mockTime);
    assert(Serial.lines.size()==count); // Congested UART drops status, never waits in control loop.
    Serial.txFree=2048;sendState(mockTime);assert(Serial.lines.size()==count+1);
    assert(!active() && !slave.armed && encoder.count==50); // boot never runs
    const auto countBeforePress=masterStartCount;
    mockPins[MASTER_START_PIN]=LOW;run(60);
    assert(masterStartCount==countBeforePress+1 && !active());
    run(80);assert(masterStartCount==countBeforePress+1);
    mockPins[MASTER_START_PIN]=HIGH;run(60);
    mockPins[MASTER_ESTOP_PIN]=HIGH;run(150);
    assert(masterEstop && !active() && !strcmp(firstCause,"MASTER_ESTOP"));
    assert(mockPins[MASTER_BUZZER_PIN]==HIGH);
    Serial.feed(cmd("START AUTO",epoch));run(100);
    assert(!active());
    mockPins[MASTER_ESTOP_PIN]=LOW;run(60);
    assert(!masterEstop && !active());
    assert(mockPins[MASTER_BUZZER_PIN]==LOW);
    const auto scaleCommand=cmd("GRIP_SCALE 3.00",epoch);
    Serial.feed(scaleCommand);run(200);
    assert(encoder.gripper_scale==3 && !active() && !slave.armed);
    Serial.feed(cmd("GRIP_SCALE nan",epoch));run(20);
    assert(encoder.gripper_scale==3 && !active());
    Serial.feed(cmd("GRIP_SCALE 4.00",epoch-1));run(20);
    assert(encoder.gripper_scale==3);
    const unsigned framesBeforeZero=motionFrames;
    encoder0Raw=987;
    Serial.feed(cmd("ZERO_MASTER",epoch));run(100);
    assert(masterZeroState==ZERO_SAMPLING && masterZeroRevision==1 && encoder.count<50);
    Serial.feed(cmd("START AUTO",epoch));run(1100);
    assert(masterZeroState==ZERO_DONE && encoder.zero[0]==987 && encoder.pose[0]==0);
    assert(encoder.gripper_scale==3 && !active() && motionFrames==framesBeforeZero);
    Serial.feed(cmd("ZERO_MASTER",epoch));run(100);
    Serial.feed("!\n");run(1500);
    assert(masterZeroState==ZERO_CANCELED && encoder.count==0 && motionFrames==framesBeforeZero);
    Serial.feed(cmd("ZERO_MASTER",epoch));run(20);
    injectSensorError=true;run(10050);
    assert(masterZeroState==ZERO_TIMEOUT && encoder.count==0);
    injectSensorError=false;encoder0Raw=100;run(100);
    Serial.feed(cmd("ZERO_MASTER",epoch));run(1100);
    assert(masterZeroState==ZERO_DONE && encoder.zero[0]==100 && motionFrames==framesBeforeZero);
    auto start=cmd("START AUTO",epoch);Serial.feed(start);run(4500,true);
    assert(active() && slave.armed && !homing);
    const uint32_t zeroRevision=masterZeroRevision;
    Serial.feed(cmd("ZERO_MASTER",epoch));run(20,true);
    assert(active() && masterZeroRevision==zeroRevision);
    assert(slave.target.delay_ms==40); // AUTO remains slow.
    auto oldEpoch=epoch;Serial.feed("!\n");run(200,true);
    assert(!active() && epoch!=oldEpoch && !strcmp(firstCause,"USER_STOP"));
    Serial.feed(start);run(1000,true);assert(!active()); // replayed START/heartbeat cannot rearm
    Serial.feed(cmd("START AUTO",epoch));run(200,true);assert(active());
    run(600,false);assert(!active() && !strcmp(firstCause,"PC_HEARTBEAT_TIMEOUT"));
    run(700);assert(!strcmp(firstCause,"PC_HEARTBEAT_TIMEOUT")); // Slave STOP cannot overwrite root cause
    Serial.feed(cmd("START ENCODER",epoch));run(4200,true);assert(active() && !homing);
    gripperRaw=214;run(1000,true);
    assert(slave.target.angle[7]==30 && slave.current[7]==30);
    gripperRaw=100;run(1000,true);assert(slave.current[7]==0);
    Serial.feed(scaleCommand);run(20,true); // Old PC sequence cannot change scale.
    assert(encoder.gripper_scale==3);
    assert(slave.target.delay_ms==20);
    // Measure from an encoder change through the actual sketch, CAN assembly,
    // and slave stepping. Fake hardware costs zero time: a software baseline only.
    unsigned worstFirst=0,worstReach=0;
    for(unsigned phase: {0U,49U}){
        while(mockTime%100!=phase)run(1,true);
        const int directions[]=ENCODER_DIRECTIONS;
        encoder0Raw=(uint16_t)((100+directions[0]*341+4096)%4096); // Target +30 with configured direction.
        uint32_t began=mockTime,first=0;
        while(mockTime-began<1600 && slave.current[0]!=30){
            run(1,true);if(!first && slave.current[0]>0)first=mockTime-began;
        }
        assert(slave.current[0]==30 && active());
        if(first>worstFirst)worstFirst=first;
        if(mockTime-began>worstReach)worstReach=mockTime-began;
        encoder0Raw=100;run(1500,true);assert(slave.current[0]==0);
    }
    std::cout<<"Encoder +30 deg, worst of two phases: first PWM step="<<worstFirst
             <<" ms; target reached="<<worstReach<<" ms"<<std::endl;
    assert(worstFirst<=120 && worstReach<=750);
    // A slave fault stays latched and exposes its status cause in the UART log.
    Serial.txFree=0;
    assert(slave_lock(&slave,LOCK_CAN));status();run(2,true);
    assert(!active() && !strcmp(firstCause,"SLAVE_SESSION_CHANGED"));
    assert(sessionLogPending); // Preserve original reason while UART is full.
    run(200,true); // Later STOP status must not overwrite the captured CAN cause.
    Serial.txFree=2048;run(2,true);assert(!sessionLogPending);
    bool sawSessionReason=false;
    for(const auto &line:Serial.lines)
        if(line.find("[SLAVE SESSION]")!=std::string::npos && line.find("reason=4")!=std::string::npos)sawSessionReason=true;
    assert(sawSessionReason);
    can_frame diagnostic={};diagnostic.can_id=CAN_RX_DIAGNOSTIC;diagnostic.can_dlc=8;
    diagnostic.data[0]=PROTOCOL_VERSION;diagnostic.data[1]=(uint8_t)slave.token;
    diagnostic.data[2]=(uint8_t)(slave.token>>8);diagnostic.data[3]=RX_FAULT_ORDER;
    diagnostic.data[4]=7;diagnostic.data[5]=2;diagnostic.data[6]=1;
    Serial.txFree=0;canbus.rx.push_back(diagnostic);run(2,true);
    assert(rxLogPending && !active());
    Serial.txFree=2048;run(2,true);assert(!rxLogPending);
    unsigned rxLogs=0;
    for(const auto &line:Serial.lines)if(line.find("fault=ORDER seq=7 got=2 need=1")!=std::string::npos)rxLogs++;
    assert(rxLogs==1);
    canbus.rx.push_back(diagnostic);run(2,true);
    unsigned afterRepeat=0;
    for(const auto &line:Serial.lines)if(line.find("fault=ORDER seq=7 got=2 need=1")!=std::string::npos)afterRepeat++;
    assert(afterRepeat==1); // Identical diagnostics do not flood the app.
    run(300,true);assert(!active());
    Serial.feed(cmd("START ENCODER",epoch));run(4200,true);
    assert(active() && !homing && slave.armed);
    Serial.feed("!\n");run(200,true);
    unsigned framesBefore=motionFrames;
    float held[8];memcpy(held,slave.position,sizeof(held));
    Serial.feed(cmd("START RECORD_HOLD",epoch));
    size_t recordLogAt=Serial.lines.size();run(1200,true);
    assert(recordHold && active() && !slave.armed && !homing);
    assert(motionFrames==framesBefore && !memcmp(held,slave.position,sizeof(held)));
    unsigned samples=0,bytes=0;
    for(size_t i=recordLogAt;i<Serial.lines.size();i++){
        bytes+=(unsigned)Serial.lines[i].size();
        if(Serial.lines[i].find("@R ")==0)samples++;
    }
    assert(samples>=50 && recordDrops==0 && bytes<12000); // <10kB/s at115200.
    Serial.txFree=0;run(100,true);
    assert(recordDrops>=4 && recordHold && motionFrames==framesBefore);
    Serial.feed("!\n");run(200,true);assert(!recordHold && !active() && recordLogPending);
    Serial.txFree=2048;run(2,true);assert(!recordLogPending);
    unsigned uartLogs=0;
    for(unsigned i=0;i<200;i++)Serial.feed("invalid\n");
    size_t invalidLogAt=Serial.lines.size();run(200,true);
    for(size_t i=invalidLogAt;i<Serial.lines.size();i++)if(Serial.lines[i].find("[UART] Bo ")==0)uartLogs++;
    assert(uartLogs<=1 && !active()); // Burst errors cannot flood the UART log.
    Serial.feed(cmd("START RECORD_HOLD",epoch));run(200,true);
    pwmStatusOK=false;run(200,true);
    assert(!active() && !strcmp(firstCause,"SLAVE_PWM_ERROR"));
    pwmStatusOK=true;run(200,true);
    Serial.feed(cmd("START RECORD_HOLD",epoch));run(200,true);
    slave_init(&slave,(uint16_t)(slave.token+1));status();run(2,true);
    assert(!active() && !strcmp(firstCause,"SLAVE_SESSION_CHANGED"));
    run(200,true);
    Serial.feed(cmd("START RECORD_FOLLOW",epoch));run(1200,true);
    assert(homing && recordSequence==0);
    run(3000,true);assert(!homing && recording() && recordSequence>10);
    Serial.feed("!\n");run(200,true);
    Serial.feed(cmd("START PLAYBACK",epoch));run(4200,true);
    assert(active() && playbackReady && trackFrames>0);
    playbackTarget.angle[0]=20;playbackTarget.angle[7]=10;run(300,true);
    assert(slave.current[0]==20 && slave.current[7]==10 && slave.streaming);
    Serial.feed("!\n");run(200,true);assert(!active() && !slave.armed && !slave.streaming);
    Serial.feed(cmd("START RESUME PLAYBACK",epoch));run(300,true);
    assert(active() && !homing && slave.current[0]==20 && slave.current[7]==10);
    Serial.feed("!\n");run(200,true);
    const int resumeDirections[]=ENCODER_DIRECTIONS;
    encoder0Raw=(uint16_t)((100+resumeDirections[0]*341+4096)%4096);run(200,true);
    Serial.feed(cmd("START RESUME ENCODER",epoch));run(300,true);
    assert(active() && !homing && slave.current[0]==20 && slave.current[7]==10);
    encoder0Raw=(uint16_t)((100+resumeDirections[0]*398+4096)%4096);run(800,true);
    assert(active() && slave.current[0]==25); // Master moved +5; Slave continues +5 from the held pose.
    injectSensorError=true;run(40,true);assert(!active());run(200,true);
    Serial.feed(cmd("START HOME",epoch));run(7000,true);
    assert(!active() && !strcmp(firstCause,"HOME_COMPLETE"));
    for(unsigned i=0;i<8;i++)assert(slave.current[i]==0);
    injectSensorError=false;encoder0Raw=100;run(200,true);
    Serial.feed(cmd("START ENCODER",epoch));run(4200,true);
    injectSensorError=true;run(40,true);assert(!active() && !strcmp(firstCause,"E3_MAG_WEAK"));
    injectSensorError=false;run(300,true);assert(!active());
    Serial.feed(cmd("START AUTO",epoch));run(200,true);assert(active());
    statusEnabled=false;run(700,true);
    assert(!active() && (!strcmp(firstCause,"SLAVE_STATUS_TIMEOUT") || !strcmp(firstCause,"SLAVE_BUTTONS_LOCKED")));
    // SOURCE can run on a remote encoder board with no CAN controller.
    canOK=false;unsigned beforeSource=motionFrames;
    Serial.feed(cmd("START SOURCE",epoch));run(250,true);
    assert(active() && source==PC_SOURCE && recordSequence>=10 && motionFrames==beforeSource);
    Serial.feed(cmd("GRIP_SCALE 2.00",epoch));run(20,true);
    assert(encoder.gripper_scale==2);
    run(600,false);assert(!active() && !strcmp(firstCause,"PC_HEARTBEAT_TIMEOUT"));
    std::cout<<"PASS: actual UART .ino boot lock, explicit START/HOME, real slave CAN, STOP/epoch replay, PC heartbeat, encoder first cause, CAN status timeout\n";
}
