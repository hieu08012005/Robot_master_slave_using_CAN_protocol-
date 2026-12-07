#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include <string>
#include <deque>
#include <vector>
#include <cstdarg>
#define CONFIG_IDF_TARGET_ESP32S3 1
#define ARDUINO_USB_CDC_ON_BOOT 0
#define SERIAL_8N1 0
#define LOW 0
#define HIGH 1
#define INPUT_PULLUP 2
#define OUTPUT 1
inline int mockPins[8]={LOW,LOW,LOW,LOW,HIGH,LOW,LOW,LOW};
inline int digitalRead(int pin){return mockPins[pin];}
inline void digitalWrite(int pin,int value){mockPins[pin]=value;}
inline void pinMode(int,int){}
extern uint32_t mockTime;
inline uint32_t millis(){return mockTime;}
inline void delay(unsigned ms){mockTime+=ms;}
class String {
    std::string s;
public:
    String& operator=(const char *x){s=x;return *this;}
    String& operator+=(const char *x){s+=x;return *this;}
    String& operator+=(char *x){s+=x;return *this;}
    String& operator+=(char x){s+=x;return *this;}
    template<class T> String& operator+=(T x){s+=std::to_string(x);return *this;}
    void reserve(size_t n){s.reserve(n);}size_t length()const{return s.size();}
    char operator[](size_t i)const{return s[i];}const char *c_str()const{return s.c_str();}
};
struct FakeSerial {
    std::deque<char> rx;std::vector<std::string> lines;
    size_t txCapacity=0;int txFree=2048;
    size_t setTxBufferSize(size_t n){txCapacity=n;return n;}
    int availableForWrite(){return txFree;}
    void begin(unsigned,int,int,int){} int available(){return (int)rx.size();}
    int read(){char x=rx.front();rx.pop_front();return x;}
    void println(const char *s){lines.push_back(s);}
    void printf(const char *fmt,...){char b[2000];va_list args;va_start(args,fmt);vsnprintf(b,sizeof(b),fmt,args);va_end(args);lines.push_back(b);}
    void feed(const std::string &s){for(char c:s)rx.push_back(c);}
};
extern FakeSerial Serial;
// Suppress hardware wrapper only; the rest of the actual .ino is compiled.
#define CAN_IO_H
#define CAN_EFF_FLAG 0x80000000U
#define CAN_RTR_FLAG 0x40000000U
#define CAN_ERR_FLAG 0x20000000U
struct can_frame{uint32_t can_id;uint8_t can_dlc,data[8];};
class RobotCAN {
public:
    std::deque<can_frame> rx;std::vector<can_frame> tx;uint8_t error=0;
    explicit RobotCAN(int){} bool begin(){return true;}
    void abortMotion(){}uint8_t errors(){return error;}void clearOverflow(){}
    bool receive(can_frame &f){if(rx.empty())return false;f=rx.front();rx.pop_front();return true;}
    bool send(uint16_t id,const uint8_t *d,uint8_t n,bool=false){can_frame f={};f.can_id=id;f.can_dlc=n;memcpy(f.data,d,n);tx.push_back(f);return true;}
};
