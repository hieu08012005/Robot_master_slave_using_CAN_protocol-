#ifndef MCP2515_TUTORIAL_CONFIG_H
#define MCP2515_TUTORIAL_CONFIG_H
#include <Arduino.h>
#include <mcp2515.h>

#if defined(CONFIG_IDF_TARGET_ESP32S3)
#if ARDUINO_USB_CDC_ON_BOOT
#error "Disable USB CDC On Boot and use the board USB-UART port"
#endif
#define CAN_CS_PIN 10
#define CAN_SCK_PIN 12
#define CAN_MOSI_PIN 11
#define CAN_MISO_PIN 13
#elif defined(ARDUINO_AVR_UNO)
#define CAN_CS_PIN 10
#define CAN_SCK_PIN 13
#define CAN_MOSI_PIN 11
#define CAN_MISO_PIN 12
#else
#error "This sketch supports ESP32-S3 and Arduino Uno"
#endif

// Tutorial settings: both nodes must match these two values.
#define CAN_BITRATE CAN_500KBPS
#define CAN_OSCILLATOR MCP_8MHZ
#define CAN_SPI_HZ 1000000UL
constexpr uint16_t DATA_ID=0x036;
constexpr uint16_t REPLY_ID=0x037;
constexpr uint8_t MAX_ATTEMPTS=3;
constexpr uint32_t REPLY_TIMEOUT_MS=500;
constexpr uint32_t CYCLE_PAUSE_MS=1000;
constexpr uint32_t INIT_RETRY_MS=2000;
#endif
