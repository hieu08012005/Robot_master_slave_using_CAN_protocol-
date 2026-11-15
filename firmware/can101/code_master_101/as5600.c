#include "as5600.h"
#include <string.h>

#define AS5600_ADDRESS 0x36U
#define AS5600_STATUS 0x0BU
#define AS5600_RAW_ANGLE 0x0CU

void as5600_read_all(parallel_i2c_t *bus,
                     as5600_sample_t samples[PARALLEL_I2C_MAX_CHANNELS])
{
    uint8_t status[PARALLEL_I2C_MAX_CHANNELS][PARALLEL_I2C_MAX_READ];
    uint8_t raw[PARALLEL_I2C_MAX_CHANNELS][PARALLEL_I2C_MAX_READ];
    memset(samples, 0, sizeof(*samples) * PARALLEL_I2C_MAX_CHANNELS);
    uint8_t ok = parallel_i2c_read_register(bus, AS5600_ADDRESS, AS5600_STATUS, 1, status);
    ok &= parallel_i2c_read_register(bus, AS5600_ADDRESS, AS5600_RAW_ANGLE, 2, raw);
    for (uint8_t i = 0; i < bus->count; ++i) {
        as5600_sample_t *s = &samples[i];
        if (!(ok & (1U << i))) { s->result = AS5600_I2C_ERROR; continue; }
        s->raw = (uint16_t)(((raw[i][0] & 0x0FU) << 8) | raw[i][1]);
        s->status = status[i][0];
        if ((s->status & 0x18U) == 0x18U) s->result = AS5600_I2C_ERROR;
        else if (!(s->status & 0x20U)) s->result = AS5600_NO_MAGNET;
        else if (s->status & 0x10U) s->result = AS5600_MAGNET_WEAK;
        else if (s->status & 0x08U) s->result = AS5600_MAGNET_STRONG;
        else s->result = AS5600_OK;
    }
}

uint32_t as5600_millidegrees(uint16_t raw)
{
    return (((uint32_t)raw & 0x0FFFU) * 360000U + 2048U) / 4096U;
}

const char *as5600_result_text(as5600_result_t result)
{
    switch (result) {
    case AS5600_OK: return "OK";
    case AS5600_I2C_ERROR: return "I2C_ERR";
    case AS5600_NO_MAGNET: return "NO_MAG";
    case AS5600_MAGNET_WEAK: return "MAG_WEAK";
    case AS5600_MAGNET_STRONG: return "MAG_STRONG";
    default: return "UNKNOWN";
    }
}
