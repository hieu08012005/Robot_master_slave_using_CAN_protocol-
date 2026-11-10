#ifndef TEST_CONFIG_H
#define TEST_CONFIG_H

/* Chi test MOT encoder. Doi SDA neu giu nguyen day encoder 2..6.
 * SDA theo day cu: E1=20, E2=21, E3=47, E4=48, E5=45, E6=0.
 * De so sanh module, nen lan luot cam tung module vao cung GPIO20/19. */
#define TEST_SDA_PIN 20
#define TEST_SCL_PIN 19
#define TEST_I2C_HZ 50000U
#define TEST_I2C_TIMEOUT_MS 25U
#define TEST_UART_TX_PIN 43
#define TEST_UART_RX_PIN 44
#define TEST_UART_BAUD 115200UL
#define TEST_INTERVAL_MS 100U

#endif
