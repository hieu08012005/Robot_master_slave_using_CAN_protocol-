#ifndef CAN_IO_H
#define CAN_IO_H
#include <Arduino.h>
#include <SPI.h>
#include <mcp2515.h>
/* One-shot avoids a stored MOVE being retransmitted after cable reconnect.
 * Only TXB0 is used for normal frames; TXB2 is reserved for STOP. */
class RobotCAN {
    uint8_t cs;
    MCP2515 chip;
    void modify(uint8_t reg,uint8_t mask,uint8_t value) {
        SPI.beginTransaction(SPISettings(1000000,MSBFIRST,SPI_MODE0));
        digitalWrite(cs,LOW);SPI.transfer(0x05);SPI.transfer(reg);SPI.transfer(mask);SPI.transfer(value);
        digitalWrite(cs,HIGH);SPI.endTransaction();
    }
public:
    explicit RobotCAN(uint8_t pin):cs(pin),chip(pin,1000000,&SPI){}
    bool begin(){
        pinMode(cs,OUTPUT);digitalWrite(cs,HIGH);
        if(chip.reset()!=MCP2515::ERROR_OK || chip.setBitrate(CAN_125KBPS,MCP_8MHZ)!=MCP2515::ERROR_OK)return false;
        return chip.setNormalOneShotMode()==MCP2515::ERROR_OK;
    }
    bool receive(can_frame &f){return chip.readMessage(&f)==MCP2515::ERROR_OK;}
    bool send(uint16_t id,const uint8_t *d,uint8_t n,bool urgent=false){
        if(n>8)return false;
        uint8_t status=chip.getStatus();
        if(status & (urgent?0x40:0x04))return false;
        can_frame f={};f.can_id=id;f.can_dlc=n;memcpy(f.data,d,n);
        return chip.sendMessage(urgent?MCP2515::TXB2:MCP2515::TXB0,&f)==MCP2515::ERROR_OK;
    }
    void abortMotion(){modify(0x30,0x08,0);}
    uint8_t errors(){return chip.getErrorFlags();}
    void clearOverflow(){chip.clearRXnOVRFlags();}
};
#endif
