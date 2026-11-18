#include <SPI.h>
#include "test_config.h"
#include "can_test.h"

namespace {
MCP2515 chip(TEST_CS_PIN,TEST_SPI_HZ,&SPI);
bool pending=false;
uint32_t queuedAt=0;

uint8_t readRegister(uint8_t reg){
    SPI.beginTransaction(SPISettings(TEST_SPI_HZ,MSBFIRST,SPI_MODE0));
    digitalWrite(TEST_CS_PIN,LOW);
    SPI.transfer(0x03);SPI.transfer(reg);uint8_t value=SPI.transfer(0);
    digitalWrite(TEST_CS_PIN,HIGH);SPI.endTransaction();return value;
}
void modifyRegister(uint8_t reg,uint8_t mask,uint8_t value){
    SPI.beginTransaction(SPISettings(TEST_SPI_HZ,MSBFIRST,SPI_MODE0));
    digitalWrite(TEST_CS_PIN,LOW);
    SPI.transfer(0x05);SPI.transfer(reg);SPI.transfer(mask);SPI.transfer(value);
    digitalWrite(TEST_CS_PIN,HIGH);SPI.endTransaction();
}
void hexByte(uint8_t value){if(value<16)Serial.print('0');Serial.print(value,HEX);}
}

TestRegisters test_can_registers(){
    TestRegisters r;
    r.control=readRegister(0x0F);r.status=readRegister(0x0E);
    r.cnf1=readRegister(0x2A);r.cnf2=readRegister(0x29);r.cnf3=readRegister(0x28);
    r.eflg=readRegister(0x2D);r.tec=readRegister(0x1C);r.rec=readRegister(0x1D);
    r.tx0=readRegister(0x30);r.interrupts=readRegister(0x2C);return r;
}
void test_print_registers(const TestRegisters &r){
    Serial.print(F("[REG] CTRL=0x"));hexByte(r.control);
    Serial.print(F(" STAT=0x"));hexByte(r.status);
    Serial.print(F(" CNF1/2/3="));hexByte(r.cnf1);Serial.print('/');hexByte(r.cnf2);Serial.print('/');hexByte(r.cnf3);
    Serial.print(F(" EFLG=0x"));hexByte(r.eflg);
    Serial.print(F(" TEC="));Serial.print(r.tec);Serial.print(F(" REC="));Serial.print(r.rec);
    Serial.print(F(" TXB0=0x"));hexByte(r.tx0);
    Serial.print(F(" INT=0x"));hexByte(r.interrupts);Serial.println();
}
void test_print_frame(const __FlashStringHelper *prefix,const can_frame &frame){
    Serial.print(prefix);Serial.print(F(" ID=0x"));Serial.print(frame.can_id,HEX);
    Serial.print(F(" DLC="));Serial.print(frame.can_dlc);Serial.print(F(" DATA="));
    for(uint8_t i=0;i<frame.can_dlc && i<8;i++){if(i)Serial.print(' ');hexByte(frame.data[i]);}
    Serial.println();
}
bool test_can_begin(){
    pending=false;
    pinMode(TEST_CS_PIN,OUTPUT);digitalWrite(TEST_CS_PIN,HIGH);
    if(chip.reset()!=MCP2515::ERROR_OK)return false;
    // Configuration mode readback catches missing/incorrect MISO wiring.
    if((readRegister(0x0E)&0xE0)!=0x80 || (readRegister(0x0F)&0xE0)!=0x80){
        Serial.println(F("[INIT] No valid CONFIG readback; check SPI/power/level shifter"));
        return false;
    }
    if(chip.setBitrate(CAN_125KBPS,MCP_8MHZ)!=MCP2515::ERROR_OK)return false;
    // Avoid autowp 1.3.1 setNormalOneShotMode() false failure.
    if(chip.setNormalMode()!=MCP2515::ERROR_OK)return false;
    modifyRegister(0x0F,0x08,0x08);
    TestRegisters r=test_can_registers();test_print_registers(r);
    return (r.control&0xE8)==0x08 && (r.status&0xE0)==0
        && r.cnf1==0x01 && r.cnf2==0xB1 && r.cnf3==0x85;
}
bool test_can_send(uint16_t id,uint32_t sequence,uint32_t now){
    if(pending || (readRegister(0x30)&0x08))return false;
    // Clear prior completion/error flags before recording this attempt.
    modifyRegister(0x30,0x70,0);modifyRegister(0x2C,0x04,0);
    can_frame frame={};frame.can_id=id;frame.can_dlc=8;
    frame.data[0]=0xAA;frame.data[1]=0x55;frame.data[2]=0xF0;frame.data[3]=0x0F;
    for(uint8_t i=0;i<4;i++)frame.data[4+i]=(uint8_t)(sequence>>(8*i));
    MCP2515::ERROR queued=chip.sendMessage(MCP2515::TXB0,&frame);
    // A very fast bus error may be reported immediately by the library.
    // Poll hardware completion even then; queue acceptance is not an ACK.
    pending=true;queuedAt=now;
    test_print_frame(F("[TX ATTEMPT]"),frame);
    if(queued!=MCP2515::ERROR_OK)Serial.println(F("[TX] Driver saw an immediate error; checking TXB0"));
    return true;
}
TestTxResult test_can_poll(uint32_t now){
    if(!pending)return TEST_TX_IDLE;
    uint8_t ctrl=readRegister(0x30);
    if(ctrl&0x08){
        if((uint32_t)(now-queuedAt)<TEST_TX_TIMEOUT_MS)return TEST_TX_PENDING;
        modifyRegister(0x30,0x08,0);pending=false;return TEST_TX_TIMEOUT;
    }
    pending=false;
    if(ctrl&0x40)return TEST_TX_ABORTED;
    if(ctrl&0x20)return TEST_TX_ARBITRATION_LOST;
    if(ctrl&0x10)return TEST_TX_ERROR;
    return (readRegister(0x2C)&0x04)?TEST_TX_ACKED:TEST_TX_UNCONFIRMED;
}
bool test_can_receive(can_frame &frame){return chip.readMessage(&frame)==MCP2515::ERROR_OK;}
