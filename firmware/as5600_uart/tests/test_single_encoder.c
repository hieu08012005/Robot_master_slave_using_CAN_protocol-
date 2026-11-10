#include "as5600_diag.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static unsigned calls, failures;
static uint8_t status = 0x20;

static bool read_fake(uint8_t reg, uint8_t *data, uint8_t length)
{
    const uint8_t regs[] = {0x0B, 0x0C, 0x1A, 0x1B};
    const uint8_t lengths[] = {1, 2, 1, 2};
    assert(calls < 4 && reg == regs[calls] && length == lengths[calls]);
    unsigned call = calls++;
    if (failures & (1U << call)) { data[0] = 0xAA; return false; }
    switch (reg) {
    case 0x0B: data[0] = status; break;
    case 0x0C: data[0] = 0xF4; data[1] = 0; break; /* raw=1024, mask reserved bits */
    case 0x1A: data[0] = 128; break;
    case 0x1B: data[0] = 0xF1; data[1] = 0x41; break; /* magnitude=321 */
    default: assert(0);
    }
    return true;
}

static as5600_diag_sample_t poll(void)
{
    as5600_diag_sample_t s;
    memset(&s, 0xFF, sizeof(s)); /* Every failed field must clear stale data. */
    calls = 0;
    as5600_diag_read(read_fake, &s);
    assert(calls == 4);
    return s;
}

int main(void)
{
    for (failures = 0; failures < 16; ++failures) {
        as5600_diag_sample_t s = poll();
        assert(s.status_ok == !(failures & 1U));
        assert(s.angle_ok == !(failures & 2U));
        assert(s.agc_ok == !(failures & 4U));
        assert(s.magnitude_ok == !(failures & 8U));
        assert(s.status == (s.status_ok ? 0x20 : 0));
        assert(s.raw == (s.angle_ok ? 1024 : 0));
        assert(s.agc == (s.agc_ok ? 128 : 0));
        assert(s.magnitude == (s.magnitude_ok ? 321 : 0));
        assert(strcmp(as5600_diag_status_text(&s),
                      s.status_ok ? "OK" : "STATUS_READ_ERR") == 0);
    }
    failures = 0;
    const uint8_t statuses[] = {0x20, 0x30, 0x28, 0x00, 0x38};
    const char *texts[] = {"OK", "MAG_WEAK", "MAG_STRONG", "NO_MAG", "MAG_FLAGS_CONFLICT"};
    for (unsigned i = 0; i < sizeof(statuses); ++i) {
        status = statuses[i];
        as5600_diag_sample_t s = poll();
        assert(s.angle_ok && s.raw == 1024); /* Retain diagnostic raw under warnings. */
        assert(strcmp(as5600_diag_status_text(&s), texts[i]) == 0);
    }
    assert(as5600_diag_millidegrees(0) == 0);
    assert(as5600_diag_millidegrees(1024) == 90000);
    assert(as5600_diag_millidegrees(2048) == 180000);
    assert(as5600_diag_millidegrees(3072) == 270000);
    assert(as5600_diag_millidegrees(4095) == 359912);
    as5600_diag_sample_t s;
    memset(&s, 0xFF, sizeof(s));
    as5600_diag_read(NULL, &s);
    assert(!s.angle_ok && !s.status_ok && !s.agc_ok && !s.magnitude_ok);
    assert(s.raw == 0 && s.status == 0 && s.agc == 0 && s.magnitude == 0);
    as5600_diag_read(read_fake, NULL);
    puts("PASS: single encoder registers, 16 partial-read fault combinations,");
    puts("      no stale data, magnetic flags, diagnostic raw and angle boundaries.");
    return 0;
}
