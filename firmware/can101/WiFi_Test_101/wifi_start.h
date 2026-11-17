#ifndef ROBOT_WIFI_START_H
#define ROBOT_WIFI_START_H
#include <Arduino.h>
#include <WiFi.h>
#include "network_config.h"
/* Call only from the network task (or standalone diagnostic setup). */
inline bool startRobotAP(){
    Serial.println("[WIFI] Starting visible AP on channel 1...");
    WiFi.persistent(false);
    if(!WiFi.mode(WIFI_AP)){Serial.println("[WIFI] ERROR: WiFi.mode(WIFI_AP) failed");return false;}
    IPAddress ip(192,168,4,1),mask(255,255,255,0);
    if(!WiFi.softAPConfig(ip,ip,mask)){Serial.println("[WIFI] ERROR: softAPConfig failed");return false;}
    if(!WiFi.softAP(WIFI_AP_NAME,WIFI_AP_PASSWORD,1,0,4)){
        Serial.printf("[WIFI] ERROR: softAP failed; free heap=%lu\r\n",(unsigned long)ESP.getFreeHeap());return false;
    }
    Serial.printf("[WIFI] AP_OK SSID=%s IP=%s channel=1 hidden=0\r\n",
        WIFI_AP_NAME,WiFi.softAPIP().toString().c_str());
    return true;
}
#endif
