// Nano Classic A (ATmega328P, 5 V): USB-UART to laptop, hardware SPI to MCP2515.
#include <Arduino.h>
#include <EEPROM.h>
#include <avr/wdt.h>
#include "can_io.h"
#include "pc_protocol.h"
#include "test_master.h"
#include "test_config.h"
#include "momentary_button.h"
#include "panel_buzzer.h"

constexpr uint8_t CAN_CS_PIN = 10;  // Nano D10. SPI uses D11 MOSI, D12 MISO, D13 SCK.
RobotCAN bus(CAN_CS_PIN);
test_master_t link;
constexpr uint8_t PERMIT_PIN=A3, ESTOP_PIN=A4, BUZZER_PIN=A5;
MomentaryButton permitButton;
PanelBuzzer buzzer(BUZZER_PIN);
bool localPermit=false, localEstop=false, programBlocked=false;
uint32_t estopOpenAt=0;
pose_t goal;
uint32_t bootId, epoch=1, seq, hbAt, goalAt, startAt, homeAt, anglesAt, capAt, statusAt;
uint16_t capToken, packetId;
bool canOK, seenSeq, home, homeHeld, firstGoal, trackReady, haveAngles, half, cap;
uint8_t halfSeq, errors, why;
int8_t angles[8], partial[4];
pc_mode_t mode=PC_MANUAL;
char input[151], output[144];
uint8_t used, outSize, outOffset;
bool discard;
uint8_t diagnostic[8];
bool diagnosticPending;

bool moving(){return link.mode!=TEST_LOCKED;}
bool capable(uint32_t now){return cap && capToken==link.token && now-capAt<1500;}
bool freshAngles(uint32_t now){return haveAngles && now-anglesAt<300;}
void halt(uint8_t reason){
    if(reason!=1)programBlocked=true; // Only a fresh local PERMIT clears a fault.
    const bool hadPermission=localPermit || moving();
    localPermit=false;
    if(hadPermission && !localEstop)buzzer.play(PanelBuzzer::STOP,millis());
    link.stop_at=millis()-TEST_STOP_MS;
    test_master_stop(&link,TEST_USER_STOP);
    if(canOK)bus.abortMotion();
    epoch++;seenSeq=false;why=reason;
    home=homeHeld=firstGoal=trackReady=false;
    memset(&goal,0,sizeof(goal));goal.delay_ms=40;
}

