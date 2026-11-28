#include <Arduino.h>
#include <SPI.h>
#include "esp_system.h"
#include "can_io.h"
#include "pc_protocol.h"
#include "test_master.h"
#include "test_config.h"
#include "master_control.h"
#include "platform_esp32.h"
#include "app_config.h"
#if !defined(CONFIG_IDF_TARGET_ESP32S3) || ARDUINO_USB_CDC_ON_BOOT
#error "ESP32S3, USB CDC On Boot Disabled; use USB-UART (RX44 TX43)"
#endif
// No WiFi, HTTP or WebSocket task in this firmware.
RobotCAN canbus(TEST_CAN_CS);
test_master_t linkState;
master_control_t encoder;
parallel_i2c_t bus;
as5600_sample_t samples[7];
pc_mode_t source=PC_ENCODER;
pose_t manualPose;
bool canOK=false,sensorsOK=false,seqSeen=false,hasAngles=false,halfAngles=false;
bool homing=false,homeTiming=false;
bool sessionLogPending=false;
uint16_t sessionLogOld=0,sessionLogNew=0;
uint8_t sessionLogReason=0,sessionLogCAN=0,sessionLogPWM=0;
uint8_t canError=0,angleSeq=0;
int8_t angles[8]={},partialAngles[8]={};
uint32_t bootID=0,epoch=1,lastSeq=0,ackSeq=0,pcAt=0,poseAt=0,bootAt=0,sampleAt=0,telemetryAt=0,anglesAt=0,homeAt=0,startAt=0;
const char *reply="IDLE";
char firstCause[48]="BOOT";
char input[152];uint8_t inputLen=0;bool overflow=false;
bool active(){return linkState.mode!=TEST_LOCKED;}
void trip(const char *cause,bool explicitStop=false){
    if(active() || explicitStop){
        snprintf(firstCause,sizeof(firstCause),"%s",cause);
        epoch++;seqSeen=false;homing=false;homeTiming=false;
    }
    test_master_stop(&linkState,TEST_USER_STOP);
    if(canOK)canbus.abortMotion();
}
bool healthy(){for(unsigned i=0;i<7;i++)if(samples[i].result!=AS5600_OK)return false;return true;}
void sendState(uint32_t now){
    String s; s.reserve(650);
    s="{\"v\":1,\"kind\":\"state\",\"boot\":";s+=bootID;
    s+=",\"epoch\":";s+=epoch;s+=",\"t\":";s+=now;
    s+=",\"ack\":";s+=ackSeq;s+=",\"reply\":\"";s+=reply;
    s+="\",\"why\":\"";s+=firstCause;s+="\",\"state\":\"";s+=test_mode_name(linkState.mode);
    s+="\",\"source\":\"";s+=source==PC_ENCODER?"ENCODER":source==PC_MANUAL?"MANUAL":"AUTO";
    s+="\",\"can\":";s+=canOK?1:0;s+=",\"err\":";s+=canError;
    s+=",\"slave\":";s+=(linkState.has_status && now-linkState.status_at<500U)?1:0;
    s+=",\"pwm\":";s+=linkState.pwm_ok?1:0;s+=",\"armed\":";s+=linkState.slave_armed?1:0;
    s+=",\"slaveReason\":";s+=linkState.slave_reason;s+=",\"zero\":";s+=encoder.count;
    s+=",\"gripperScale\":";s+=encoder.gripper_scale;
    s+=",\"home\":";s+=homing?1:0;
    s+=",\"anglesFresh\":";s+=(hasAngles && now-anglesAt<500U)?1:0;
    s+=",\"valid\":[";for(unsigned i=0;i<7;i++){if(i)s+=',';s+=(unsigned)samples[i].result;}s+=']';
    s+=",\"raw\":[";for(unsigned i=0;i<7;i++){if(i)s+=',';s+=samples[i].raw;}s+=']';
    s+=",\"target\":[";for(unsigned i=0;i<8;i++){if(i)s+=',';s+=linkState.target.angle[i];}s+=']';
    s+=",\"angles\":[";for(unsigned i=0;i<8;i++){if(i)s+=',';s+=(int)angles[i];}s+="]}";
    uint8_t crc=0;for(size_t i=0;i<s.length();i++)crc^=(uint8_t)s[i];
    // UART status must not stall encoder/CAN servicing. Leave room for ring-buffer overhead.
    // Drop this snapshot when congested; the next one contains the latest state.
    if(Serial.availableForWrite()<(int)(s.length()+64U))return;
    Serial.printf("@%s*%02X\n",s.c_str(),crc);
}
void command(const pc_command_t &c,uint32_t now){
    if(c.boot!=bootID || c.epoch!=epoch || (seqSeen && !pc_newer(c.seq,lastSeq)))return;
    seqSeen=true;lastSeq=c.seq;ackSeq=c.seq;reply="REJECTED";
    if(c.op==PC_HB){if(active()){pcAt=now;reply="OK";}return;}
    if(c.op==PC_GRIP_SCALE){
        if(master_set_gripper_scale(&encoder,(float)c.gripper_scale_x100/100.0f))reply="OK";
        return;
    }
    if(c.op==PC_MOVE){
        if(active() && source==PC_MANUAL){manualPose=c.pose;manualPose.delay_ms=40;poseAt=now;reply="OK";}
        return;
    }
    if(c.op!=PC_START || active() || !canOK || canError)return;
    if(c.mode==PC_ENCODER){
        if(!sensorsOK || encoder.count!=ZERO_SAMPLES || !healthy() || now-encoder.last_sample>100U)return;
        if(encoder.mode==MASTER_FAULT && !master_rearm(&encoder,samples,now))return;
    }
    if(!test_master_start(&linkState,now))return;
    source=c.mode;linkState.external_pose=true;
    memset(&manualPose,0,sizeof(manualPose));manualPose.delay_ms=40;
    pcAt=poseAt=startAt=now;homing=true;homeTiming=false;reply="OK";
    snprintf(firstCause,sizeof(firstCause),"NONE");
    Serial.println("[START] HOME first; UART heartbeat required every 100ms; timeout 500ms");
}
void readPC(uint32_t now){
    for(unsigned n=0;n<128 && Serial.available();n++){
        char ch=(char)Serial.read();
        if(ch=='!'){trip("USER_STOP",true);reply="STOPPED";inputLen=0;overflow=false;continue;}
        if(ch=='\r')continue;
        if(ch=='\n'){
            input[inputLen]=0;pc_command_t c;
            if(!overflow && pc_parse(input,&c))command(c,now);
            else if(inputLen)Serial.println("[UART] Rejected malformed/checksum frame");
            inputLen=0;overflow=false;
        }else if(!overflow && inputLen<sizeof(input)-1)input[inputLen++]=ch;
        else overflow=true;
    }
}
void setup(){
    Serial.setTxBufferSize(2048); // Core 2.0.17 defaults to an unbuffered TX path.
    Serial.begin(115200,SERIAL_8N1,44,43);
    bootID=esp_random();if(!bootID)bootID=1;
    test_master_init(&linkState,millis());master_init(&encoder);
    SPI.begin(TEST_CAN_SCK,TEST_CAN_MISO,TEST_CAN_MOSI,TEST_CAN_CS);canOK=canbus.begin();
    parallel_i2c_io_t io;sensorsOK=platform_esp32_init(&io)&&parallel_i2c_init(&bus,&io,7,10,1000);
    for(unsigned i=0;i<7;i++)samples[i].result=AS5600_I2C_ERROR;
    bootAt=millis();
    Serial.printf("[BOOT] UART101 no WiFi; CAN=%u sensors=%u. Manual START only. STOP=!\n",canOK,sensorsOK);
    Serial.printf("[TIMING] encoderStep=%u ms CANpose=%u ms; HOME/test step=40 ms\n",(unsigned)STEP_DELAY_MS,(unsigned)TEST_POSE_MS);
}
void loop(){
    uint32_t now=millis();readPC(now);
    if(active() && now-pcAt>500U)trip("PC_HEARTBEAT_TIMEOUT");
    if(active() && source==PC_MANUAL && !homing && now-poseAt>500U)trip("PC_TARGET_TIMEOUT");
    if(canOK){
        canError=canbus.errors();if(canError){trip("CAN_ERROR");canbus.clearOverflow();}
        can_frame f;
        for(unsigned k=0;k<12 && canbus.receive(f);k++){
            if(f.can_id&(CAN_EFF_FLAG|CAN_RTR_FLAG|CAN_ERR_FLAG))continue;
            if(f.can_id==CAN_STATUS && f.can_dlc==8){
                bool wasActive=active();uint16_t oldToken=linkState.token;
                bool oldStatus=linkState.has_status;
                if(test_master_status(&linkState,f.data,now)){
                    if(oldStatus && oldToken!=linkState.token){hasAngles=false;halfAngles=false;}
                    if(wasActive && !active()){
                        if(oldToken!=linkState.token && !sessionLogPending){
                            sessionLogOld=oldToken;sessionLogNew=linkState.token;
                            sessionLogReason=linkState.slave_reason;sessionLogCAN=linkState.slave_error;
                            sessionLogPWM=linkState.pwm_ok;sessionLogPending=true;
                        }
                        const char *why=linkState.reason==TEST_SESSION_CHANGED?"SLAVE_SESSION_CHANGED":
                            linkState.slave_error?"SLAVE_CAN_ERROR":!linkState.pwm_ok?"SLAVE_PWM_ERROR":"SLAVE_LOCKED";
                        trip(why,true);
                    }
                }
            }else if((f.can_id==CAN_ANGLES_A || f.can_id==CAN_ANGLES_B) && f.can_dlc==8
                  && linkState.has_status && ((uint16_t)f.data[6]|((uint16_t)f.data[7]<<8))==linkState.token){
                if(f.can_id==CAN_ANGLES_A && f.data[1]==0){halfAngles=true;angleSeq=f.data[0];for(unsigned i=0;i<4;i++)partialAngles[i]=(int8_t)f.data[2+i];}
                else if(f.can_id==CAN_ANGLES_B && f.data[1]==1 && halfAngles && f.data[0]==angleSeq){
                    for(unsigned i=0;i<4;i++)partialAngles[i+4]=(int8_t)f.data[2+i];
                    memcpy(angles,partialAngles,8);hasAngles=true;halfAngles=false;anglesAt=now;
                }
            }
        }
    }
    if(sensorsOK && now-bootAt>=3000U && now-sampleAt>=20U){
        sampleAt=now;as5600_read_all(&bus,samples);master_sample(&encoder,samples,millis());
        if(active() && source==PC_ENCODER && encoder.mode==MASTER_FAULT){
            char cause[48]="ENCODER_TIMEOUT";
            for(unsigned i=0;i<7;i++)if(samples[i].result!=AS5600_OK){snprintf(cause,sizeof(cause),"E%u_%s",i+1,as5600_result_text(samples[i].result));break;}
            trip(cause);
        }
    }
    now=millis();
    if(active() && !linkState.slave_armed && now-startAt>1000U)trip("SLAVE_START_TIMEOUT");
    if(active() && homing && linkState.mode==TEST_RUNNING){
        bool atHome=hasAngles && now-anglesAt<300U;
        for(unsigned i=0;i<8;i++)if(angles[i]!=0)atHome=false;
        if(!atHome)homeTiming=false;
        else if(!homeTiming){homeTiming=true;homeAt=now;}
        if(homeTiming && now-homeAt>=3000U){homing=false;poseAt=now;linkState.step_at=now;Serial.println("[HOME] Slave commanded HOME held; running");}
        if(now-startAt>15000U)trip("HOME_TELEMETRY_TIMEOUT");
    }
    if(active()){
        linkState.external_pose=source!=PC_AUTO || homing;
        if(homing){memset(&linkState.target,0,sizeof(linkState.target));linkState.target.delay_ms=40;}
        else if(source==PC_MANUAL)linkState.target=manualPose;
        else if(source==PC_ENCODER){for(unsigned i=0;i<8;i++)linkState.target.angle[i]=encoder.pose[i];linkState.target.delay_ms=STEP_DELAY_MS;}
    }
    test_frame_t frame;bool wasActive=active();bool have=test_master_next(&linkState,now,&frame);
    if(wasActive && !active()){trip(linkState.reason==TEST_STATUS_TIMEOUT?"SLAVE_STATUS_TIMEOUT":"CAN_PACKET_TIMEOUT",true);have=false;}
    if(linkState.abort_motion){if(canOK)canbus.abortMotion();linkState.abort_motion=false;}
    if(canOK && have && canbus.send(frame.id,frame.data,frame.length,frame.kind==TEST_SEND_STOP))test_master_sent(&linkState,&frame,millis());
    if(sessionLogPending && Serial.availableForWrite()>=128){
        Serial.printf("[SLAVE SESSION] %u -> %u reason=%u CAN=0x%02X PWM=%u\n",
            (unsigned)sessionLogOld,(unsigned)sessionLogNew,
            (unsigned)sessionLogReason,(unsigned)sessionLogCAN,(unsigned)sessionLogPWM);
        sessionLogPending=false;
    }
    if(now-telemetryAt>=100U){telemetryAt=now;sendState(now);}
    delay(1);
}
