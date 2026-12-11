#ifndef AS5600_DIAG_H
#define AS5600_DIAG_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define AS5600_DIAG_ADDRESS 0x36U

/* Backend tra true chi khi doc DU length byte thanh cong. */
typedef bool (*as5600_diag_read_fn)(uint8_t reg, uint8_t *data, uint8_t length);

typedef struct {
    bool angle_ok, status_ok, agc_ok, magnitude_ok;
    uint16_t raw, magnitude;
    uint8_t status, agc;
} as5600_diag_sample_t;

/* Tat ca la doc thanh ghi. Khong ghi cau hinh, khong burn OTP. */
void as5600_diag_read(as5600_diag_read_fn read_register, as5600_diag_sample_t *sample);
uint32_t as5600_diag_millidegrees(uint16_t raw);
const char *as5600_diag_status_text(const as5600_diag_sample_t *sample);

#ifdef __cplusplus
}
#endif
#endif
