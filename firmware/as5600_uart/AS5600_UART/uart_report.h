#ifndef UART_REPORT_H
#define UART_REPORT_H

#include "as5600.h"
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
/* 0 neu buffer khong du; khong gui dong bi cat. */
size_t uart_report_format(char *buffer, size_t capacity, uint32_t timestamp_ms,
                          const as5600_sample_t *samples, uint8_t count);
#ifdef __cplusplus
}
#endif
#endif
