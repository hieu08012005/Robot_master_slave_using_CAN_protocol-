#ifndef PC_PROTOCOL_H
#define PC_PROTOCOL_H
#include "protocol.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef enum { PC_HB, PC_START, PC_MOVE, PC_GRIP_SCALE, PC_TRACK, PC_ZERO_MASTER, PC_RUN_NOTICE, PC_RESUME } pc_op_t;
typedef enum { PC_ENCODER, PC_MANUAL, PC_AUTO, PC_RECORD_HOLD, PC_RECORD_FOLLOW, PC_PLAYBACK, PC_SOURCE, PC_HOME } pc_mode_t;
typedef struct { uint32_t boot,epoch,seq; pc_op_t op; pc_mode_t mode; pose_t pose; uint16_t gripper_scale_x100; } pc_command_t;
bool pc_parse(const char *line,pc_command_t *out);
bool pc_newer(uint32_t seq,uint32_t last);
#ifdef __cplusplus
}
#endif
#endif