void servicePanel(uint32_t now){
    const bool pressed=permitButton.pressed(digitalRead(PERMIT_PIN)==LOW,now);
    if(digitalRead(ESTOP_PIN)==HIGH){
        estopOpenAt=now;
        if(!localEstop){
            localEstop=true;
            halt(7);
            buzzer.play(PanelBuzzer::EMERGENCY,now);
        }
    }else if(now-estopOpenAt>=30U){
        if(localEstop){
            localEstop=false;
            buzzer.play(PanelBuzzer::SILENT,now);
        }
        if(pressed && !moving() && !localPermit && canOK && !errors && link.has_status &&
           now-link.status_at<300U && !link.slave_armed && link.pwm_ok && !link.slave_error){
            localPermit=true;
            programBlocked=false;
            buzzer.play(PanelBuzzer::PERMIT,now);
        }
    }
    buzzer.service(now);
}
void command(const pc_command_t &c,uint32_t now){
    if(c.boot!=bootId || c.epoch!=epoch || (seenSeq && !pc_newer(c.seq,seq)))return;
    seq=c.seq;seenSeq=true;
    if(c.op==PC_FAULT){halt(8);return;}
    if((c.op==PC_START || c.op==PC_RESUME) && !moving() && canOK && !errors && c.mode!=PC_RECORD_HOLD){
        const bool resume=c.op==PC_RESUME;
        const bool program=!resume && (c.mode==PC_RECORD_FOLLOW || c.mode==PC_PLAYBACK || c.mode==PC_HOME);
        if((!localPermit && !(program && !programBlocked)) || localEstop || digitalRead(ESTOP_PIN)==HIGH)return;
        if(resume && (!freshAngles(now) || link.slave_reason==1))return;
        if(c.mode==PC_PLAYBACK && !capable(now))return;
        if(!test_master_start(&link,now))return;
        localPermit=true;
        mode=c.mode;why=0;home=!resume;homeHeld=firstGoal=trackReady=false;
        hbAt=goalAt=startAt=now;
        memset(&goal,0,sizeof(goal));goal.delay_ms=40;
        if(resume){
            for(uint8_t i=0;i<8;i++)goal.angle[i]=angles[i];
            link.external_pose=true;link.target=goal;
        }
    }else if(moving() && c.op==PC_HB)hbAt=now;
    else if(moving() && ((mode==PC_PLAYBACK && c.op==PC_TRACK) ||
              (mode!=PC_PLAYBACK && mode!=PC_AUTO && c.op==PC_MOVE))){
        goal=c.pose;goalAt=now;firstGoal=true;
    }
}
void receivePC(uint32_t now){
    for(uint8_t n=0;n<48 && Serial.available();n++){
        char ch=Serial.read();
        if(ch=='!'){halt(1);used=0;discard=false;}
        else if(ch=='\n'){
            input[used]=0;pc_command_t c;
            if(!discard && pc_parse(input,&c))command(c,now);
            used=0;discard=false;
        }else if(ch!='\r'){
            if(used<sizeof(input)-1 && !discard)input[used++]=ch;
            else discard=true;
        }
    }
}
void receiveCAN(uint32_t now){
    can_frame f;
    for(uint8_t k=0;k<12 && bus.receive(f);k++){
        if(f.can_id==CAN_STATUS && f.can_dlc==8){
            bool was=moving();uint16_t old=link.token;
            if(!test_master_status(&link,f.data,now))continue;
            if(old!=link.token){half=haveAngles=cap=false;}
            if(was && !moving())halt(old!=link.token?4:5);
            else if(localPermit && (old!=link.token || link.slave_error || !link.pwm_ok))halt(5);
        }else if(f.can_id==CAN_CAPABILITIES && f.can_dlc==4 && f.data[0]==PROTOCOL_VERSION){
            cap=f.data[3]&1;capAt=now;capToken=word(f.data[2],f.data[1]);
        }else if(f.can_id==CAN_RX_DIAGNOSTIC && f.can_dlc==8 && f.data[0]==PROTOCOL_VERSION){
            memcpy(diagnostic,f.data,8);diagnosticPending=true;
        }else if(f.can_dlc==8 && link.has_status && word(f.data[7],f.data[6])==link.token){
            if(f.can_id==CAN_ANGLES_A && f.data[1]==0){
                memcpy(partial,f.data+2,4);half=true;halfSeq=f.data[0];
            }else if(f.can_id==CAN_ANGLES_B && f.data[1]==1 && half && halfSeq==f.data[0]){
                memcpy(angles,partial,4);memcpy(angles+4,f.data+2,4);
                pose_t checked={};checked.delay_ms=40;
                for(uint8_t i=0;i<8;i++)checked.angle[i]=angles[i];
                half=false;haveAngles=pose_valid(&checked);anglesAt=now;
            }
        }
    }
}
void control(uint32_t now){
    if(!moving())return;
    if(now-hbAt>=500 || (!home && mode!=PC_AUTO && mode!=PC_HOME && now-goalAt>=500)){halt(2);return;}
    if(errors || (mode==PC_PLAYBACK && !capable(now))){halt(5);return;}
    if(home && now-startAt>=15000){halt(3);return;}
    link.external_pose=home || mode!=PC_AUTO;
    if(home){
        memset(&link.target,0,sizeof(link.target));link.target.delay_ms=40;
        bool atHome=link.mode==TEST_RUNNING && freshAngles(now);
        for(uint8_t i=0;i<8;i++)if(angles[i])atHome=false;
        if(atHome && !homeHeld)homeAt=now;
        homeHeld=atHome;
        if(atHome && now-homeAt>=3000){
            if(mode==PC_HOME){halt(1);return;}
            home=false;goalAt=now;link.step_at=now;
            buzzer.play(PanelBuzzer::RUN,now);
        }
    }else if(link.external_pose){
        link.target=goal;
        if(mode==PC_PLAYBACK && firstGoal && freshAngles(now)){
            bool atFirst=true;
            for(uint8_t i=0;i<8;i++)if(angles[i]!=goal.angle[i])atFirst=false;
            if(atFirst)trackReady=true;
        }
    }
    link.pose_period_ms=trackReady?40:50;
}
void publish(uint32_t now){
    if(outOffset==outSize && (diagnosticPending || now-statusAt>=100)){
        int length;
        if(diagnosticPending){
            length=snprintf_P(output,sizeof(output),PSTR("@D1 %u %u %u %u %u %u"),
                word(diagnostic[2],diagnostic[1]),diagnostic[3],diagnostic[4],diagnostic[5],diagnostic[6],diagnostic[7]);
            diagnosticPending=false;
        }else{
            statusAt=now;
            const unsigned flags=8U | (localEstop?BUTTON_ESTOP:0) | (localPermit?BUTTON_PERMIT:0) |
                                 (!programBlocked && !localEstop?4U:0U);
            length=snprintf_P(output,sizeof(output),PSTR("@G1 %lu %lu %lu %u %u %u %u %u %u %u %u %u %u %u %u %u %u %d %d %d %d %d %d %d %d %u %u"),
              (unsigned long)bootId,(unsigned long)epoch,(unsigned long)now,link.mode,home,trackReady,link.token,canOK,errors|link.slave_error,
              link.has_status && now-link.status_at<500,link.pwm_ok,link.slave_armed,link.slave_reason,
              capable(now),freshAngles(now),why,mode,angles[0],angles[1],angles[2],angles[3],angles[4],angles[5],angles[6],angles[7],
              1U,flags);
        }
        if(length>0 && length<(int)sizeof(output)-5){
            uint8_t crc=0;for(int i=1;i<length;i++)crc^=output[i];
            snprintf_P(output+length,sizeof(output)-length,PSTR("*%02X\n"),crc);
            outOffset=0;outSize=length+4;
        }
    }
    int room=Serial.availableForWrite();
    if(room && outOffset<outSize){
        uint8_t n=min((int)(outSize-outOffset),room);
        outOffset+=Serial.write((uint8_t*)output+outOffset,n);
    }
}
void setup(){
    pinMode(PERMIT_PIN,INPUT_PULLUP);
    pinMode(ESTOP_PIN,INPUT_PULLUP);
    buzzer.begin();
    estopOpenAt=millis();
    MCUSR=0;wdt_disable();Serial.begin(115200);
    EEPROM.get(0,bootId);bootId++;EEPROM.put(0,bootId);
    test_master_init(&link,millis());SPI.begin();canOK=bus.begin();wdt_enable(WDTO_1S);
}
void loop(){
    uint32_t now=millis();
    servicePanel(now);
    // Expire before processing a late command.
    if(moving() && (now-hbAt>=500 || (!home && mode!=PC_AUTO && mode!=PC_HOME && now-goalAt>=500)))halt(2);
    receivePC(now);
    if(canOK){errors=bus.errors();if(errors){if(moving() || localPermit)halt(5);bus.clearOverflow();}receiveCAN(now);}
    if(localPermit && now-link.status_at>=500U)halt(5);
    if(digitalRead(ESTOP_PIN)==HIGH)servicePanel(now);
    control(now);
    bool was=moving();test_frame_t f;
    bool have=test_master_next(&link,now,&f);
    if(was && !moving()){halt(6);have=false;}
    if(link.abort_motion){if(canOK)bus.abortMotion();link.abort_motion=false;}
    if(canOK && have){
        if(f.kind==TEST_SEND_FRAGMENT && link.packet_index==0)packetId=trackReady?CAN_TRACK:CAN_MOVE;
        uint16_t id=f.kind==TEST_SEND_FRAGMENT?packetId:f.id;
        if(bus.send(id,f.data,f.length,f.kind==TEST_SEND_STOP))test_master_sent(&link,&f,now);
    }
    publish(now);wdt_reset();
}
