#ifndef ANGLE_TEST_CONFIG_H
#define ANGLE_TEST_CONFIG_H
#define TEST_CAN_CS 10
#define TEST_CAN_MOSI 11
#define TEST_CAN_SCK 12
#define TEST_CAN_MISO 13
#define TEST_UART_TX 43
#define TEST_UART_RX 44
#define TEST_JOINT_DEG 10
#define TEST_GRIPPER_DEG 5
#define TEST_STEP_DELAY_MS 40
#define TEST_AUTO_START_ON_BOOT 1
#define TEST_AUTO_START_WAIT_MS 3000U
#define TEST_HOLD_MS 3000U
#define TEST_POSE_MS 100U
#define TEST_HEARTBEAT_MS 100U
#define TEST_FRAGMENT_MS 3U
#define TEST_PACKET_TIMEOUT_MS 100U
#define TEST_STOP_MS 50U
#define TEST_PROFILE_STEPS 28U
#if TEST_JOINT_DEG < 1 || TEST_JOINT_DEG > 10 || TEST_GRIPPER_DEG < 1 || TEST_GRIPPER_DEG > 5
#error "Keep this diagnostic at joints 1..10 degrees and gripper 1..5 degrees"
#endif
#if TEST_STEP_DELAY_MS < 5 || TEST_STEP_DELAY_MS > 40 || TEST_HOLD_MS < 1000
#error "Invalid slave interpolation/profile timing"
#endif
#endif
