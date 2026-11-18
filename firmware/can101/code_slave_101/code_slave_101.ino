#include <Arduino.h>
#include <Wire.h>
#include <EEPROM.h>
#include <avr/wdt.h>
#include <Adafruit_PWMServoDriver.h>
#include "can_io.h"
#include "slave_state.h"

#define CAN_CS 10
#define STOP_PIN 3  // Normally closed contact to GND; HIGH = STOP/broken wire.
#define ARM_PIN 4   // Momentary normally open button to GND.
#define PWM_OE 5    // HIGH disables pulses on a hardware/PWM failure.
RobotCAN canbus(CAN_CS);
Adafruit_PWMServoDriver pwm(0x40);
slave_state_t state;
assembly_t assembly;
bool canOK=false,pwmOK=false;
uint32_t statusAt=0,telemetryAt=0,buttonAt=0;
uint8_t telemetryPhase=0,telemetrySequence=0,lastMoveSequence=0;
int16_t telemetryPose[8];
bool buttonRaw=false,buttonStable=false;
const int16_t zeroAngle[8]={83,100,100,83,82,82,82,84};
const int8_t direction[8]={1,-1,1,1,1,1,1,1};
const int16_t minimum[8]={3,60,40,40,9,5,8,8};
const int16_t maximum[8]={200,130,130,150,173,160,171,171};

bool writeJoint(uint8_t i){
    int angle=constrain(zeroAngle[i]+direction[i]*state.current[i],minimum[i],maximum[i]);
    angle=constrain(angle,0,180);
    uint16_t pulse=(uint16_t)map(angle,0,180,150,460);
    return pwm.setPWM(i,0,pulse)==0;
}
void saveLock(){EEPROM.put(0,state.token);assembly_reset(&assembly);canbus.abortMotion();}
void stopRobot(uint8_t why){
    if(slave_lock(&state,why))saveLock();
    state.heartbeat_seen=false; // A STOP received while already locked also revokes readiness.
    assembly_reset(&assembly);
}
void setup(){
    MCUSR=0;wdt_disable();
    digitalWrite(PWM_OE,HIGH);pinMode(PWM_OE,OUTPUT);
    pinMode(STOP_PIN,INPUT_PULLUP);pinMode(ARM_PIN,INPUT_PULLUP);
    Serial.begin(115200);
    uint16_t token;EEPROM.get(0,token);token++;EEPROM.put(0,token);
    slave_init(&state,token);assembly_reset(&assembly);
    Wire.begin();Wire.setClock(400000);Wire.setWireTimeout(3000,true);
    pwmOK=pwm.begin();
    if(pwmOK){pwm.setOscillatorFrequency(27000000);pwm.setPWMFreq(50);
        for(uint8_t i=0;i<8;i++)if(!writeJoint(i))pwmOK=false;
    }
    SPI.begin();canOK=canbus.begin();
    Serial.print(F("[CAN] init="));Serial.println(canOK?F("OK"):F("FAILED"));
    // HOME is loaded, outputs remain disabled until the local ARM button.
    Serial.println(F("SLAVE101 CAN125K/8MHz. HOME=0. Close STOP circuit, wait master ready, press ARM D4."));
    wdt_enable(WDTO_1S);
}
void loop(){
    uint32_t now=millis();
    if(digitalRead(STOP_PIN)==HIGH)stopRobot(LOCK_STOP);
    if(!pwmOK){digitalWrite(PWM_OE,HIGH);stopRobot(LOCK_PWM);}
    uint8_t errors=canOK?canbus.errors():0xff;
    if(errors){stopRobot(LOCK_CAN);canbus.clearOverflow();}
    if(slave_watchdog(&state,now))saveLock();
    // Drain a bounded batch before stepping motors. STOP always latches.
    can_frame f;
    for(uint8_t k=0;canOK && k<12 && canbus.receive(f);k++){
        if(f.can_id & (CAN_EFF_FLAG|CAN_RTR_FLAG|CAN_ERR_FLAG))continue;
        if(f.can_id==CAN_STOP && f.can_dlc==2 && f.data[0]==0xE5 && f.data[1]==0x7A)stopRobot(LOCK_STOP);
        else if(f.can_id==CAN_HEARTBEAT && f.can_dlc==4 && f.data[0]==PROTOCOL_VERSION)
            slave_heartbeat(&state,(uint16_t)f.data[1]|((uint16_t)f.data[2]<<8),f.data[3],now);
        else if(f.can_id==CAN_MOVE && state.armed){
            pose_t p;int result=assembly_feed(&assembly,f.data,f.can_dlc,state.token,now,&p);
            if(result<0)stopRobot(LOCK_CAN);
            else if(result==1 && slave_pose(&state,&p,now))lastMoveSequence=assembly.sequence;
        }
    }
    bool pressed=digitalRead(ARM_PIN)==LOW;
    if(pressed!=buttonRaw){buttonRaw=pressed;buttonAt=now;}
    if((uint32_t)(now-buttonAt)>=40 && buttonStable!=buttonRaw){
        buttonStable=buttonRaw;
        if(buttonStable && slave_arm(&state,pwmOK && canOK && !errors && digitalRead(STOP_PIN)==LOW,now)){
            assembly_reset(&assembly);digitalWrite(PWM_OE,LOW);
        }
    }
    uint8_t changes=slave_step(&state,now);
    for(uint8_t i=0;i<8;i++)if(changes&(1U<<i)){
        if(!writeJoint(i)){pwmOK=false;digitalWrite(PWM_OE,HIGH);stopRobot(LOCK_PWM);break;}
    }
    if(canOK && (uint32_t)(now-statusAt)>=100){
        uint8_t d[8]={PROTOCOL_VERSION,(uint8_t)state.token,(uint8_t)(state.token>>8),
            (uint8_t)state.armed,state.reason,lastMoveSequence,errors,(uint8_t)pwmOK};
        if(canbus.send(CAN_STATUS,d,8))statusAt=now;
    }else if(canOK && (uint32_t)(now-telemetryAt)>=20){
        uint8_t d[8]={};d[0]=telemetrySequence;d[1]=telemetryPhase;
        if(telemetryPhase==0)memcpy(telemetryPose,state.current,sizeof(telemetryPose));
        uint8_t start=telemetryPhase*4;
        for(uint8_t i=0;i<4;i++)d[2+i]=(uint8_t)(int8_t)telemetryPose[start+i];
        d[6]=(uint8_t)state.token;d[7]=(uint8_t)(state.token>>8);
        if(canbus.send(telemetryPhase?CAN_ANGLES_B:CAN_ANGLES_A,d,8)){
            telemetryAt=now;telemetryPhase^=1;if(!telemetryPhase)telemetrySequence++;
        }
    }
    wdt_reset();
}
