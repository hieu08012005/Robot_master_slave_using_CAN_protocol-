#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <WebSocketsServer.h>
#include <atomic>
#include "network_config.h"
#include "app_config.h"
#include "platform_esp32.h"
#include "master_control.h"
#include "can_io.h"
#include "protocol.h"
#include "web_page.h"
#include "wifi_start.h"
#include "esp_system.h"
#include "startup_gate.h"
#if !defined(CONFIG_IDF_TARGET_ESP32S3) || ARDUINO_USB_CDC_ON_BOOT
#error "Select ESP32S3 and disable USB CDC On Boot; encoders use GPIO19/20"
#endif
RobotCAN canbus(CAN_CS_PIN);
parallel_i2c_t bus;
master_control_t control;
startup_gate_t startup;
bool bootHome=false,homeTiming=false;
uint32_t homeAt=0,startAt=0;
char serialCommand[16];uint8_t serialLength=0;bool serialOverflow=false;
as5600_sample_t samples[7];
WebServer http(WIFI_HTTP_PORT);
WebSocketsServer websocket(WIFI_WS_PORT);
std::atomic<bool> webStop(false),webPrepare(false);
std::atomic<int> prepareResult(0);
std::atomic<bool> apReady(false);
portMUX_TYPE snapshotMux=portMUX_INITIALIZER_UNLOCKED;
struct Snapshot {
    uint32_t sampledAt,statusAt,anglesAt;bool hasStatus,hasAngles,stop,armed,calibrated,slaveReady,autoPending,home;
    uint8_t mode,zeroCount,canError,reason,valid[7];uint16_t raw[7];int target[8],slave[8];char command[TEXT_CAP];
} snapshot;
bool canOK=false,sensorsOK=false,stopLatched=true,hasStatus=false,slaveArmed=false,slaveReady=false;
uint16_t token=0;uint8_t reason=0,canError=0,hbSeq=0,moveSeq=0;
uint32_t bootAt=0,sampleAt=0,statusAt=0,hbAt=0,stopAt=0,moveAt=0,fragmentAt=0,snapshotAt=0,anglesAt=0;
uint8_t packet[WIRE_CAP],packetLen=0,packetOffset=0,packetIndex=0;
uint8_t anglesSeq=0;bool anglesPending=false,hasAngles=false;
int slaveAngles[8]={},pendingAngles[8]={};char lastCommand[TEXT_CAP]="";

