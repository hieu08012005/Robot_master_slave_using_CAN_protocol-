#ifndef PLATFORM_ESP32_H
#define PLATFORM_ESP32_H

#include "soft_i2c_parallel.h"
#ifdef __cplusplus
extern "C" {
#endif
bool platform_esp32_init(parallel_i2c_io_t *io);
#ifdef __cplusplus
}
#endif
#endif
