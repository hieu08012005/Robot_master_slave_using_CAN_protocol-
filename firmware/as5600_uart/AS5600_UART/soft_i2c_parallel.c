#include "soft_i2c_parallel.h"
#include <stddef.h>
#include <string.h>

static void pause_bus(parallel_i2c_t *b) { b->io.delay_us(b->half_period_us); }

static bool scl_high(parallel_i2c_t *b)
{
    b->io.set_scl(true);
    for (uint32_t elapsed = 0; !b->io.get_scl(); ++elapsed) {
        if (elapsed >= b->timeout_us) return false;
        b->io.delay_us(1);
    }
    pause_bus(b);
    return true;
}

static bool stop_bus(parallel_i2c_t *b)
{
    b->io.set_scl(false);
    b->io.set_sda(0);
    pause_bus(b);
    bool ok = scl_high(b);
    b->io.set_sda(b->all);
    pause_bus(b);
    return ok;
}

static bool start_bus(parallel_i2c_t *b)
{
    b->io.set_scl(false);
    b->io.set_sda(b->all);
    pause_bus(b);
    if (!scl_high(b)) return false;
    b->io.set_sda(0);
    pause_bus(b);
    b->io.set_scl(false);
    return true;
}

static bool recover_bus(parallel_i2c_t *b)
{
    /* Chot 9 xung voi SDA duoc nha de thoat giao dich bi ngat boi reset. */
    b->io.set_scl(false);
    b->io.set_sda(b->all);
    for (unsigned bit = 0; bit < 9; ++bit) {
        pause_bus(b);
        if (!scl_high(b)) return false;
        b->io.set_scl(false);
    }
    return stop_bus(b);
}

static bool write_byte(parallel_i2c_t *b, uint8_t value, uint8_t *valid)
{
    for (unsigned bit = 0; bit < 8; ++bit) {
        b->io.set_sda((value & 0x80U) ? b->all : 0);
        pause_bus(b);
        if (!scl_high(b)) return false;
        b->io.set_scl(false);
        value <<= 1;
    }
    b->io.set_sda(b->all);
    pause_bus(b);
    if (!scl_high(b)) return false;
    *valid &= (uint8_t)~b->io.get_sda(); /* ACK=0, doc rieng tung SDA. */
    b->io.set_scl(false);
    return true;
}

static bool read_byte(parallel_i2c_t *b, uint8_t index, bool last,
                      uint8_t data[PARALLEL_I2C_MAX_CHANNELS][PARALLEL_I2C_MAX_READ])
{
    b->io.set_sda(b->all);
    for (unsigned bit = 0; bit < 8; ++bit) {
        pause_bus(b);
        if (!scl_high(b)) return false;
        uint8_t levels = b->io.get_sda();
        for (uint8_t channel = 0; channel < b->count; ++channel) {
            data[channel][index] = (uint8_t)((data[channel][index] << 1)
                                          | ((levels >> channel) & 1U));
        }
        b->io.set_scl(false);
    }
    b->io.set_sda(last ? b->all : 0); /* ACK byte dau, NACK byte cuoi. */
    pause_bus(b);
    if (!scl_high(b)) return false;
    b->io.set_scl(false);
    b->io.set_sda(b->all);
    return true;
}

bool parallel_i2c_init(parallel_i2c_t *b, const parallel_i2c_io_t *io,
                       uint8_t count, uint32_t half_period_us, uint32_t timeout_us)
{
    if (!b || !io || !io->set_sda || !io->get_sda || !io->set_scl
        || !io->get_scl || !io->delay_us || count == 0
        || count > PARALLEL_I2C_MAX_CHANNELS || half_period_us == 0
        || timeout_us == 0) return false;
    b->io = *io;
    b->count = count;
    b->all = (uint8_t)((1U << count) - 1U);
    b->half_period_us = half_period_us;
    b->timeout_us = timeout_us;
    b->io.set_scl(false);
    b->io.set_sda(b->all);
    b->io.set_scl(true);
    return true;
}

uint8_t parallel_i2c_read_register(parallel_i2c_t *b, uint8_t address,
                                 uint8_t reg, uint8_t length,
                                 uint8_t data[PARALLEL_I2C_MAX_CHANNELS][PARALLEL_I2C_MAX_READ])
{
    if (!b || !data || address > 0x7FU || length == 0
        || length > PARALLEL_I2C_MAX_READ) return 0;
    memset(data, 0, PARALLEL_I2C_MAX_CHANNELS * PARALLEL_I2C_MAX_READ);
    b->io.set_sda(b->all);
    if (!scl_high(b)) goto fail;
    if ((b->io.get_sda() & b->all) != b->all && !recover_bus(b)) goto fail;
    /* SDA bi kep LOW chi loai kenh do, khong chan cac kenh con lai. */
    uint8_t valid = b->io.get_sda() & b->all;
    if (!start_bus(b)
        || !write_byte(b, (uint8_t)(address << 1), &valid)
        || !write_byte(b, reg, &valid)
        || !start_bus(b)
        || !write_byte(b, (uint8_t)((address << 1) | 1U), &valid)) goto fail;
    for (uint8_t index = 0; index < length; ++index) {
        if (!read_byte(b, index, index == length - 1, data)) goto fail;
    }
    return stop_bus(b) ? valid : 0;
fail:
    (void)stop_bus(b); /* Co timeout, khong cho vo han neu SCL bi cham GND. */
    return 0;
}