bool allHealthy(){for(unsigned i=0;i<7;i++)if(samples[i].result!=AS5600_OK)return false;return true;}
void latchStop(){
    startup_gate_cancel(&startup);bootHome=false;homeTiming=false;
    stopLatched=true;packetLen=0;packetOffset=0;canbus.abortMotion();
    if(control.mode==MASTER_RUN)control.mode=MASTER_FAULT;
}
void serialCommands(){
    for(uint8_t n=0;n<32 && Serial.available();n++){
        char c=(char)Serial.read();
        if(c=='!'){latchStop();webPrepare.store(false);serialLength=0;serialOverflow=false;Serial.println("[STOP] Latched");continue;}
        if(c=='\r' || c=='\n'){
            serialCommand[serialLength]=0;
            if(!serialOverflow && serialLength){
                if(!strcmp(serialCommand,"STOP")){latchStop();webPrepare.store(false);Serial.println("[STOP] Latched");}
                else if(!strcmp(serialCommand,"START"))webPrepare.store(true);
                else Serial.println("[CMD] START / STOP + Enter, or !");
            }
            serialLength=0;serialOverflow=false;
        }else if(serialLength<sizeof(serialCommand)-1 && !serialOverflow)serialCommand[serialLength++]=c;
        else serialOverflow=true;
    }
}
bool readyToStart(uint32_t now){
    return canOK && !canError && hasStatus && slaveReady && !slaveArmed
        && (uint32_t)(now-statusAt)<300 && allHealthy() && control.count==ZERO_SAMPLES
        && (uint32_t)(now-control.last_sample)<100;
}
bool startMotion(uint32_t now,bool automatic){
    if(!stopLatched || !readyToStart(now))return false;
    if(control.mode!=MASTER_RUN && !master_rearm(&control,samples,now))return false;
    stopLatched=false;packetLen=0;bootHome=automatic;homeTiming=false;startAt=now;
    Serial.println(automatic?"[AUTO] HOME 3s after slave armed, then encoder tracking; STOP or ! cancels":"[START] Encoder tracking enabled");
    return true;
}
void publish(uint32_t now){
    Snapshot s={};s.sampledAt=control.last_sample;s.statusAt=statusAt;s.anglesAt=anglesAt;
    s.hasStatus=hasStatus;s.hasAngles=hasAngles;s.stop=stopLatched;s.armed=slaveArmed;
    s.autoPending=startup.pending;s.home=bootHome;
    s.calibrated=control.count==ZERO_SAMPLES;s.mode=(uint8_t)control.mode;s.slaveReady=slaveReady;
    s.zeroCount=(uint8_t)control.count;s.canError=canError;s.reason=reason;
    for(unsigned i=0;i<7;i++){s.valid[i]=(uint8_t)samples[i].result;s.raw[i]=samples[i].raw;}
    for(unsigned i=0;i<8;i++){s.target[i]=bootHome?0:control.pose[i];s.slave[i]=slaveAngles[i];}
    memcpy(s.command,lastCommand,sizeof(s.command));
    portENTER_CRITICAL(&snapshotMux);snapshot=s;portEXIT_CRITICAL(&snapshotMux);
    snapshotAt=now;
}
void wsEvent(uint8_t id,WStype_t type,uint8_t *payload,size_t len){
    if(type!=WStype_TEXT)return;
    if(len==4 && !memcmp(payload,"STOP",4)){
        webStop.store(true);webPrepare.store(false);
        websocket.sendTXT(id,"{\"type\":\"action\",\"message\":\"Yêu cầu dừng đã tới master; chờ xác nhận slave.\"}");
    }else if(len==7 && !memcmp(payload,"PREPARE",7))webPrepare.store(true);
}
void networkTask(void*){
    while(!startRobotAP()){
        webStop.store(true);
        Serial.println("[WIFI] Retry in 3 seconds; motion stays locked");
        vTaskDelay(pdMS_TO_TICKS(3000));
    }
    http.on("/",HTTP_GET,[]{http.send_P(200,"text/html; charset=utf-8",WEB_PAGE);});
    http.begin();websocket.begin();websocket.onEvent(wsEvent);
    websocket.enableHeartbeat(2000,1000,2);
    Serial.println("[WEB] HTTP=80 WebSocket=81 ready");
    apReady.store(true);
    uint32_t last=0;
    for(;;){
        http.handleClient();websocket.loop();uint32_t now=millis();
        int result=prepareResult.exchange(0);
        if(result)websocket.broadcastTXT(result==1?
          "{\"type\":\"action\",\"message\":\"Master đang gửi góc. Slave tự chạy khi nhận đủ lệnh CAN hợp lệ, không cần nút ARM.\"}":
          "{\"type\":\"action\",\"message\":\"Chưa cho phép: kiểm tra zero, cảm biến và CAN.\"}");
        if((uint32_t)(now-last)>=200){
            last=now;Snapshot s;
            portENTER_CRITICAL(&snapshotMux);s=snapshot;portEXIT_CRITICAL(&snapshotMux);
            String json;json.reserve(1000);
            bool fresh=s.hasStatus && (uint32_t)(now-s.statusAt)<=CONTROL_TIMEOUT_MS;
            json="{\"type\":\"state\",\"mode\":\"";json+=s.mode==MASTER_ZERO?"ZERO":s.mode==MASTER_RUN?"RUN":"FAULT";
            json+="\",\"sensorState\":";json+=s.mode;json+=",\"masterStop\":";json+=s.stop?"true":"false";
            json+=",\"slaveFresh\":";json+=fresh?"true":"false";
            json+=",\"anglesFresh\":";json+=(s.hasAngles&&(uint32_t)(now-s.anglesAt)<500)?"true":"false";
            json+=",\"sensorFresh\":";json+=(s.sampledAt && (uint32_t)(now-s.sampledAt)<=100)?"true":"false";
            json+=",\"armed\":";json+=s.armed?"true":"false";
            json+=",\"slaveReady\":";json+=s.slaveReady?"true":"false";
            json+=",\"calibrated\":";json+=s.calibrated?"true":"false";
            json+=",\"autoPending\":";json+=s.autoPending?"true":"false";
            json+=",\"homeHold\":";json+=s.home?"true":"false";
            json+=",\"reason\":";json+=s.reason;json+=",\"zeroCount\":";json+=s.zeroCount;
            json+=",\"canError\":";json+=s.canError;
            json+=",\"raw\":[";for(unsigned i=0;i<7;i++){if(i)json+=',';json+=s.raw[i];}json+=']';
            json+=",\"valid\":[";for(unsigned i=0;i<7;i++){if(i)json+=',';json+=s.valid[i];}json+=']';
            json+=",\"target\":[";for(unsigned i=0;i<8;i++){if(i)json+=',';json+=s.target[i];}json+=']';
            json+=",\"slave\":[";for(unsigned i=0;i<8;i++){if(i)json+=',';json+=s.slave[i];}json+=']';
            json+=",\"command\":\"";for(size_t i=0;s.command[i] && i<TEXT_CAP;i++)if(s.command[i]!='\n')json+=s.command[i];json+="\"}";
            websocket.broadcastTXT(json);
        }
        vTaskDelay(pdMS_TO_TICKS(2));
    }
}
void setup(){
    Serial.begin(115200,SERIAL_8N1,UART_RX_PIN,UART_TX_PIN);
    Serial.println("\r\n[BOOT] MASTER101 setup entered");
    Serial.printf("[BOOT] SDK=%s resetReason=%d heap=%lu PSRAM=%lu\r\n",
        ESP.getSdkVersion(),(int)esp_reset_reason(),(unsigned long)ESP.getFreeHeap(),(unsigned long)ESP.getPsramSize());
    master_init(&control);
    startup_gate_init(&startup,AUTO_START_ON_BOOT!=0);
    for(unsigned i=0;i<7;i++)samples[i].result=AS5600_I2C_ERROR;
    publish(millis());
    Serial.println("[BOOT] Creating network task before CAN/encoders");
    if(xTaskCreatePinnedToCore(networkTask,"robot-web",8192,nullptr,1,nullptr,0)!=pdPASS){
        Serial.println("[BOOT] ERROR: network task allocation failed");webStop.store(true);
    }
    uint32_t wifiWait=millis();
    while(!apReady.load() && (uint32_t)(millis()-wifiWait)<5000U)delay(10);
    Serial.printf("[BOOT] WiFi ready=%u; initializing SPI/MCP2515\r\n",(unsigned)apReady.load());
    SPI.begin(CAN_SCK_PIN,CAN_MISO_PIN,CAN_MOSI_PIN,CAN_CS_PIN);
    canOK=canbus.begin();
    Serial.printf("[CAN] init=%s\r\n",canOK?"OK":"FAILED");
    Serial.println("[ENC] Initializing SDA GPIO20,21,47,48,45,0,35; check GPIO35 memory conflict");
    parallel_i2c_io_t io;sensorsOK=platform_esp32_init(&io)&&parallel_i2c_init(&bus,&io,7,10,1000);
    bootAt=millis();publish(bootAt);
    Serial.printf("[ENC] init=%s\r\n",sensorsOK?"OK":"FAILED");
    if(!canOK || !sensorsOK)latchStop();
    Serial.println("MASTER101: CAN 125k / MCP8MHz. WiFi Robot6DOF-101, pass robot101can, http://192.168.4.1");
    Serial.printf("AUTO boot=%u: giu master o HOME; zero 50/50 + slave OK 3s -> HOME slave 3s -> chay. STOP web/Serial hoac !.\r\n",AUTO_START_ON_BOOT);
}
void loop(){
    uint32_t now=millis();
    static uint32_t diagnosticAt=0;
    if((uint32_t)(now-diagnosticAt)>=5000U){
        diagnosticAt=now;
        Serial.printf("[RUN] uptime=%lu AP=%u CANinit=%u CANerr=0x%02X encInit=%u state=%u zero=%u/50 locked=%u\r\n",
            (unsigned long)now,(unsigned)apReady.load(),(unsigned)canOK,(unsigned)canError,
            (unsigned)sensorsOK,(unsigned)control.mode,control.count,(unsigned)stopLatched);
    }
    if(webStop.exchange(false)){latchStop();webPrepare.store(false);}
    serialCommands();
    if(canOK){canError=canbus.errors();if(canError){latchStop();canbus.clearOverflow();}}
    if(hasStatus && (uint32_t)(now-statusAt)>CONTROL_TIMEOUT_MS)latchStop();
    master_watchdog(&control,now);
    if(control.mode==MASTER_FAULT && !stopLatched)latchStop();
    if(sensorsOK && (uint32_t)(now-bootAt)>=BOOT_SETTLE_MS && (uint32_t)(now-sampleAt)>=SAMPLE_MS){
        sampleAt=now;as5600_read_all(&bus,samples);master_sample(&control,samples,millis());
        if(control.mode==MASTER_FAULT)latchStop();
    }
    can_frame f;
    for(unsigned k=0;canOK && k<12 && canbus.receive(f);k++){
        if(f.can_id & (CAN_EFF_FLAG|CAN_RTR_FLAG|CAN_ERR_FLAG))continue;
        if(f.can_id==CAN_STATUS && f.can_dlc==8 && f.data[0]==PROTOCOL_VERSION){
            uint16_t incoming=(uint16_t)f.data[1]|((uint16_t)f.data[2]<<8);
            bool changed=hasStatus && incoming!=token;
            if(changed || (slaveArmed && !f.data[3])){latchStop();hasAngles=false;anglesPending=false;}
            if(!hasStatus || changed){token=incoming;packetLen=0;moveSeq=0;hbSeq=0;}
            hasStatus=true;statusAt=now;slaveArmed=f.data[3]!=0;reason=f.data[4];
            slaveReady=f.data[7]==1 && f.data[6]==0;
            if(!slaveReady)latchStop();
        }else if((f.can_id==CAN_ANGLES_A || f.can_id==CAN_ANGLES_B) && f.can_dlc==8
                 && hasStatus && ((uint16_t)f.data[6]|((uint16_t)f.data[7]<<8))==token){
            if(f.can_id==CAN_ANGLES_A && f.data[1]==0){anglesSeq=f.data[0];anglesPending=true;for(unsigned i=0;i<4;i++)pendingAngles[i]=(int8_t)f.data[2+i];}
            else if(f.can_id==CAN_ANGLES_B && f.data[1]==1 && anglesPending && f.data[0]==anglesSeq){
                for(unsigned i=0;i<4;i++)pendingAngles[i+4]=(int8_t)f.data[2+i];
                memcpy(slaveAngles,pendingAngles,sizeof(slaveAngles));anglesAt=now;hasAngles=true;anglesPending=false;
            }
        }
    }
    now=millis();
    if(webPrepare.exchange(false)){
        startup_gate_cancel(&startup);
        bool started=startMotion(now,false);prepareResult.store(started?1:2);
        if(!started)Serial.println("[START DENIED] Need calibrated healthy sensors and fresh locked slave, PWM/CAN OK");
    }
    if(startup_gate_tick(&startup,apReady.load() && stopLatched && readyToStart(now),now,AUTO_START_WAIT_MS))
        (void)startMotion(now,true);
    if(!stopLatched && !slaveArmed && (uint32_t)(now-startAt)>1000U)latchStop();
    if(bootHome && slaveArmed){
        if(!homeTiming){homeTiming=true;homeAt=now;}
        if((uint32_t)(now-homeAt)>=BOOT_HOME_HOLD_MS){bootHome=false;Serial.println("[HOME] Hold finished; encoder tracking");}
    }
    // Cancel a stalled fragmented pose; never release a stale packet later.
    if(!stopLatched && packetLen && (uint32_t)(now-moveAt)>100U)latchStop();
    now=millis();
    if(stopLatched){
        if(canOK && (uint32_t)(now-stopAt)>=50){uint8_t d[2]={0xE5,0x7A};if(canbus.send(CAN_STOP,d,2,true))stopAt=now;}
    }else if(canOK && hasStatus && control.mode==MASTER_RUN && (uint32_t)(now-statusAt)<500){
        if((uint32_t)(now-hbAt)>=100){uint8_t d[4]={PROTOCOL_VERSION,(uint8_t)token,(uint8_t)(token>>8),hbSeq};if(canbus.send(CAN_HEARTBEAT,d,4)){hbAt=now;hbSeq++;}}
        else{
            if(!packetLen && (uint32_t)(now-moveAt)>=100){
                pose_t p;for(unsigned i=0;i<8;i++)p.angle[i]=bootHome?0:control.pose[i];p.delay_ms=STEP_DELAY_MS;
                packetLen=(uint8_t)pose_packet(&p,packet);packetOffset=0;packetIndex=0;moveSeq++;moveAt=now;
                pose_text(&p,lastCommand,sizeof(lastCommand));
            }
            if(packetLen && (uint32_t)(now-fragmentAt)>=3){
                uint8_t count=min((uint8_t)4,(uint8_t)(packetLen-packetOffset));
                bool end=packetOffset+count==packetLen;
                uint8_t d[8]={(uint8_t)token,(uint8_t)(token>>8),moveSeq,(uint8_t)(packetIndex|(end?0x80:0))};
                memcpy(d+4,packet+packetOffset,count);
                if(canbus.send(CAN_MOVE,d,count+4)){fragmentAt=now;packetOffset+=count;packetIndex++;if(end)packetLen=0;}
            }
        }
    }
    if((uint32_t)(now-snapshotAt)>=100)publish(now);
    delay(1);
}
