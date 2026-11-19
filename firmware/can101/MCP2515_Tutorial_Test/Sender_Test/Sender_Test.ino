// Independent MCP2515 test following the linked tutorial's CAN settings.
// Uses a synthetic counter instead of a DS18B20 temperature measurement.
#include "test_config.h"
#include "can_board.h"

MCP2515 canbus(CAN_CS_PIN,CAN_SPI_HZ,&SPI);
bool ready=false;
uint32_t initAt=0;
uint16_t testCounter=0;

bool waitForReply(){
    uint32_t startedAt=millis();
    while((uint32_t)(millis()-startedAt)<REPLY_TIMEOUT_MS){
        can_frame received={};
        if(canbus.readMessage(&received)==MCP2515::ERROR_OK && isReplyFrame(received))return true;
        delay(1);
    }
    return false;
}
void setup(){
    beginBoard();
    Serial.println(F("\r\n[BOOT] TUTORIAL_CAN_TX - simulated data, Serial 115200"));
    Serial.println(F("[SETTINGS] CAN 500000 bit/s, MCP 8MHz, NORMAL; ID036 -> reply037"));
    ready=beginCAN(canbus);initAt=millis();
}
void loop(){
    if(!ready){
        if((uint32_t)(millis()-initAt)>=INIT_RETRY_MS){
            ready=beginCAN(canbus);initAt=millis();
        }
        delay(1);return;
    }
    // Keep this payload unchanged across retries. Read into a separate frame.
    can_frame outgoing={};outgoing.can_id=DATA_ID;outgoing.can_dlc=2;
    outgoing.data[0]=(uint8_t)(testCounter>>8);
    outgoing.data[1]=(uint8_t)testCounter;
    bool replied=false;
    for(uint8_t attempt=1;attempt<=MAX_ATTEMPTS;attempt++){
        Serial.print(F("[TX] ID=0x036 DLC=2 counter="));Serial.print(testCounter);
        Serial.print(F(" attempt="));Serial.println(attempt);
        MCP2515::ERROR result=canbus.sendMessage(&outgoing);
        if(result!=MCP2515::ERROR_OK){
            Serial.print(F("[TX] Driver error="));Serial.println((int)result);
            printHealth(canbus);delay(50);continue;
        }
        Serial.println(F("[TX] Submitted to MCP2515; waiting for application reply 0x037"));
        if(waitForReply()){
            Serial.println(F("[APP ACK] Received ID=0x037 DLC=0 from receiver"));
            replied=true;break;
        }
        Serial.println(F("[APP ACK] Timeout 500ms"));
    }
    if(!replied)Serial.println(F("[TEST] No application reply after up to 3 attempts"));
    printHealth(canbus);
    testCounter++; // Wraps naturally from 65535 to 0.
    delay(CYCLE_PAUSE_MS);
}
