#include <Arduino.h>
#include <SPI.h>
#include <ctype.h>
#include <string.h>
#include "test_config.h"
#include "test_master.h"
#include "can_io.h"
#include "startup_gate.h"
#if !defined(CONFIG_IDF_TARGET_ESP32S3) || ARDUINO_USB_CDC_ON_BOOT
#error "Select ESP32S3 Dev Module, USB CDC On Boot Disabled; use USB-UART"
#endif

RobotCAN canbus(TEST_CAN_CS);
test_master_t master;
startup_gate_t startup;
bool canOK=false,anglesPending=false,hasAngles=false;
uint8_t canErrors=0,anglesSequence=0;
int8_t pendingAngles[8]={},slaveAngles[8]={};
uint32_t anglesAt=0,printAt=0,canRetryAt=0;
char command[16];uint8_t commandLength=0;bool commandOverflow=false;

void help(){
    Serial.printf("AUTO boot=%u: waits for healthy locked slave for 3s, then HOME 3s. STOP cancels auto.\r\n",TEST_AUTO_START_ON_BOOT);
    Serial.println("START + Enter: send heartbeat and HOME; slave starts on valid CAN pose. No ARM button.");
    Serial.println("STOP + Enter or !: latch STOP; a new START is required to resume.");
    Serial.println("?: show help. Run with code_slave_101, CAN125k/8MHz (not tutorial500k).");
}
void emergencyStop(){
    startup_gate_cancel(&startup);
    test_master_stop(&master,TEST_USER_STOP);
    if(canOK)canbus.abortMotion();
    Serial.println("[STOP] Requested over CAN; slave PWM may hold its last setpoint. Check slave status.");
}
void serialCommands(){
    for(uint8_t n=0;n<32 && Serial.available();n++){
        char ch=(char)Serial.read();
        if(ch=='!'){emergencyStop();commandLength=0;commandOverflow=false;continue;}
        if(ch=='\r' || ch=='\n'){
            if(commandOverflow)Serial.println("[CMD] Too long; ignored");
            else if(commandLength){
                command[commandLength]=0;
                if(!strcmp(command,"STOP"))emergencyStop();
                else if(!strcmp(command,"START")){
                    startup_gate_cancel(&startup);
                    if(canOK && !canErrors && test_master_start(&master,millis()))
                        Serial.println("[READY] Sending heartbeat + HOME; waiting for slave to accept the CAN pose.");
                    else Serial.println("[START DENIED] Need fresh locked slave, PWM OK, CAN OK. Check status below.");
                }else if(!strcmp(command,"?"))help();
                else Serial.println("[CMD] Use START / STOP / ?");
            }
            commandLength=0;commandOverflow=false;
        }else if(!commandOverflow){
            if(commandLength>=sizeof(command)-1)commandOverflow=true;
            else command[commandLength++]=(char)toupper((unsigned char)ch);
        }
    }
}
void handleFrame(const can_frame &f,uint32_t now){
    if(f.can_id&(CAN_EFF_FLAG|CAN_RTR_FLAG|CAN_ERR_FLAG))return;
    if(f.can_id==CAN_STATUS && f.can_dlc==8){
        uint16_t oldToken=master.token;
        if(test_master_status(&master,f.data,now) && oldToken!=master.token){
            hasAngles=false;anglesPending=false;
        }
    }else if((f.can_id==CAN_ANGLES_A || f.can_id==CAN_ANGLES_B) && f.can_dlc==8
             && master.has_status && ((uint16_t)f.data[6]|((uint16_t)f.data[7]<<8))==master.token){
        if(f.can_id==CAN_ANGLES_A && f.data[1]==0){
            anglesSequence=f.data[0];anglesPending=true;
            for(uint8_t i=0;i<4;i++)pendingAngles[i]=(int8_t)f.data[2+i];
        }else if(f.can_id==CAN_ANGLES_B && f.data[1]==1 && anglesPending && f.data[0]==anglesSequence){
            for(uint8_t i=0;i<4;i++)pendingAngles[i+4]=(int8_t)f.data[2+i];
            memcpy(slaveAngles,pendingAngles,sizeof(slaveAngles));
            anglesPending=false;hasAngles=true;anglesAt=now;
        }
    }
}
void printState(uint32_t now){
    Serial.printf("[STATE] t=%lu mode=%s masterReason=%u CAN=%u err=0x%02X profile=%u/28\r\n",
      (unsigned long)now,test_mode_name(master.mode),(unsigned)master.reason,(unsigned)canOK,
      (unsigned)canErrors,(unsigned)(master.profile_step+1));
    if(master.has_status){
        Serial.printf("[SLAVE] age=%lu ms token=%u armed=%u reason=%u PWM=%u err=0x%02X acceptedSeq=%u masterSeq=%u\r\n",
          (unsigned long)(now-master.status_at),(unsigned)master.token,(unsigned)master.slave_armed,
          (unsigned)master.slave_reason,(unsigned)master.pwm_ok,(unsigned)master.slave_error,
          (unsigned)master.accepted_seq,(unsigned)master.move_seq);
    }else Serial.println("[SLAVE] No status ID0x300 received; no motion allowed");
    char text[TEXT_CAP];
    if(pose_text(&master.target,text,sizeof(text))){Serial.print("[TARGET] ");Serial.print(text);}
    if(hasAngles && (uint32_t)(now-anglesAt)<500U && (uint32_t)(now-master.status_at)<500U){
        Serial.print("[SLAVE PWM angles] ");
        for(uint8_t i=0;i<8;i++){if(i)Serial.print(' ');Serial.print((int)slaveAngles[i]);}Serial.println();
    }else Serial.println("[SLAVE PWM angles] -- (no fresh telemetry)");
}
void setup(){
    // HardwareSerial.begin: baud, format, RX pin, TX pin (RX comes first).
    Serial.begin(115200,SERIAL_8N1,TEST_UART_RX,TEST_UART_TX);delay(300);
    Serial.println("\r\n[BOOT] MASTER_CAN_ANGLE_TEST - ESP32-S3 -> code_slave_101");
    Serial.println("CAN125000 / MCP8MHz / CS10 MOSI11 SCK12 MISO13. No encoders or WiFi.");
    test_master_init(&master,millis());
    startup_gate_init(&startup,TEST_AUTO_START_ON_BOOT!=0);
    SPI.begin(TEST_CAN_SCK,TEST_CAN_MISO,TEST_CAN_MOSI,TEST_CAN_CS);
    canOK=canbus.begin();canRetryAt=millis();
    if(!canOK)startup_gate_cancel(&startup);
    Serial.printf("[CAN] init=%s profile=%s\r\n",canOK?"OK":"FAILED",test_profile_valid()?"VALID":"INVALID");
    if(!test_profile_valid())test_master_stop(&master,TEST_INTERNAL_FAULT);
    help();
}
void loop(){
    uint32_t now=millis();
    if(!canOK && (uint32_t)(now-canRetryAt)>=2000U){
        canRetryAt=now;canOK=canbus.begin();
        Serial.printf("[CAN] retry init=%s; motion stays locked\r\n",canOK?"OK":"FAILED");
    }
    if(canOK){
        canErrors=canbus.errors();
        if(canErrors){test_master_stop(&master,TEST_CAN_FAULT);canbus.clearOverflow();}
        can_frame f;
        for(uint8_t i=0;i<12 && canbus.receive(f);i++)handleFrame(f,millis());
    }
    serialCommands();
    if(master.reason!=TEST_BOOT && master.reason!=TEST_NO_FAULT)startup_gate_cancel(&startup);
    bool ready=canOK && !canErrors && master.mode==TEST_LOCKED && master.has_status
        && (uint32_t)(millis()-master.status_at)<300U && !master.slave_armed
        && master.pwm_ok && !master.slave_error && test_profile_valid();
    if(startup_gate_tick(&startup,ready,millis(),TEST_AUTO_START_WAIT_MS)){
        if(test_master_start(&master,millis()))
            Serial.println("[AUTO] Starting once: HOME 3s, then angle test. STOP or ! to stop.");
    }
    test_frame_t frame;bool hasFrame=test_master_next(&master,millis(),&frame);
    if(master.abort_motion){
        if(canOK)canbus.abortMotion();
        master.abort_motion=false;
    }
    if(canOK && hasFrame && canbus.send(frame.id,frame.data,frame.length,frame.kind==TEST_SEND_STOP)){
        test_master_sent(&master,&frame,millis());
    }
    now=millis();
    if((uint32_t)(now-printAt)>=1000U){printAt=now;printState(now);}
    delay(1);
}
