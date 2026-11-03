#include "uart_report.h"
#include <stdio.h>

size_t uart_report_format(char *buffer, size_t capacity, uint32_t timestamp_ms,
                          const as5600_sample_t *samples, uint8_t count)
{
    if (!buffer || !capacity || !samples || !count || count > PARALLEL_I2C_MAX_CHANNELS)
        return 0;
    int n = snprintf(buffer, capacity, "t=%lu ms", (unsigned long)timestamp_ms);
    if (n < 0 || (size_t)n >= capacity) return 0;
    size_t used = (size_t)n;
    for (uint8_t i = 0; i < count; ++i) {
        const as5600_sample_t *s = &samples[i];
        if (s->result != AS5600_OK) {
            n = snprintf(buffer + used, capacity - used, " | E%u=-- [%s]",
                         (unsigned)i + 1, as5600_result_text(s->result));
        } else {
            uint32_t md = as5600_millidegrees(s->raw);
            n = snprintf(buffer + used, capacity - used, " | E%u=%lu.%03lu deg raw=%u [OK]",
                         (unsigned)i + 1, (unsigned long)(md / 1000U),
                         (unsigned long)(md % 1000U), (unsigned)s->raw);
        }
        if (n < 0 || (size_t)n >= capacity - used) return 0;
        used += (size_t)n;
    }
    if (capacity - used < 3) return 0;
    buffer[used++] = '\r';
    buffer[used++] = '\n';
    buffer[used] = '\0';
    return used;
}
