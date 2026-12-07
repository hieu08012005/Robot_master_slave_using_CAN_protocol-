#ifndef APP_CONFIG_H
#define APP_CONFIG_H
#define ENCODER_COUNT 7
#define ENCODER_SDA_PINS {20, 21, 47, 48, 45, 0, 35}
#define ENCODER_SCL_PIN 19
#define MASTER_START_PIN 4
#define MASTER_STOP_PIN 5
#define MASTER_ESTOP_PIN 6
#define MASTER_BUZZER_PIN 7
#define I2C_HALF_PERIOD_US 10U
#define I2C_SCL_TIMEOUT_US 1000U
#define UART_TX_PIN 43
#define UART_RX_PIN 44
#define UART_BAUD_RATE 115200UL
#define SAMPLE_MS 20U
#define WATCHDOG_MS 500U
#define BOOT_SETTLE_MS 3000U
#define ZERO_SAMPLES 50U
#define ZERO_TOLERANCE_TICKS 8
// Encoder tracking: match the original Uno default. HOME/manual/auto remain 40 ms.
#define STEP_DELAY_MS 20
// Temporary test mode: automatic start once, after calibration and ready slave.
#define AUTO_START_ON_BOOT 0
#define AUTO_START_WAIT_MS 3000U
#define BOOT_HOME_HOLD_MS 3000U
/* E1..E7 -> J0,J1/J2,J3,J4,J5,J6,J7. Dao chieu bang -1.
 * Gain = goc khop / goc encoder, mac dinh encoder gan truc khop. */
//                         J1  J2  J3  J4  J5  J6  Kẹp
#define ENCODER_DIRECTIONS {-1, -1, 1, -1, -1, -1, 1}
#define ENCODER_GAINS {1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f}
#if STEP_DELAY_MS < 5 || STEP_DELAY_MS > 40
#error "Use stepDelay 5..40 ms"
#endif
#if ZERO_SAMPLES < 2 || SAMPLE_MS < 1 || SAMPLE_MS >= WATCHDOG_MS
#error "Invalid sampling/calibration timing"
#endif
#endif
