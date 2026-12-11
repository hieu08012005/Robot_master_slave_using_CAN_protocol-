#include <Arduino.h>
#include <SPI.h>
#include "test_config.h"
#include "can_test.h"

bool canReady=false;
uint32_t sequence=0,attempts=0,acked=0,failed=0;
uint32_t initAt=0,sendAt=0,diagnosticAt=0;

void initializeCAN(){
    Serial.println(F("[INIT] MCP2515 8MHz / CAN 125000 / SPI 1MHz / one-shot"));
    canReady=test_can_begin();initAt=millis();
    Serial.println(canReady?F("[CAN] init=OK; transmitting every 100ms"):
                           F("[CAN] init=FAILED; retry in 2 seconds"));
    if(!canReady)test_print_registers(test_can_registers());
}
void setup(){
#if defined(CONFIG_IDF_TARGET_ESP32S3)
    Serial.begin(115200,SERIAL_8N1,44,43); // RX=44, TX=43, in this order.
#else
    Serial.begin(115200);
#endif
    delay(300);
    Serial.println(F("\r\n[BOOT] CAN_TEST101 - external CAN transmission, no WiFi/encoders/servo"));
    Serial.print(F("[PINS] CS="));Serial.print(TEST_CS_PIN);
    Serial.print(F(" MOSI="));Serial.print(TEST_MOSI_PIN);
    Serial.print(F(" MISO="));Serial.print(TEST_MISO_PIN);
    Serial.print(F(" SCK="));Serial.println(TEST_SCK_PIN);
#if defined(CONFIG_IDF_TARGET_ESP32S3)
    SPI.begin(TEST_SCK_PIN,TEST_MISO_PIN,TEST_MOSI_PIN,TEST_CS_PIN);
#else
    SPI.begin();
#endif
    initializeCAN();
}
void loop(){
    uint32_t now=millis();
    if(!canReady){
        if((uint32_t)(now-initAt)>=TEST_RETRY_MS)initializeCAN();
        delay(1);return;
    }
    TestTxResult result=test_can_poll(now);
    switch(result){
    case TEST_TX_ACKED:acked++;Serial.println(F("[TX RESULT] ACKED - another CAN node acknowledged"));break;
    case TEST_TX_ERROR:failed++;Serial.println(F("[TX RESULT] ERROR - check ACK/node2/bitrate/wiring"));break;
    case TEST_TX_ARBITRATION_LOST:failed++;Serial.println(F("[TX RESULT] ARBITRATION_LOST - next periodic attempt will follow"));break;
    case TEST_TX_ABORTED:failed++;Serial.println(F("[TX RESULT] ABORTED"));break;
    case TEST_TX_TIMEOUT:failed++;Serial.println(F("[TX RESULT] TIMEOUT - TXREQ cleared"));break;
    case TEST_TX_UNCONFIRMED:failed++;Serial.println(F("[TX RESULT] UNCONFIRMED - no successful TX flag"));break;
    default:break;
    }
    can_frame frame;
    for(uint8_t i=0;i<4 && test_can_receive(frame);i++)test_print_frame(F("[RX]"),frame);
    if((uint32_t)(now-sendAt)>=TEST_SEND_MS){
        sendAt=now;
        uint16_t id=TEST_FIRST_ID+(sequence%3);
        if(test_can_send(id,sequence,now)){sequence++;attempts++;}
        else Serial.println(F("[TX] BUSY; skipping this slot"));
    }
    if((uint32_t)(now-diagnosticAt)>=TEST_DIAGNOSTIC_MS){
        diagnosticAt=now;
        TestRegisters r=test_can_registers();test_print_registers(r);
        Serial.print(F("[COUNT] attempts="));Serial.print(attempts);
        Serial.print(F(" acked="));Serial.print(acked);
        Serial.print(F(" failed="));Serial.println(failed);
        if(r.eflg&0x20){
            Serial.println(F("[CAN] BUS-OFF; reinitialize in 2 seconds"));
            canReady=false;initAt=now;
        }
    }
    delay(1);
}
