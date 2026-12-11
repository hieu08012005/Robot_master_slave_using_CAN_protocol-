#ifndef CAN_TEST_CONFIG_H
#define CAN_TEST_CONFIG_H

#include <Arduino.h>
#if defined(CONFIG_IDF_TARGET_ESP32S3)
#if ARDUINO_USB_CDC_ON_BOOT
#error "Disable USB CDC On Boot; use the USB-UART port for Serial Monitor"
#endif
#define TEST_CS_PIN 10
#define TEST_MOSI_PIN 11
#define TEST_MISO_PIN 13
#define TEST_SCK_PIN 12
#define TEST_FIRST_ID 0x123U
#elif defined(ARDUINO_AVR_UNO)
#define TEST_CS_PIN 10
#define TEST_MOSI_PIN 11
#define TEST_MISO_PIN 12
#define TEST_SCK_PIN 13
#define TEST_FIRST_ID 0x321U
#else
#error "Select ESP32S3 Dev Module or Arduino Uno"
#endif

#define TEST_SEND_MS 100UL
#define TEST_TX_TIMEOUT_MS 20UL
#define TEST_RETRY_MS 2000UL
#define TEST_DIAGNOSTIC_MS 1000UL
#define TEST_SPI_HZ 1000000UL
// CAN 125 kbit/s and MCP2515 8 MHz are set/verified in can_test.cpp.
#endif
