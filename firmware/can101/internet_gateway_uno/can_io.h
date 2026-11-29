#ifndef CAN_IO_H
#define CAN_IO_H
#include <Arduino.h>
#include <SPI.h>
#include <mcp2515.h>
/* One-shot avoids a stored MOVE being retransmitted after cable reconnect.
 * Only TXB0 is used for normal frames; TXB2 is reserved for STOP. */
class RobotCAN {
public:
    enum InitStage : uint8_t { INIT_NOT_STARTED,INIT_RESET,INIT_BITRATE,INIT_NORMAL,INIT_ONE_SHOT,INIT_OK };
    struct Diagnostic {
        InitStage stage;
        uint8_t libraryError,control,status,cnf1,cnf2,cnf3,errorFlags,txErrors,rxErrors;
    };
private:
    uint8_t cs;
    MCP2515 chip;
    InitStage initStage=INIT_NOT_STARTED;
    uint8_t initError=MCP2515::ERROR_OK;
    bool rx1Pending=false;
    uint8_t read(uint8_t reg) {
        SPI.beginTransaction(SPISettings(1000000,MSBFIRST,SPI_MODE0));
        digitalWrite(cs,LOW);SPI.transfer(0x03);SPI.transfer(reg);
        uint8_t value=SPI.transfer(0);
        digitalWrite(cs,HIGH);SPI.endTransaction();return value;
    }
    void modify(uint8_t reg,uint8_t mask,uint8_t value) {
        SPI.beginTransaction(SPISettings(1000000,MSBFIRST,SPI_MODE0));
        digitalWrite(cs,LOW);SPI.transfer(0x05);SPI.transfer(reg);SPI.transfer(mask);SPI.transfer(value);
        digitalWrite(cs,HIGH);SPI.endTransaction();
    }
public:
    explicit RobotCAN(uint8_t pin):cs(pin),chip(pin,1000000,&SPI){}
    bool begin(){
        rx1Pending=false;
        pinMode(cs,OUTPUT);digitalWrite(cs,HIGH);
        initStage=INIT_RESET;initError=chip.reset();
        if(initError!=MCP2515::ERROR_OK)return false;
        initStage=INIT_BITRATE;initError=chip.setBitrate(CAN_125KBPS,MCP_8MHZ);
        if(initError!=MCP2515::ERROR_OK)return false;
        // autowp 1.3.1 setNormalOneShotMode compares masked CANSTAT (0xE0)
        // with OSM (0x08), so it always reports failure. Set/verify OSM
        // separately: OSM lives in CANCTRL, not CANSTAT.OPMOD.
        initStage=INIT_NORMAL;initError=chip.setNormalMode();
        if(initError!=MCP2515::ERROR_OK)return false;
        initStage=INIT_ONE_SHOT;
        modify(0x0F,0x08,0x08);
        bool ready=(read(0x0F)&0xE8)==0x08 && (read(0x0E)&0xE0)==0;
        if(ready)initStage=INIT_OK;
        else initError=MCP2515::ERROR_FAIL;
        return ready;
    }
    Diagnostic diagnostic(){
        Diagnostic d;d.stage=initStage;d.libraryError=initError;
        d.control=read(0x0F);d.status=read(0x0E);
        d.cnf1=read(0x2A);d.cnf2=read(0x29);d.cnf3=read(0x28);
        d.errorFlags=read(0x2D);d.txErrors=read(0x1C);d.rxErrors=read(0x1D);
        return d;
    }
    bool receive(can_frame &f){
        uint8_t status=chip.getStatus();
        if(!(status&3)){rx1Pending=false;return false;}
        // RXB1 can hold an older rollover frame while RXB0 refills.
        // readMessage(frame*) always prioritizes RXB0 and can return0,2,1.
        MCP2515::RXBn buffer=(rx1Pending && (status&2)) || !(status&1)
            ?MCP2515::RXB1:MCP2515::RXB0;
        bool ok=chip.readMessage(buffer,&f)==MCP2515::ERROR_OK;
        // Also catch rollover during the SPI read, before RXB0 was released.
        rx1Pending=ok && buffer==MCP2515::RXB0 && (chip.getStatus()&2);
        return ok;
    }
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
