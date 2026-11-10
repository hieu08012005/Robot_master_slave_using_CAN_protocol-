#include "as5600_diag.h"
#include <string.h>

void as5600_diag_read(as5600_diag_read_fn read_register, as5600_diag_sample_t *s)
{
    if (!s) return;
    memset(s, 0, sizeof(*s)); /* Khong giu lai du lieu cu khi mat ket noi. */
    if (!read_register) return;
    uint8_t data[2] = {0, 0};

    s->status_ok = read_register(0x0B, data, 1);
    if (s->status_ok) s->status = data[0];

    s->angle_ok = read_register(0x0C, data, 2);
    if (s->angle_ok) s->raw = (uint16_t)(((data[0] & 0x0FU) << 8) | data[1]);

    s->agc_ok = read_register(0x1A, data, 1);
    if (s->agc_ok) s->agc = data[0];

    s->magnitude_ok = read_register(0x1B, data, 2);
    if (s->magnitude_ok)
        s->magnitude = (uint16_t)(((data[0] & 0x0FU) << 8) | data[1]);
}

uint32_t as5600_diag_millidegrees(uint16_t raw)
{
    return (((uint32_t)raw & 0x0FFFU) * 360000U + 2048U) / 4096U;
}

const char *as5600_diag_status_text(const as5600_diag_sample_t *s)
{
    if (!s || !s->status_ok) return "STATUS_READ_ERR";
    if ((s->status & 0x18U) == 0x18U) return "MAG_FLAGS_CONFLICT";
    if (!(s->status & 0x20U)) return "NO_MAG";
    if (s->status & 0x10U) return "MAG_WEAK";
    if (s->status & 0x08U) return "MAG_STRONG";
    return "OK";
}
