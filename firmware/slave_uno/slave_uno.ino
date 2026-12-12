#include <Arduino.h>
#include <Wire.h>
#include <EEPROM.h>
#include <avr/wdt.h>
#include <Adafruit_PWMServoDriver.h>
#include "can_io.h"
#include "slave_state.h"
#include "slave_config.h"

#define CAN_CS 10
RobotCAN canbus(CAN_CS);
Adafruit_PWMServoDriver pwm(0x40);
slave_state_t state;
assembly_t assembly;
bool canOK=false,pwmOK=false;
uint32_t statusAt=0,telemetryAt=0,canDiagnosticAt=0;
uint32_t capabilityAt=0;
uint8_t telemetryPhase=0,telemetrySequence=0,lastMoveSequence=0;
int16_t telemetryPose[8];
uint8_t pendingPWM=0,nextPWM=0,lastCanErrors=0,lockLogReason=0,lockLogErrors=0;
uint16_t lastPulse[8]={},lockLogToken=0;
float outputPosition[8]={};
bool lockLogPending=false;
uint8_t rxDiagnostic[8]={};
uint16_t assemblyCanId=0;
uint32_t droppedPoses=0,lastDropReportAt=0;
bool rxLogPending=false,rxDiagnosticPending=false,waitingForPose=false;
const int16_t zeroAngle[8]={83,100,100,83,82,82,82,84};
const int8_t direction[8]={1,-1,1,1,1,1,1,1};
// HOME 100 (shoulder) and 83 (elbow) with joint limits of ±70 degrees.
const int16_t minimum[8]={3,30,30,13,9,5,8,8};
const int16_t maximum[8]={200,170,170,153,173,160,171,171};

void printHexByte(uint8_t value){if(value<16)Serial.print('0');Serial.print(value,HEX);}
void printCanDiagnostic(){
    RobotCAN::Diagnostic d=canbus.diagnostic();
    Serial.print(F("[CAN DIAG] stage="));
    switch(d.stage){
    case RobotCAN::INIT_RESET:Serial.print(F("RESET"));break;
    case RobotCAN::INIT_BITRATE:Serial.print(F("BITRATE"));break;
    case RobotCAN::INIT_NORMAL:Serial.print(F("NORMAL"));break;
    case RobotCAN::INIT_ONE_SHOT:Serial.print(F("ONE_SHOT"));break;
    case RobotCAN::INIT_OK:Serial.print(F("OK"));break;
    default:Serial.print(F("NOT_STARTED"));break;
    }
    Serial.print(F(" libError="));Serial.println(d.libraryError);
    Serial.print(F("[MCP] CTRL=0x"));printHexByte(d.control);
    Serial.print(F(" STAT=0x"));printHexByte(d.status);
    Serial.print(F(" CNF1/2/3="));printHexByte(d.cnf1);Serial.print('/');
    printHexByte(d.cnf2);Serial.print('/');printHexByte(d.cnf3);Serial.println();
    Serial.print(F("[MCP] EFLG=0x"));printHexByte(d.errorFlags);
    Serial.print(F(" TEC="));Serial.print(d.txErrors);Serial.print(F(" REC="));Serial.println(d.rxErrors);
    if(d.control==0xFF && d.status==0xFF && d.cnf1==0xFF && d.cnf2==0xFF && d.cnf3==0xFF)
        Serial.println(F("[HINT] SPI reads FF: check VCC5V/GND/CS10/SI11/SO12/SCK13/module"));
    else if(d.control==0 && d.status==0 && d.cnf1==0 && d.cnf2==0 && d.cnf3==0)
        Serial.println(F("[HINT] SPI reads 00: check power, MISO/SO D12, CS and reset wiring"));
    else if(d.stage==RobotCAN::INIT_NORMAL)
        Serial.println(F("[HINT] NORMAL failed: inspect STAT/CTRL, oscillator and RXCAN/bus state"));
    canDiagnosticAt=millis();
}

bool stopContactOK(){
#if USE_PHYSICAL_STOP
    return digitalRead(STOP_PIN)==LOW;
#else
    return true;
#endif
}

