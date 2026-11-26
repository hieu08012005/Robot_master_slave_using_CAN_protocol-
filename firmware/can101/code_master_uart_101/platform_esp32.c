#include "platform_esp32.h"
#include "app_config.h"
#include "network_config.h"
#include "driver/gpio.h"
#include "esp_rom_sys.h"
#include <stddef.h>

static const int sda_pins[PARALLEL_I2C_MAX_CHANNELS] = ENCODER_SDA_PINS;

static void set_sda(uint8_t mask)
{
    for (unsigned i = 0; i < ENCODER_COUNT; ++i)
        gpio_set_level((gpio_num_t)sda_pins[i], (mask >> i) & 1U);
}
static uint8_t get_sda(void)
{
    uint8_t mask = 0;
    for (unsigned i = 0; i < ENCODER_COUNT; ++i)
        if (gpio_get_level((gpio_num_t)sda_pins[i])) mask |= (uint8_t)(1U << i);
    return mask;
}
static void set_scl(bool release) { gpio_set_level(ENCODER_SCL_PIN, release); }
static bool get_scl(void) { return gpio_get_level(ENCODER_SCL_PIN) != 0; }
static void wait_us(uint32_t us) { esp_rom_delay_us(us); }

bool platform_esp32_init(parallel_i2c_io_t *io)
{
    if (!io || !GPIO_IS_VALID_OUTPUT_GPIO(ENCODER_SCL_PIN)
        || ENCODER_SCL_PIN == UART_TX_PIN || ENCODER_SCL_PIN == UART_RX_PIN
        || ENCODER_SCL_PIN == CAN_CS_PIN || ENCODER_SCL_PIN == CAN_MOSI_PIN
        || ENCODER_SCL_PIN == CAN_MISO_PIN || ENCODER_SCL_PIN == CAN_SCK_PIN)
        return false;
    uint64_t mask = 1ULL << ENCODER_SCL_PIN;
    for (unsigned i = 0; i < ENCODER_COUNT; ++i) {
        int pin = sda_pins[i];
        if (!GPIO_IS_VALID_OUTPUT_GPIO(pin) || pin == UART_TX_PIN || pin == UART_RX_PIN
            || pin == CAN_CS_PIN || pin == CAN_MOSI_PIN || pin == CAN_MISO_PIN || pin == CAN_SCK_PIN
            || (mask & (1ULL << pin))) return false;
        mask |= 1ULL << pin;
    }
    /* Nap latch HIGH truoc khi bat output de han che xung LOW luc khoi tao.
     * GPIO open-drain: 1 = high-Z. Can dien tro keo len NGOAI 3.3V. */
    gpio_set_level(ENCODER_SCL_PIN, 1);
    set_sda((uint8_t)((1U << ENCODER_COUNT) - 1U));
    gpio_config_t cfg = {
        .pin_bit_mask = mask,
        .mode = GPIO_MODE_INPUT_OUTPUT_OD,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    if (gpio_config(&cfg) != ESP_OK) return false;
    *io = (parallel_i2c_io_t){set_sda, get_sda, set_scl, get_scl, wait_us};
    return true;
}
