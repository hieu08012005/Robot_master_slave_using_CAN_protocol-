#ifndef AS5600_H
#define AS5600_H

#include "soft_i2c_parallel.h"
#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    AS5600_OK = 0,
    AS5600_I2C_ERROR,
    AS5600_NO_MAGNET,
    AS5600_MAGNET_WEAK,
    AS5600_MAGNET_STRONG
} as5600_result_t;

typedef struct {
    uint16_t raw;      /* 0..4095, khong co gia tri khi I2C_ERROR. */
    uint8_t status;    /* STATUS register 0x0B. */
    as5600_result_t result;
} as5600_sample_t;

void as5600_read_all(parallel_i2c_t *bus,
                     as5600_sample_t samples[PARALLEL_I2C_MAX_CHANNELS]);
uint32_t as5600_millidegrees(uint16_t raw);
const char *as5600_result_text(as5600_result_t result);

#ifdef __cplusplus
}
#endif
#endif
