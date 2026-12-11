#ifndef APP_CONFIG_H
#define APP_CONFIG_H

/* Sua 6 thanh 4 neu chi doc encoder 1..4. Thu tu kenh bat dau tu 1. */
#ifndef ENCODER_COUNT
#define ENCODER_COUNT 6
#endif
#if ENCODER_COUNT < 1 || ENCODER_COUNT > 6
#error "ENCODER_COUNT must be between 1 and 6"
#endif

#define ENCODER_SDA_PINS {20, 21, 47, 48, 45, 0}
#define ENCODER_SCL_PIN 19
/* Neu doi day tranh chan boot: SDA5 -> GPIO4, SDA6 -> GPIO5,
 * dong thoi sua mang thanh {20, 21, 47, 48, 4, 5}. */
#define I2C_HALF_PERIOD_US 10U
#define I2C_SCL_TIMEOUT_US 1000U
#define UART_BAUD_RATE 115200UL
#define UART_TX_PIN 43
#define UART_RX_PIN 44
#define REPORT_INTERVAL_MS 100U

#endif
