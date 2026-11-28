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
    int pose[8];
    uint32_t last_sample;
    bool sampled;
    float gripper_scale;
} master_control_t;
void master_init(master_control_t *m);
void master_sample(master_control_t *m, const as5600_sample_t s[7], uint32_t now);
bool master_rearm(master_control_t *m, const as5600_sample_t s[7], uint32_t now);
void master_watchdog(master_control_t *m, uint32_t now);
bool master_set_gripper_scale(master_control_t *m, float scale);
bool master_parse_gripper_scale(const char *command, size_t length, uint16_t *scale_x100);
#ifdef __cplusplus
}
#endif
#endif
