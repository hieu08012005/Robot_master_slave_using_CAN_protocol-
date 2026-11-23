#ifndef MCP2515_TUTORIAL_BOARD_H
#define MCP2515_TUTORIAL_BOARD_H
#include <SPI.h>
#include "test_config.h"

inline void beginBoard(){
#if defined(CONFIG_IDF_TARGET_ESP32S3)
    Serial.begin(115200,SERIAL_8N1,44,43); // HardwareSerial: RX before TX.
    SPI.begin(CAN_SCK_PIN,CAN_MISO_PIN,CAN_MOSI_PIN,CAN_CS_PIN);
#else
    Serial.begin(115200);
    SPI.begin();
#endif
    delay(300);
    Serial.print(F("[PINS] CS="));Serial.print(CAN_CS_PIN);
    Serial.print(F(" SCK="));Serial.print(CAN_SCK_PIN);
    Serial.print(F(" MOSI="));Serial.print(CAN_MOSI_PIN);
    Serial.print(F(" MISO="));Serial.println(CAN_MISO_PIN);
}
inline bool beginCAN(MCP2515 &chip){
    MCP2515::ERROR result=chip.reset();
    Serial.print(F("[INIT] reset="));Serial.println((int)result);
    if(result!=MCP2515::ERROR_OK)return false;
    result=chip.setBitrate(CAN_BITRATE,CAN_OSCILLATOR);
    Serial.print(F("[INIT] setBitrate="));Serial.println((int)result);
    if(result!=MCP2515::ERROR_OK)return false;
    result=chip.setNormalMode(); // Tutorial uses normal mode (automatic CAN retries).
    Serial.print(F("[INIT] setNormalMode="));Serial.println((int)result);
    bool ready=result==MCP2515::ERROR_OK;
    Serial.println(ready?F("[CAN] init=OK - normal mode"):
                         F("[CAN] init=FAILED - check SPI/module/power"));
    return ready;
}
inline void printHealth(MCP2515 &chip){
    Serial.print(F("[CAN] EFLG=0x"));Serial.print(chip.getErrorFlags(),HEX);
    Serial.print(F(" TEC="));Serial.print(chip.errorCountTX());
    Serial.print(F(" REC="));Serial.println(chip.errorCountRX());
}
inline bool isDataFrame(const can_frame &frame){
    return frame.can_id==DATA_ID && frame.can_dlc==2;
}
inline bool isReplyFrame(const can_frame &frame){
    return frame.can_id==REPLY_ID && frame.can_dlc==0;
}
#endif
