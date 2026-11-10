/* Test doc lap 1 AS5600 bang Wire cua Arduino, UART0 115200/8N1. */
#include <Arduino.h>
#include <Wire.h>
#include "test_config.h"
#include "as5600_diag.h"

#if !defined(ARDUINO_ARCH_ESP32) || !defined(CONFIG_IDF_TARGET_ESP32S3)
#error "Select ESP32S3 Dev Module"
#endif
#if ARDUINO_USB_CDC_ON_BOOT
#error "Set USB CDC On Boot = Disabled; use the USB-UART port"
#endif
#if TEST_SDA_PIN == TEST_SCL_PIN || TEST_SDA_PIN == TEST_UART_TX_PIN || TEST_SDA_PIN == TEST_UART_RX_PIN || TEST_SCL_PIN == TEST_UART_TX_PIN || TEST_SCL_PIN == TEST_UART_RX_PIN
#error "I2C and UART pins must be different"
#endif

static bool ready = false;
static uint32_t last_sample_ms = 0;

static bool read_register(uint8_t reg, uint8_t *data, uint8_t length)
{
    Wire.beginTransmission((uint8_t)AS5600_DIAG_ADDRESS);
    if (Wire.write(reg) != 1) { Wire.endTransmission(true); return false; }
    if (Wire.endTransmission(false) != 0) return false;
    size_t got = Wire.requestFrom((uint8_t)AS5600_DIAG_ADDRESS, (size_t)length, true);
    if (got != length) {
        while (Wire.available() > 0) (void)Wire.read();
        return false;
    }
    for (uint8_t i = 0; i < length; ++i) {
        int value = Wire.read();
        if (value < 0) return false;
        data[i] = (uint8_t)value;
    }
    return true;
}

static void print_sample(uint32_t now, const as5600_diag_sample_t &s)
{
    Serial.printf("t=%lu ms | ", (unsigned long)now);
    if (s.angle_ok) {
        uint32_t md = as5600_diag_millidegrees(s.raw);
        Serial.printf("angle=%lu.%03lu deg raw=%u", (unsigned long)(md / 1000U),
                      (unsigned long)(md % 1000U), (unsigned)s.raw);
    } else Serial.print("angle=-- raw=-- [ANGLE_READ_ERR]");

    if (s.status_ok) {
        Serial.printf(" | STATUS=0x%02X MD=%u ML=%u MH=%u [%s]", (unsigned)s.status,
                      (unsigned)((s.status >> 5) & 1U), (unsigned)((s.status >> 4) & 1U),
                      (unsigned)((s.status >> 3) & 1U), as5600_diag_status_text(&s));
    } else Serial.print(" | STATUS=-- [STATUS_READ_ERR]");
    if (s.agc_ok) Serial.printf(" | AGC=%u", (unsigned)s.agc);
    else Serial.print(" | AGC=-- [AGC_READ_ERR]");
    if (s.magnitude_ok) Serial.printf(" | MAG=%u", (unsigned)s.magnitude);
    else Serial.print(" | MAG=-- [MAG_READ_ERR]");
    Serial.println();
}

void setup()
{
    Serial.setTxBufferSize(1024);
    Serial.begin(TEST_UART_BAUD, SERIAL_8N1, TEST_UART_RX_PIN, TEST_UART_TX_PIN);
    Serial.println("\r\nAS5600 SINGLE TEST - ESP32-S3 - UART 115200 8N1");
    Serial.printf("SDA=GPIO%d SCL=GPIO%d | I2C=%lu Hz | address=0x36\r\n",
                  TEST_SDA_PIN, TEST_SCL_PIN, (unsigned long)TEST_I2C_HZ);
    Serial.println("Goc van hien khi MAG_WEAK/STRONG/NO_MAG de chan doan.");
    Serial.println("Chi danh gia goc khi nam cham OK va xoay dung truc.");
    ready = Wire.begin(TEST_SDA_PIN, TEST_SCL_PIN, TEST_I2C_HZ);
    if (ready) Wire.setTimeOut(TEST_I2C_TIMEOUT_MS);
    else Serial.println("INIT_ERROR: khong khoi tao duoc I2C, kiem tra GPIO.");
}

void loop()
{
    uint32_t now = millis();
    if (ready && (uint32_t)(now - last_sample_ms) >= TEST_INTERVAL_MS) {
        last_sample_ms = now;
        as5600_diag_sample_t sample;
        as5600_diag_read(read_register, &sample);
        print_sample(now, sample);
    }
    delay(1);
}
