#include <Arduino.h>
#include "esp_system.h"
#if !defined(CONFIG_IDF_TARGET_ESP32S3) || ARDUINO_USB_CDC_ON_BOOT
#error "Select ESP32S3 Dev Module with USB CDC On Boot Disabled; use USB-UART"
#endif

uint32_t printedAt=0;
char line[32];uint8_t length=0;bool overflow=false;

void setup(){
    Serial.begin(115200,SERIAL_8N1,44,43); // API order: RX, TX.
    delay(300);
    Serial.println("\r\n[BOOT] SERIAL_BOOT_TEST - UART0 RX44 TX43");
    Serial.printf("[BOOT] resetReason=%d SDK=%s\r\n",(int)esp_reset_reason(),ESP.getSdkVersion());
    Serial.println("Type START + Enter; this sketch only echoes text and never controls motors.");
}
void loop(){
    uint32_t now=millis();
    if((uint32_t)(now-printedAt)>=1000U){
        printedAt=now;Serial.printf("[ALIVE] t=%lu ms\r\n",(unsigned long)now);
    }
    for(uint8_t n=0;n<32 && Serial.available();n++){
        char ch=(char)Serial.read();
        if(ch=='\r' || ch=='\n'){
            if(overflow)Serial.println("[RX] Line too long; ignored");
            else if(length){line[length]=0;Serial.print("[RX] ");Serial.println(line);}
            length=0;overflow=false;
        }else if(!overflow){
            if(length<sizeof(line)-1)line[length++]=ch;
            else overflow=true;
        }
    }
    delay(1);
}
