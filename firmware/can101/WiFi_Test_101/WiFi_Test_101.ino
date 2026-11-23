#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include "wifi_start.h"
#include "esp_system.h"
#if !defined(CONFIG_IDF_TARGET_ESP32S3) || ARDUINO_USB_CDC_ON_BOOT
#error "Select ESP32S3 Dev Module; USB CDC On Boot Disabled; use USB-UART"
#endif
WebServer server(80);
void setup(){
    Serial.begin(115200,SERIAL_8N1,44,43); // RX=44, TX=43.
    Serial.println("\r\n[BOOT] WIFI_TEST101 setup entered (no encoder, no CAN)");
    Serial.printf("[BOOT] SDK=%s resetReason=%d heap=%lu\r\n",ESP.getSdkVersion(),(int)esp_reset_reason(),(unsigned long)ESP.getFreeHeap());
    while(!startRobotAP())delay(3000);
    server.on("/",[]{server.send(200,"text/plain; charset=utf-8","Wi-Fi ESP32-S3 OK. Ban test khong dieu khien robot.");});
    server.begin();
}
void loop(){
    server.handleClient();
    static uint32_t last=0;
    if((uint32_t)(millis()-last)>=5000){last=millis();Serial.printf("[WIFI] alive clients=%u heap=%lu\r\n",(unsigned)WiFi.softAPgetStationNum(),(unsigned long)ESP.getFreeHeap());}
    delay(2);
}
