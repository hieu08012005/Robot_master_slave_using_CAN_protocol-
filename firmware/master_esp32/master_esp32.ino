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
#include "momentary_button.h"
#include "panel_buzzer.h"
#if !defined(CONFIG_IDF_TARGET_ESP32S3) || ARDUINO_USB_CDC_ON_BOOT
#error "ESP32S3, USB CDC On Boot Disabled; use USB-UART (RX44 TX43)"
#endif
// No WiFi, HTTP or WebSocket task in this firmware.
RobotCAN canbus(TEST_CAN_CS);
test_master_t linkState;
master_control_t encoder;
parallel_i2c_t bus;
as5600_sample_t samples[7];
const int encoderDirections[7]=ENCODER_DIRECTIONS;
const float encoderGains[7]=ENCODER_GAINS;
pc_mode_t source=PC_ENCODER;
pose_t manualPose;
int16_t resumeOffset[8]={};
const int16_t resumeLo[8]={-80,-70,-70,-70,-73,-77,-74,-76};
const int16_t resumeHi[8]={97,70,70,70,91,78,89,87};
bool canOK=false,sensorsOK=false,seqSeen=false,hasAngles=false,halfAngles=false;
bool homing=false,homeTiming=false;
bool recordHold=false,playbackReady=false,havePlaybackTarget=false,slaveTrack=false;
uint16_t trackToken=0;
uint32_t trackCapabilityAt=0,recordSequence=0,recordDrops=0;
uint32_t rejectedFrames=0,rejectionLogAt=0;
bool recordLogPending=false;
char recordLogCause[48];
uint32_t recordLogSamples=0,recordLogDrops=0;
bool rxLogPending=false;
uint8_t rxDiagnostic[8]={};
uint16_t rxLogLastToken=0;
uint32_t rxLogAt=0;
bool rxLogSeen=false;
bool sessionLogPending=false;
uint16_t sessionLogOld=0,sessionLogNew=0;
uint8_t sessionLogReason=0,sessionLogCAN=0,sessionLogPWM=0;
uint8_t canError=0,angleSeq=0;
int8_t angles[8]={},partialAngles[8]={};
uint32_t bootID=0,epoch=1,lastSeq=0,ackSeq=0,pcAt=0,poseAt=0,bootAt=0,sampleAt=0,telemetryAt=0,anglesAt=0,homeAt=0,startAt=0;
const char *reply="IDLE";
MomentaryButton startButton;
PanelBuzzer buzzer(MASTER_BUZZER_PIN);
uint32_t masterStartCount=0, masterStopCount=0;
bool masterStop=false, masterEstop=false;
bool stopReported=false, estopReported=false;
uint32_t stopClosedAt=0;
enum MasterZeroState { ZERO_IDLE, ZERO_SAMPLING, ZERO_DONE, ZERO_TIMEOUT, ZERO_CANCELED };
MasterZeroState masterZeroState=ZERO_IDLE;
uint32_t masterZeroAt=0, masterZeroRevision=0;
char firstCause[48]="BOOT";
char input[152];uint8_t inputLen=0;bool overflow=false;
bool motionActive(){return linkState.mode!=TEST_LOCKED;}
bool active(){return motionActive() || recordHold;}
bool recording(){return recordHold || (source==PC_RECORD_FOLLOW && motionActive() && !homing);}
bool trackAvailable(uint32_t now){return slaveTrack && trackToken==linkState.token && now-trackCapabilityAt<1500U;}
const char *sourceName(){
    switch(source){
    case PC_RECORD_HOLD:return "RECORD_HOLD";
    case PC_SOURCE:return "SOURCE";
    case PC_RECORD_FOLLOW:return "RECORD_FOLLOW";
    case PC_PLAYBACK:return "PLAYBACK";
    case PC_MANUAL:return "MANUAL";
    case PC_AUTO:return "AUTO";
    case PC_HOME:return "HOME";
    default:return "ENCODER";
    }
}
void trip(const char *cause,bool explicitStop=false){
    bool wasRecording=recording();
    if(masterZeroState==ZERO_SAMPLING && explicitStop){
        encoder.mode=MASTER_FAULT;
        encoder.count=0;
        masterZeroState=ZERO_CANCELED;
    }
    if(active() || explicitStop){
        linkState.stop_at=millis()-TEST_STOP_MS;
        if(!estopReported)buzzer.play(PanelBuzzer::STOP,millis());
        snprintf(firstCause,sizeof(firstCause),"%s",cause);
        epoch++;seqSeen=false;homing=false;homeTiming=false;
        recordHold=false;playbackReady=false;havePlaybackTarget=false;
    }
    test_master_stop(&linkState,TEST_USER_STOP);
    if(canOK)canbus.abortMotion();
    if(wasRecording){
        recordLogPending=true;snprintf(recordLogCause,sizeof(recordLogCause),"%s",cause);
        recordLogSamples=recordSequence;recordLogDrops=recordDrops;
    }
}
bool masterInputsOK(uint32_t now){
    return !masterStop && !masterEstop && now-stopClosedAt>=30U;
}

