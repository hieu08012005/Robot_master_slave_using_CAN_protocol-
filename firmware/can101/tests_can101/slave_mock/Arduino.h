#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <vector>
#include <deque>
#include <string>
#include <sstream>
#define F(value) value
#define HEX 16
#define LOW 0
#define HIGH 1
#define OUTPUT 1
#define INPUT_PULLUP 2
extern uint32_t mockTime;
extern uint8_t MCUSR;
extern int mockOE;
inline uint32_t millis(){return mockTime;}
inline void pinMode(int,int){}
#define A3 17
#define A4 18
#define A5 19
inline int mockPins[20]={};
inline void digitalWrite(int pin,int value){mockPins[pin]=value;if(pin==5)mockOE=value;}
inline int digitalRead(int pin){return mockPins[pin];}
template<class T> T constrain(T value,T low,T high){return value<low?low:value>high?high:value;}
struct FakeSerial {
    std::string text;
    std::deque<char> rx;
    int available(){return (int)rx.size();}
    int read(){char c=rx.front();rx.pop_front();return c;}
    size_t write(const uint8_t *p,size_t n){text.append((const char*)p,n);return n;}
    int txFree=63;
    void begin(unsigned){}
    int availableForWrite(){return txFree;}
    template<class T> void print(T value){std::ostringstream s;s<<+value;text+=s.str();}
    void print(const char *value){text+=value;}
    void print(char value){text+=value;}
    void print(unsigned value,int){char s[12];snprintf(s,sizeof(s),"%X",value);text+=s;}
    template<class T> void println(T value){print(value);text+='\n';}
    void println(){text+='\n';}
};
extern FakeSerial Serial;
#define CAN_IO_H
#define CAN_EFF_FLAG 0x80000000U
#define CAN_RTR_FLAG 0x40000000U
#define CAN_ERR_FLAG 0x20000000U
struct can_frame {uint32_t can_id;uint8_t can_dlc,data[8];};
class RobotCAN {
public:
    enum InitStage {INIT_NOT_STARTED,INIT_RESET,INIT_BITRATE,INIT_NORMAL,INIT_ONE_SHOT,INIT_OK};
    struct Diagnostic {uint8_t stage,libraryError,control,status,cnf1,cnf2,cnf3,errorFlags,txErrors,rxErrors;};
    std::deque<can_frame> rx;
    std::vector<can_frame> tx;
    uint8_t error=0;
    explicit RobotCAN(int){}
    bool begin(){return true;}
    Diagnostic diagnostic(){return {};}
    void abortMotion(){}
    uint8_t errors(){return error;}
    void clearOverflow(){error=0;}
    bool receive(can_frame &f){if(rx.empty())return false;f=rx.front();rx.pop_front();return true;}
    bool send(uint16_t id,const uint8_t *data,uint8_t length,bool=false){
        can_frame f={};f.can_id=id;f.can_dlc=length;memcpy(f.data,data,length);tx.push_back(f);return true;
    }
};
