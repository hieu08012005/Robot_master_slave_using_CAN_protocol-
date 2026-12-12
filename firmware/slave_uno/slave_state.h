#ifndef SLAVE_STATE_H
#define SLAVE_STATE_H
#include "protocol.h"
#ifdef __cplusplus
extern "C" {
#endif
#define GRIPPER_CHANNEL 7U
typedef enum { LOCK_BOOT=1, LOCK_STOP, LOCK_TIMEOUT, LOCK_CAN, LOCK_SENSOR, LOCK_PWM } lock_reason_t;
typedef struct {
    pose_t target;
    int16_t current[8];
    /* Fractional PWM commands; current[] is the rounded legacy telemetry. */
    float position[8], start[8];
    int16_t segment_goal[8];
    uint32_t duration_ms, elapsed_ms;
    uint8_t phase; /* 0 idle, 1 synchronized arm, 3 streamed arm pose */
    bool streaming;
    uint16_t token;
    bool armed, heartbeat_seen;
    uint8_t reason,hb_seq;
    uint32_t heartbeat_at,move_at,step_at;
} slave_state_t;
void slave_init(slave_state_t *s,uint16_t token);
bool slave_lock(slave_state_t *s,uint8_t reason);
bool slave_heartbeat(slave_state_t *s,uint16_t token,uint8_t seq,uint32_t now);
bool slave_arm(slave_state_t *s,bool hardware_ok,uint32_t now);
bool slave_pose(slave_state_t *s,const pose_t *p,uint32_t now);
/* A complete validated MOVE plus fresh heartbeat can start without a button.
 * Heartbeat alone never enables PWM or restores motion. */
bool slave_accept_pose(slave_state_t *s,const pose_t *p,bool hardware_ok,uint32_t now);
bool slave_accept_track(slave_state_t *s,const pose_t *p,bool hardware_ok,uint32_t now);
bool slave_watchdog(slave_state_t *s,uint32_t now);
uint8_t slave_step(slave_state_t *s,uint32_t now);
#ifdef __cplusplus
}
#endif
#endif