bool writeJoint(uint8_t i){
    float angle=zeroAngle[i]+direction[i]*state.position[i];
    angle=constrain(angle,(float)minimum[i],(float)maximum[i]);
    angle=constrain(angle,0.0f,180.0f);
    uint16_t pulse=(uint16_t)(150.0f+(angle/180.0f)*310.0f+0.5f);
    // Fractional S-curve updates often map to the same PCA9685 duty cycle.
    if(pulse!=lastPulse[i]){
        if(pwm.setPWM(i,0,pulse)!=0)return false;
        lastPulse[i]=pulse;
    }
    outputPosition[i]=state.position[i];
    return true;
}
void cancelPendingPWM(){
    pendingPWM=0;
    for(uint8_t i=0;i<8;i++){
        state.position[i]=outputPosition[i];
        state.current[i]=(int16_t)(outputPosition[i]+(outputPosition[i]<0?-0.5f:0.5f));
        state.target.angle[i]=state.current[i];
    }
}
void reportRxFault(uint8_t fault,uint8_t seq,uint8_t got,uint8_t need){
    rxDiagnostic[0]=PROTOCOL_VERSION;rxDiagnostic[1]=(uint8_t)state.token;rxDiagnostic[2]=(uint8_t)(state.token>>8);
    rxDiagnostic[3]=fault;rxDiagnostic[4]=seq;rxDiagnostic[5]=got;rxDiagnostic[6]=need;rxDiagnostic[7]=lastCanErrors;
    rxLogPending=rxDiagnosticPending=true;
}
void dropPose(uint8_t fault,uint8_t seq,uint8_t got,uint32_t now){
    assembly.active=false; // Keep the sequence watermark to reject late fragments and repeated starts.
    droppedPoses++;
    if(state.armed && !waitingForPose){
        cancelPendingPWM();
        state.phase=0;state.streaming=false;
        waitingForPose=true;
    }
    if(!rxDiagnosticPending && !rxLogPending && (droppedPoses==1 || now-lastDropReportAt>=1000U)){
        lastDropReportAt=now;
        reportRxFault(fault,seq,got,assembly.index);
    }
}
void saveLock(){
    cancelPendingPWM();
    waitingForPose=false;
    lockLogReason=state.reason;lockLogToken=state.token;lockLogErrors=lastCanErrors;lockLogPending=true;
    if(state.reason==LOCK_CAN)reportRxFault(RX_FAULT_BUS,0,0,0);
    EEPROM.put(0,state.token);assembly_reset(&assembly);canbus.abortMotion();
}
void stopRobot(uint8_t why){
    if(slave_lock(&state,why))saveLock();
    else cancelPendingPWM();
    state.heartbeat_seen=false; // A STOP received while already locked also revokes readiness.
    assembly_reset(&assembly);
}
void receivePose(const can_frame &f,bool hardware,uint32_t now){
    if(f.can_dlc>=2 && ((uint16_t)f.data[0]|((uint16_t)f.data[1]<<8))!=state.token)return;
    uint8_t seq=f.can_dlc>=3?f.data[2]:0;
    uint8_t idx=f.can_dlc>=4?(f.data[3]&0x7f):0;
    if(f.can_dlc>=5 && f.can_dlc<=8 && idx==0 && (!assembly.seen || seq_newer(seq,assembly.last_sequence))){
        if(assembly.active)dropPose(RX_FAULT_SHORT,assembly.sequence,0,now);
        assemblyCanId=f.can_id;
    }else if(assembly.active && idx && seq==assembly.sequence && assemblyCanId!=f.can_id){
        dropPose(RX_FAULT_PART,seq,idx,now);
        return;
    }
    pose_t p;
    int result=assembly_feed(&assembly,f.data,f.can_dlc,state.token,now,&p);
    if(result<0){dropPose(assembly.error,seq,idx,now);return;}
    if(result!=1)return;
    if(f.can_id==CAN_TRACK && p.delay_ms!=40){dropPose(RX_FAULT_POSE,seq,idx,now);return;}
    bool wasArmed=state.armed;
    bool accepted=f.can_id==CAN_TRACK?slave_accept_track(&state,&p,hardware,now):slave_accept_pose(&state,&p,hardware,now);
    if(accepted){
        waitingForPose=false;
        lastMoveSequence=assembly.sequence;
        if(!wasArmed){digitalWrite(PWM_OE,LOW);Serial.println(F("[RUN] Valid CAN pose accepted; PWM enabled"));}
    }
}
void sendAngles(uint32_t now){
    if(telemetryPhase==0){
        int16_t pose[8];
        for(uint8_t i=0;i<8;i++)pose[i]=(int16_t)(outputPosition[i]+(outputPosition[i]<0?-0.5f:0.5f));
        // CH1/CH2 are written on separate loop passes. Wait for a coherent
        // shoulder pair instead of publishing a transient J2!=J1 snapshot.
        if(pose[1]!=pose[2]){telemetryAt=now;return;}
        memcpy(telemetryPose,pose,sizeof(telemetryPose));
    }
    uint8_t d[8]={};d[0]=telemetrySequence;d[1]=telemetryPhase;
    uint8_t start=telemetryPhase*4;
    for(uint8_t i=0;i<4;i++)d[2+i]=(uint8_t)(int8_t)telemetryPose[start+i];
    d[6]=(uint8_t)state.token;d[7]=(uint8_t)(state.token>>8);
    if(canbus.send(telemetryPhase?CAN_ANGLES_B:CAN_ANGLES_A,d,8)){
        telemetryAt=now;telemetryPhase^=1;if(!telemetryPhase)telemetrySequence++;
    }
}
void setup(){
    uint8_t resetFlags=MCUSR;MCUSR=0;wdt_disable();
    digitalWrite(PWM_OE,HIGH);pinMode(PWM_OE,OUTPUT);
#if USE_PHYSICAL_STOP
    pinMode(STOP_PIN,INPUT_PULLUP);
#endif
    Serial.begin(115200);
    uint16_t token;EEPROM.get(0,token);token++;EEPROM.put(0,token);
    slave_init(&state,token);assembly_reset(&assembly);
    Serial.print(F("[BOOT] token="));Serial.print(token);
    Serial.print(F(" MCUSR=0x"));printHexByte(resetFlags);Serial.println(F(" (00=unknown/bootloader)"));
    Wire.begin();Wire.setClock(400000);Wire.setWireTimeout(3000,true);
    pwmOK=pwm.begin();
    // Adafruit_I2CDevice::begin() calls Wire.begin(), resetting AVR to100kHz.
    Wire.setClock(400000);
    if(pwmOK){pwm.setOscillatorFrequency(27000000);pwm.setPWMFreq(50);
        for(uint8_t i=0;i<8;i++)if(!writeJoint(i))pwmOK=false;
    }
    SPI.begin();canOK=canbus.begin();
    Serial.print(F("[CAN] init="));Serial.println(canOK?F("OK"):F("FAILED"));
    if(!canOK)printCanDiagnostic();
    else Serial.println(F("[CAN DIAG] stage=OK"));
    // HOME is loaded; PWM stays disabled until a valid CAN pose is accepted.
    Serial.println(F("SLAVE101 CAN125K/8MHz AUTO-CAN. No ARM button. Fresh HB + valid MOVE enables motion."));
    Serial.print(F("[STOP INPUT] D3 enabled="));Serial.println(USE_PHYSICAL_STOP);
    wdt_enable(WDTO_1S);
}
void loop(){
    uint32_t now=millis();
    if(!canOK && (uint32_t)(now-canDiagnosticAt)>=2000U)printCanDiagnostic();
    if(!stopContactOK())stopRobot(LOCK_STOP);
    if(!pwmOK){digitalWrite(PWM_OE,HIGH);stopRobot(LOCK_PWM);}
    uint8_t errors=canOK?canbus.errors():0xff;
    lastCanErrors=errors;
    if(errors){stopRobot(LOCK_CAN);if(canOK)canbus.clearOverflow();}
    if(slave_watchdog(&state,now))saveLock();
    if(assembly.active && now-assembly.started>ASSEMBLY_TIMEOUT_MS)
        dropPose(RX_FAULT_SHORT,assembly.sequence,0,now);
    // Drain a bounded batch before stepping motors. STOP always latches.
    can_frame f;
    for(uint8_t k=0;canOK && k<12 && canbus.receive(f);k++){
        if(f.can_id & (CAN_EFF_FLAG|CAN_RTR_FLAG|CAN_ERR_FLAG))continue;
        if(f.can_id==CAN_STOP && f.can_dlc==2 && f.data[0]==0xE5 && f.data[1]==0x7A)stopRobot(LOCK_STOP);
        else if(f.can_id==CAN_HEARTBEAT && f.can_dlc==4 && f.data[0]==PROTOCOL_VERSION)
            slave_heartbeat(&state,(uint16_t)f.data[1]|((uint16_t)f.data[2]<<8),f.data[3],now);
        else if(f.can_id==CAN_MOVE || f.can_id==CAN_TRACK)
            receivePose(f,pwmOK && !errors && stopContactOK(),now);
    }
    if(!waitingForPose)pendingPWM|=slave_step(&state,millis());
    // Service CAN/STOP/watchdog again between I2C transactions. A MOVE arrives
    // in1ms fragments; the MCP2515 has only two receive buffers.
    const uint8_t firstPWM=pendingPWM&(1U<<GRIPPER_CHANNEL)?GRIPPER_CHANNEL:nextPWM;
    for(uint8_t offset=0;state.armed && offset<8;offset++){
        uint8_t i=(firstPWM+offset)&7U;
        if(!(pendingPWM&(1U<<i)))continue;
        pendingPWM&=(uint8_t)~(1U<<i);
        if(i!=GRIPPER_CHANNEL)nextPWM=(i+1)&7U;
        if(!writeJoint(i)){pwmOK=false;digitalWrite(PWM_OE,HIGH);stopRobot(LOCK_PWM);break;}
        break;
    }
    if(canOK && (uint32_t)(now-statusAt)>=100){
        uint8_t d[8]={PROTOCOL_VERSION,(uint8_t)state.token,(uint8_t)(state.token>>8),
            (uint8_t)state.armed,state.reason,lastMoveSequence,errors,(uint8_t)pwmOK};
        if(canbus.send(CAN_STATUS,d,8))statusAt=now;
    }else if(canOK && (uint32_t)(now-telemetryAt)>=20){
        sendAngles(now);
    }
    if(canOK && (uint32_t)(now-capabilityAt)>=500){
        uint8_t capability[4]={PROTOCOL_VERSION,(uint8_t)state.token,(uint8_t)(state.token>>8),1};
        if(canbus.send(CAN_CAPABILITIES,capability,4))capabilityAt=now;
    }
    if(canOK && rxDiagnosticPending && canbus.send(CAN_RX_DIAGNOSTIC,rxDiagnostic,8))rxDiagnosticPending=false;
    // Emit a compact first-lock snapshot only when it fits the UART TX buffer.
    if(lockLogPending && Serial.availableForWrite()>=48){
        Serial.print(F("[LOCK] reason="));Serial.print(lockLogReason);
        Serial.print(F(" token="));Serial.print(lockLogToken);
        Serial.print(F(" CAN=0x"));printHexByte(lockLogErrors);
        Serial.print(F(" PWM="));Serial.println(pwmOK?1:0);
        lockLogPending=false;
    }else if(rxLogPending && Serial.availableForWrite()>=60){
        Serial.print(F("[RX] fault="));Serial.print(rxDiagnostic[3]);
        Serial.print(F(" seq="));Serial.print(rxDiagnostic[4]);
        Serial.print(F(" got="));Serial.print(rxDiagnostic[5]);
        Serial.print(F(" need="));Serial.print(rxDiagnostic[6]);
        Serial.print(F(" dropped="));Serial.println((unsigned long)droppedPoses);rxLogPending=false;
    }
    wdt_reset();
}
