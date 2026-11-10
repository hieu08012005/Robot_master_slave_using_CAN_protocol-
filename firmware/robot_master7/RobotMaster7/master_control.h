#ifndef MASTER_CONTROL_H
#define MASTER_CONTROL_H
#include "as5600.h"
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef enum { MASTER_ZERO, MASTER_RUN, MASTER_FAULT } master_mode_t;
typedef struct {
    master_mode_t mode;
    uint16_t anchor[7], zero[7];
    int32_t sums[7];
    unsigned count;
    int pose[8], sent[8];
    uint32_t last_sample, sent_at, wait_ms;
    bool sampled, has_sent;
} master_control_t;
void master_init(master_control_t *m);
void master_sample(master_control_t *m, const as5600_sample_t s[7], uint32_t now);
bool master_rearm(master_control_t *m, const as5600_sample_t s[7], uint32_t now);
void master_watchdog(master_control_t *m, uint32_t now);
size_t master_frame(const master_control_t *m, uint32_t now, int next[8], char *out, size_t cap);
void master_sent(master_control_t *m, const int next[8], uint32_t now);
#ifdef __cplusplus
}
#endif
#endif