void serviceButtons(uint32_t now){
    const bool stopOpen=digitalRead(MASTER_STOP_PIN)==HIGH;
    const bool estopOpen=digitalRead(MASTER_ESTOP_PIN)==HIGH;
    const bool startPressed=startButton.pressed(digitalRead(MASTER_START_PIN)==LOW,now);
    if(stopOpen || estopOpen)stopClosedAt=now;
    const bool newlyStopped=stopOpen && !stopReported;
    const bool newlyEmergency=estopOpen && !estopReported;
    if(newlyStopped){masterStopCount++;stopReported=true;}
    if(newlyEmergency)estopReported=true;
    masterStop=stopOpen;
    masterEstop=estopOpen;
    if(masterInputsOK(now)){
        if(estopReported)buzzer.play(PanelBuzzer::SILENT,now);
        stopReported=false;estopReported=false;
    }
    if(newlyEmergency || newlyStopped)trip(masterEstop?"MASTER_ESTOP":"MASTER_BUTTON_STOP",true);
    if(newlyEmergency)buzzer.play(PanelBuzzer::EMERGENCY,now);
    if(startPressed && !active() && masterInputsOK(now))masterStartCount++;
    buzzer.service(now);
}
bool healthy(){for(unsigned i=0;i<7;i++)if(samples[i].result!=AS5600_OK)return false;return true;}
void sendState(uint32_t now){
    String s; s.reserve(650);
    s="{\"v\":1,\"kind\":\"state\",\"boot\":";s+=bootID;
    s+=",\"epoch\":";s+=epoch;s+=",\"t\":";s+=now;
    s+=",\"ack\":";s+=ackSeq;s+=",\"reply\":\"";s+=reply;
    s+="\",\"why\":\"";s+=firstCause;s+="\",\"state\":\"";s+=recordHold?"RECORDING":test_mode_name(linkState.mode);
    s+="\",\"source\":\"";s+=sourceName();
    s+="\",\"can\":";s+=canOK?1:0;s+=",\"err\":";s+=canError;
    s+=",\"slave\":";s+=(linkState.has_status && now-linkState.status_at<500U)?1:0;
    s+=",\"pwm\":";s+=linkState.pwm_ok?1:0;s+=",\"armed\":";s+=linkState.slave_armed?1:0;
    s+=",\"slaveReason\":";s+=linkState.slave_reason;s+=",\"zero\":";s+=encoder.count;
    s+=",\"masterZero\":";s+=(unsigned)masterZeroState;
    s+=",\"masterZeroRevision\":";s+=masterZeroRevision;
    s+=",\"gripperScale\":";s+=encoder.gripper_scale;
    s+=",\"encoderDirections\":[";for(unsigned i=0;i<7;i++){if(i)s+=',';s+=encoderDirections[i];}s+=']';
    s+=",\"encoderGains\":[";for(unsigned i=0;i<7;i++){if(i)s+=',';s+=encoderGains[i];}s+=']';
    s+=",\"encoderZero\":[";for(unsigned i=0;i<7;i++){if(i)s+=',';s+=encoder.zero[i];}s+=']';
    s+=",\"resumeV1\":1,\"encoderSourceV1\":1,\"trajectoryVersion\":1,\"slaveTrack\":";s+=trackAvailable(now)?1:0;
    s+=",\"recording\":";s+=recording()?1:0;
    s+=",\"recordDrops\":";s+=recordDrops;
    s+=",\"playbackReady\":";s+=playbackReady?1:0;
    s+=",\"home\":";s+=homing?1:0;
    s+=",\"slavePanelRequired\":0";
    s+=",\"buttons\":{\"masterStartCount\":";s+=masterStartCount;
    s+=",\"masterStopCount\":";s+=masterStopCount;
    s+=",\"masterStop\":";s+=masterStop?1:0;
    s+=",\"masterEstop\":";s+=estopReported?1:0;
    s+=",\"slaveEstop\":0,\"slavePermit\":0,\"slaveButtonsFresh\":0}";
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
    if(c.op==PC_RUN_NOTICE){
        if(!motionActive() && masterInputsOK(now)){
            buzzer.play(PanelBuzzer::RUN,now);
            reply="OK";
        }
        return;
    }
    if((c.op==PC_START || c.op==PC_RESUME) && !masterInputsOK(now))return;
    if(c.op==PC_ZERO_MASTER){
        if(active() || masterZeroState==ZERO_SAMPLING || !sensorsOK || !encoder.sampled ||
           now-encoder.last_sample>100U || !healthy() || linkState.slave_armed)return;
        const float gripperScale=encoder.gripper_scale;
        master_init(&encoder);
        master_set_gripper_scale(&encoder,gripperScale);
        masterZeroState=ZERO_SAMPLING;
        masterZeroAt=now;
        masterZeroRevision++;
        reply="OK";
        return;
    }
    if(masterZeroState==ZERO_SAMPLING && (c.op==PC_START || c.op==PC_RESUME))return;
    if(c.op==PC_HB){if(active()){pcAt=now;reply="OK";}return;}
    if(c.op==PC_GRIP_SCALE){
        // In SOURCE the PC knows whether samples are being recorded or followed live.
        if((!recording() || source==PC_SOURCE) && !(motionActive() && source==PC_PLAYBACK) && master_set_gripper_scale(&encoder,(float)c.gripper_scale_x100/100.0f))reply="OK";
        return;
    }
    if(c.op==PC_MOVE){
        if(active() && source==PC_MANUAL){manualPose=c.pose;manualPose.delay_ms=40;poseAt=now;reply="OK";}
        return;
    }
    if(c.op==PC_TRACK){
        if(motionActive() && source==PC_PLAYBACK){manualPose=c.pose;havePlaybackTarget=true;poseAt=now;reply="OK";}
        return;
    }
    if(c.op==PC_START && c.mode==PC_SOURCE && !active()){
        if(!sensorsOK || encoder.count!=ZERO_SAMPLES || !healthy() || now-encoder.last_sample>100U)return;
        if(encoder.mode==MASTER_FAULT && !master_rearm(&encoder,samples,now))return;
        recordHold=true;source=PC_SOURCE;pcAt=now;recordSequence=recordDrops=0;
        reply="OK";snprintf(firstCause,sizeof(firstCause),"NONE");
        Serial.println("[SOURCE] Encoder UART online");return;
    }
    if((c.op!=PC_START && c.op!=PC_RESUME) || active() || !canOK || canError)return;
    const bool resume=c.op==PC_RESUME;
    const pc_mode_t requested=c.mode;
    if(requested==PC_ENCODER && resume && (!sensorsOK || !healthy() || now-encoder.last_sample>100U))return;
    if(requested==PC_ENCODER || requested==PC_RECORD_HOLD || requested==PC_RECORD_FOLLOW){
        if(!sensorsOK || encoder.count!=ZERO_SAMPLES || !healthy() || now-encoder.last_sample>100U)return;
        if(encoder.mode==MASTER_FAULT && !master_rearm(&encoder,samples,now))return;
    }
    if(requested==PC_RECORD_HOLD){
        if(!linkState.has_status || linkState.slave_armed || !linkState.pwm_ok || linkState.slave_error || now-linkState.status_at>=300U)return;
        recordHold=true;source=c.mode;pcAt=startAt=now;recordSequence=recordDrops=0;
        reply="OK";snprintf(firstCause,sizeof(firstCause),"NONE");
        Serial.println("[RECORD] Bat dau ghi; slave giu yen");return;
    }
    if(requested==PC_PLAYBACK && !trackAvailable(now))return;
    if(resume && (!hasAngles || now-anglesAt>=300U || linkState.slave_reason==1))return;
    if(!test_master_start(&linkState,now))return;
    source=requested;linkState.external_pose=true;
    memset(&manualPose,0,sizeof(manualPose));manualPose.delay_ms=40;
    pcAt=poseAt=startAt=now;homing=!resume;homeTiming=false;reply="OK";
    recordSequence=recordDrops=0;playbackReady=false;havePlaybackTarget=false;
    for(unsigned i=0;i<8;i++){
        resumeOffset[i]=resume && requested==PC_ENCODER ? angles[i]-encoder.pose[i] : 0;
        if(resume)manualPose.angle[i]=angles[i];
    }
    if(resume)linkState.target=manualPose;
    snprintf(firstCause,sizeof(firstCause),"NONE");
    if(resume)Serial.println("[RESUME] Hold current slave pose; no HOME; encoder rebased");
    else Serial.println("[START] HOME first; UART heartbeat required every 100ms; timeout 500ms");
}
void sendRecordSample(uint32_t now){
    char body[128];
    unsigned long sequence=recordSequence++;
    int length=snprintf(body,sizeof(body),"R %lu %lu %lu %lu %d %d %d %d %d %d %d",
        (unsigned long)bootID,(unsigned long)epoch,sequence,(unsigned long)now,
        encoder.pose[0],encoder.pose[1],encoder.pose[3],encoder.pose[4],encoder.pose[5],encoder.pose[6],encoder.pose[7]);
    if(length<0 || length>=(int)sizeof(body) || Serial.availableForWrite()<length+64){recordDrops++;return;}
    uint8_t crc=0;for(int i=0;i<length;i++)crc^=(uint8_t)body[i];
    Serial.printf("@%s*%02X\n",body,crc);
}
void readPC(uint32_t now){
    for(unsigned n=0;n<128 && Serial.available();n++){
        char ch=(char)Serial.read();
        if(ch=='!'){trip("USER_STOP",true);reply="STOPPED";inputLen=0;overflow=false;continue;}
        if(ch=='\r')continue;
        if(ch=='\n'){
            input[inputLen]=0;pc_command_t c;
            if(!overflow && pc_parse(input,&c))command(c,now);
            else if(inputLen)rejectedFrames++;
            inputLen=0;overflow=false;
        }else if(!overflow && inputLen<sizeof(input)-1)input[inputLen++]=ch;
        else overflow=true;
    }
}
void setup(){
    buzzer.begin();
    pinMode(MASTER_START_PIN,INPUT_PULLUP);
    pinMode(MASTER_STOP_PIN,INPUT_PULLUP);
    pinMode(MASTER_ESTOP_PIN,INPUT_PULLUP);
    stopClosedAt=millis();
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
    uint32_t now=millis();serviceButtons(now);readPC(now);
    if(active() && now-pcAt>500U)trip("PC_HEARTBEAT_TIMEOUT");
    if(motionActive() && (source==PC_MANUAL || source==PC_PLAYBACK) && !homing && now-poseAt>500U)trip("PC_TARGET_TIMEOUT");
    if(canOK && !(recordHold && source==PC_SOURCE)){
        canError=canbus.errors();if(canError){trip("CAN_ERROR");canbus.clearOverflow();}
        can_frame f;
        for(unsigned k=0;k<12 && canbus.receive(f);k++){
            if(f.can_id&(CAN_EFF_FLAG|CAN_RTR_FLAG|CAN_ERR_FLAG))continue;
            if(f.can_id==CAN_STATUS && f.can_dlc==8){
                bool wasActive=active();uint16_t oldToken=linkState.token;
                bool oldStatus=linkState.has_status;
                if(test_master_status(&linkState,f.data,now)){
                    bool wasHolding=recordHold;
                    if(oldStatus && oldToken!=linkState.token){
                        hasAngles=false;halfAngles=false;slaveTrack=false;
                    }
                    if(wasHolding){
                        if(oldStatus && oldToken!=linkState.token)trip("SLAVE_SESSION_CHANGED",true);
                        else if(linkState.slave_error)trip("SLAVE_CAN_ERROR",true);
                        else if(!linkState.pwm_ok)trip("SLAVE_PWM_ERROR",true);
                        else if(linkState.slave_armed)trip("SLAVE_ARMED_DURING_RECORD",true);
                    }
                    if(!wasHolding && wasActive && !active()){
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
            }else if(f.can_id==CAN_RX_DIAGNOSTIC && f.can_dlc==8 && f.data[0]==PROTOCOL_VERSION && f.data[3]<=RX_FAULT_BUS){
                uint16_t token=(uint16_t)f.data[1]|((uint16_t)f.data[2]<<8);
                if(!rxLogSeen || token!=rxLogLastToken || now-rxLogAt>=1000U){
                    memcpy(rxDiagnostic,f.data,8);rxLogPending=rxLogSeen=true;rxLogLastToken=token;rxLogAt=now;
                }
            }else if(f.can_id==CAN_CAPABILITIES && f.can_dlc==4 && f.data[0]==PROTOCOL_VERSION){
                trackToken=(uint16_t)f.data[1]|((uint16_t)f.data[2]<<8);
                slaveTrack=(f.data[3]&1)!=0;trackCapabilityAt=now;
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
        if(active() && (source==PC_SOURCE || source==PC_ENCODER || source==PC_RECORD_HOLD || source==PC_RECORD_FOLLOW) && encoder.mode==MASTER_FAULT){
            char cause[48]="ENCODER_TIMEOUT";
            for(unsigned i=0;i<7;i++)if(samples[i].result!=AS5600_OK){snprintf(cause,sizeof(cause),"E%u_%s",i+1,as5600_result_text(samples[i].result));break;}
            trip(cause);
        }
        if(recording() && encoder.mode==MASTER_RUN)sendRecordSample(millis());
    }
    now=millis();
    serviceButtons(now);
    if(masterZeroState==ZERO_SAMPLING){
        if(encoder.mode==MASTER_RUN)masterZeroState=ZERO_DONE;
        else if(now-masterZeroAt>=10000U){
            encoder.mode=MASTER_FAULT;
            encoder.count=0;
            masterZeroState=ZERO_TIMEOUT;
        }
    }
    if(motionActive() && !linkState.slave_armed && now-startAt>1000U)trip("SLAVE_START_TIMEOUT");
    if(recordHold && source!=PC_SOURCE && (!linkState.has_status || now-linkState.status_at>500U))trip("SLAVE_STATUS_TIMEOUT");
    if(active() && homing && linkState.mode==TEST_RUNNING){
        bool atHome=hasAngles && now-anglesAt<300U;
        for(unsigned i=0;i<8;i++)if(angles[i]!=0)atHome=false;
        if(!atHome)homeTiming=false;
        else if(!homeTiming){homeTiming=true;homeAt=now;}
        if(homeTiming && now-homeAt>=3000U){
            if(source==PC_HOME){trip("HOME_COMPLETE",true);return;}
            homing=false;poseAt=now;linkState.step_at=now;
            buzzer.play(PanelBuzzer::RUN,now);
            Serial.println("[HOME] Slave commanded HOME held; running");
        }
        if(now-startAt>15000U)trip("HOME_TELEMETRY_TIMEOUT");
    }
    if(motionActive()){
        linkState.external_pose=source!=PC_AUTO || homing;
        if(homing){memset(&linkState.target,0,sizeof(linkState.target));linkState.target.delay_ms=40;}
        else if(source==PC_MANUAL || source==PC_PLAYBACK)linkState.target=manualPose;
        else if(source==PC_ENCODER || source==PC_RECORD_FOLLOW){
            for(unsigned i=0;i<8;i++){
                int16_t q=encoder.pose[i]+resumeOffset[i];
                linkState.target.angle[i]=q<resumeLo[i]?resumeLo[i]:q>resumeHi[i]?resumeHi[i]:q;
            }
            linkState.target.delay_ms=STEP_DELAY_MS;
        }
        if(source==PC_PLAYBACK && !homing && havePlaybackTarget && !playbackReady){
            bool atFirst=hasAngles && now-anglesAt<300U;
            for(unsigned i=0;i<8;i++)if(angles[i]!=manualPose.angle[i])atFirst=false;
            if(atFirst){playbackReady=true;Serial.println("[PLAY] Da toi diem dau; san sang phat");}
        }
        if(source==PC_PLAYBACK && playbackReady && !trackAvailable(now))trip("SLAVE_TRACK_UNAVAILABLE");
        linkState.pose_period_ms=source==PC_PLAYBACK && playbackReady?40:0;
    }
    test_frame_t frame;bool wasActive=motionActive();bool have=test_master_next(&linkState,now,&frame);
    if(wasActive && !motionActive()){trip(linkState.reason==TEST_STATUS_TIMEOUT?"SLAVE_STATUS_TIMEOUT":"CAN_PACKET_TIMEOUT",true);have=false;}
    if(linkState.abort_motion){if(canOK)canbus.abortMotion();linkState.abort_motion=false;}
    if(canOK && have && !(recordHold && source==PC_SOURCE)){
        uint16_t frameID=frame.id;
        if(frame.kind==TEST_SEND_FRAGMENT && source==PC_PLAYBACK && playbackReady)frameID=CAN_TRACK;
        if(canbus.send(frameID,frame.data,frame.length,frame.kind==TEST_SEND_STOP)){
            test_master_sent(&linkState,&frame,millis());
        }
    }
    if(sessionLogPending && Serial.availableForWrite()>=128){
        Serial.printf("[SLAVE SESSION] %u -> %u reason=%u CAN=0x%02X PWM=%u\n",
            (unsigned)sessionLogOld,(unsigned)sessionLogNew,
            (unsigned)sessionLogReason,(unsigned)sessionLogCAN,(unsigned)sessionLogPWM);
        sessionLogPending=false;
    }
    if(now-telemetryAt>=(recording()?200U:100U)){telemetryAt=now;sendState(now);}
    if(recordLogPending && Serial.availableForWrite()>=128){
        Serial.printf("[RECORD] Da dung: %s; mau=%lu, mat=%lu\n",recordLogCause,(unsigned long)recordLogSamples,(unsigned long)recordLogDrops);
        recordLogPending=false;
    }
    if(rxLogPending && Serial.availableForWrite()>=128){
        const char *names[]={"NONE","DLC","ORDER","SIZE","SHORT","CRC","POSE","PART","BUS"};
        Serial.printf("[SLAVE RX] token=%u fault=%s seq=%u got=%u need=%u CAN=0x%02X\n",
            (unsigned)rxLogLastToken,names[rxDiagnostic[3]],(unsigned)rxDiagnostic[4],
            (unsigned)rxDiagnostic[5],(unsigned)rxDiagnostic[6],(unsigned)rxDiagnostic[7]);
        rxLogPending=false;
    }
    if(rejectedFrames && now-rejectionLogAt>=1000U && Serial.availableForWrite()>=128){
        Serial.printf("[UART] Bo %lu khung sai dinh dang/checksum\n",(unsigned long)rejectedFrames);
        rejectedFrames=0;rejectionLogAt=now;
    }
    delay(1);
}
