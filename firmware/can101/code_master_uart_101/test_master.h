#ifndef ANGLE_TEST_MASTER_H
#define ANGLE_TEST_MASTER_H
#include "protocol.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef enum { TEST_LOCKED,TEST_STARTING,TEST_RUNNING } test_mode_t;
typedef enum {
    TEST_NO_FAULT=0,TEST_BOOT,TEST_USER_STOP,TEST_STATUS_TIMEOUT,TEST_SESSION_CHANGED,
    TEST_SLAVE_LOCKED,TEST_SLAVE_FAULT,TEST_CAN_FAULT,TEST_INTERNAL_FAULT
} test_reason_t;
typedef enum { TEST_SEND_STOP=1,TEST_SEND_HEARTBEAT,TEST_SEND_FRAGMENT } test_send_t;
typedef struct {
    uint16_t id;
    uint8_t data[8],length;
    test_send_t kind;
} test_frame_t;
typedef struct {
    test_mode_t mode;
    test_reason_t reason;
    bool has_status,slave_armed,pwm_ok,abort_motion,external_pose;
    uint16_t token;
    uint8_t slave_reason,slave_error,accepted_seq,hb_seq,move_seq,profile_step;
    uint8_t pose_period_ms;
    uint32_t status_at,step_at,stop_at,hb_at,move_at,fragment_at,packet_at;
    pose_t target;
    uint8_t packet[WIRE_CAP],packet_len,packet_offset,packet_index;
} test_master_t;
bool test_profile_pose(uint8_t step,pose_t *pose);
bool test_profile_valid(void);
void test_master_init(test_master_t *s,uint32_t now);
bool test_master_status(test_master_t *s,const uint8_t data[8],uint32_t now);
bool test_master_start(test_master_t *s,uint32_t now);
void test_master_stop(test_master_t *s,test_reason_t reason);
bool test_master_next(test_master_t *s,uint32_t now,test_frame_t *out);
void test_master_sent(test_master_t *s,const test_frame_t *frame,uint32_t now);
const char *test_mode_name(test_mode_t mode);
#ifdef __cplusplus
}
#endif
#endif
