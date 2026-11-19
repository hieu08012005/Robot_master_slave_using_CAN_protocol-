// Receive the tutorial's ID036/two-byte payload and return ID037/DLC0.
#include "test_config.h"
#include "can_board.h"

MCP2515 canbus(CAN_CS_PIN,CAN_SPI_HZ,&SPI);
bool ready=false;
uint32_t initAt=0,healthAt=0;

void setup(){
    beginBoard();
    Serial.println(F("\r\n[BOOT] TUTORIAL_CAN_RX - Serial Monitor only"));
    Serial.println(F("[SETTINGS] CAN 500000 bit/s, MCP 8MHz, NORMAL; ID036 -> reply037"));
    ready=beginCAN(canbus);initAt=millis();
}
void loop(){
    uint32_t now=millis();
    if(!ready){
        if((uint32_t)(now-initAt)>=INIT_RETRY_MS){ready=beginCAN(canbus);initAt=millis();}
        delay(1);return;
    }
    for(uint8_t count=0;count<8;count++){
        can_frame received={};
        if(canbus.readMessage(&received)!=MCP2515::ERROR_OK)break;
        if(!isDataFrame(received))continue;
        uint16_t value=((uint16_t)received.data[0]<<8)|received.data[1];
        Serial.print(F("[RX] ID=0x036 DLC=2 counter="));Serial.println(value);
        can_frame reply={};reply.can_id=REPLY_ID;reply.can_dlc=0;
        MCP2515::ERROR result=canbus.sendMessage(&reply);
        if(result==MCP2515::ERROR_OK)Serial.println(F("[APP ACK] Submitted ID=0x037 DLC=0"));
        else{Serial.print(F("[APP ACK] Driver error="));Serial.println((int)result);}
    }
    if((uint32_t)(now-healthAt)>=1000UL){healthAt=now;printHealth(canbus);}
    delay(1);
}
