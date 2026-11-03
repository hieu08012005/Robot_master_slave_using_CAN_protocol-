/* Mo file nay trong Arduino IDE. Cac file .c/.h cung thu muc duoc build tu dong. */
#include <Arduino.h>
#include "app_config.h"
#include "platform_esp32.h"
#include "as5600.h"
#include "uart_report.h"

#if !defined(ARDUINO_ARCH_ESP32) || !defined(CONFIG_IDF_TARGET_ESP32S3)
#error "Select ESP32S3 Dev Module in Arduino IDE"
#endif
#if ARDUINO_USB_CDC_ON_BOOT
#error "Set USB CDC On Boot = Disabled: GPIO19/20 are used by encoders"
#endif

static parallel_i2c_t encoder_bus;
static bool ready = false;
static uint32_t last_report_ms = 0;

void setup()
{
    /* Serial = hardware UART0 khi USB CDC On Boot = Disabled.
     * Dung cong USB-UART/COM, KHONG dung cong native USB tren GPIO19/20. */
    Serial.setTxBufferSize(1024);
    Serial.begin(UART_BAUD_RATE, SERIAL_8N1, UART_RX_PIN, UART_TX_PIN);
    parallel_i2c_io_t io;
    ready = platform_esp32_init(&io)
         && parallel_i2c_init(&encoder_bus, &io, ENCODER_COUNT,
                              I2C_HALF_PERIOD_US, I2C_SCL_TIMEOUT_US);
    Serial.println("\r\nAS5600 UART - ESP32-S3 - 115200 8N1");
    Serial.printf("Channels=%u | SCL=GPIO%d | refresh=%u ms\r\n",
                  (unsigned)ENCODER_COUNT, ENCODER_SCL_PIN, (unsigned)REPORT_INTERVAL_MS);
    Serial.println("States: OK / I2C_ERR / NO_MAG / MAG_WEAK / MAG_STRONG");
    if (!ready) Serial.println("INIT_ERROR: kiem tra cau hinh GPIO.");
}

void loop()
{
    uint32_t now = millis();
    if (ready && (uint32_t)(now - last_report_ms) >= REPORT_INTERVAL_MS) {
        last_report_ms = now;
        as5600_sample_t samples[PARALLEL_I2C_MAX_CHANNELS];
        char line[512];
        as5600_read_all(&encoder_bus, samples);
        size_t length = uart_report_format(line, sizeof(line), now, samples, ENCODER_COUNT);
        if (length) Serial.write((const uint8_t *)line, length);
    }
    delay(1); /* Nhuong CPU cho FreeRTOS/idle watchdog. */
}
