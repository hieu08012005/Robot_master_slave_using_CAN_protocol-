#ifndef CAN_TEST_H
#define CAN_TEST_H
#include <Arduino.h>
#include <mcp2515.h>

enum TestTxResult : uint8_t {
    TEST_TX_IDLE,TEST_TX_PENDING,TEST_TX_ACKED,TEST_TX_ERROR,
    TEST_TX_ARBITRATION_LOST,TEST_TX_ABORTED,TEST_TX_TIMEOUT,TEST_TX_UNCONFIRMED
};
struct TestRegisters {
    uint8_t control,status,cnf1,cnf2,cnf3,eflg,tec,rec,tx0,interrupts;
};
bool test_can_begin();
bool test_can_send(uint16_t id,uint32_t sequence,uint32_t now);
TestTxResult test_can_poll(uint32_t now);
bool test_can_receive(can_frame &frame);
TestRegisters test_can_registers();
void test_print_registers(const TestRegisters &r);
void test_print_frame(const __FlashStringHelper *prefix,const can_frame &frame);
#endif
