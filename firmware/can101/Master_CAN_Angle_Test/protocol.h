#ifndef ROBOT_PROTOCOL_H
#define ROBOT_PROTOCOL_H
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#ifdef __cplusplus
extern "C" {
#endif
#define CAN_STOP 0x080
#define CAN_HEARTBEAT 0x100
#define CAN_MOVE 0x200
#define CAN_TRACK 0x210
#define CAN_CAPABILITIES 0x303
#define CAN_RX_DIAGNOSTIC 0x304
#define CAN_BUTTONS 0x305
#define BUTTON_ESTOP 0x01U
#define BUTTON_PERMIT 0x02U
#define STOP_REVOKE 0x01U
#define CAN_STATUS 0x300
#define CAN_ANGLES_A 0x301
#define CAN_ANGLES_B 0x302
#define PROTOCOL_VERSION 1
#define TEXT_CAP 64
#define WIRE_CAP (TEXT_CAP+2)
#define CONTROL_TIMEOUT_MS 500U
#define ASSEMBLY_TIMEOUT_MS 150U
typedef struct { int16_t angle[8]; uint8_t delay_ms; } pose_t;
enum { RX_FAULT_NONE=0,RX_FAULT_DLC=1,RX_FAULT_ORDER=2,RX_FAULT_SIZE=3,
       RX_FAULT_SHORT=4,RX_FAULT_CRC=5,RX_FAULT_POSE=6,RX_FAULT_PART=7,RX_FAULT_BUS=8 };
typedef struct {
    uint8_t data[WIRE_CAP], len, index, sequence, last_sequence, error;
    bool active, seen;
    uint32_t started;
} assembly_t;
bool pose_valid(const pose_t *p);
size_t pose_text(const pose_t *p, char *out, size_t cap);
bool pose_parse(const uint8_t *text, size_t len, pose_t *p);
uint16_t text_crc(const uint8_t *data, size_t len);
size_t pose_packet(const pose_t *p, uint8_t *out);
void assembly_reset(assembly_t *a);
/* -1 malformed; 0 incomplete/wrong session; 1 complete valid pose. */
int assembly_feed(assembly_t *a, const uint8_t *data, uint8_t len,
                  uint16_t token, uint32_t now, pose_t *out);
bool seq_newer(uint8_t a,uint8_t b);
#ifdef __cplusplus
}
#endif
#endif
