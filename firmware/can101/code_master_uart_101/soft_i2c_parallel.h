#ifndef SOFT_I2C_PARALLEL_H
#define SOFT_I2C_PARALLEL_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PARALLEL_I2C_MAX_CHANNELS 7
#define PARALLEL_I2C_MAX_READ 2

/* Bit i = kenh i. Mot = nha open-drain, khong phai day muc cao. */
typedef struct {
    void (*set_sda)(uint8_t release_mask);
    uint8_t (*get_sda)(void);
    void (*set_scl)(bool release);
    bool (*get_scl)(void);
    void (*delay_us)(uint32_t us);
} parallel_i2c_io_t;

typedef struct {
    parallel_i2c_io_t io;
    uint8_t count;
    uint8_t all;
    uint32_t half_period_us;
    uint32_t timeout_us;
} parallel_i2c_t;

bool parallel_i2c_init(parallel_i2c_t *bus, const parallel_i2c_io_t *io,
                       uint8_t count, uint32_t half_period_us, uint32_t timeout_us);
/* Tra bitmask cac kenh ACK du 3 byte va ket thuc duoc giao dich.
 * Khong truy cap Wire; tat ca SDA cung chay mot giao dich tren SCL chung. */
uint8_t parallel_i2c_read_register(parallel_i2c_t *bus, uint8_t address,
                                 uint8_t reg, uint8_t length,
                                 uint8_t data[PARALLEL_I2C_MAX_CHANNELS][PARALLEL_I2C_MAX_READ]);

#ifdef __cplusplus
}
#endif
#endif
