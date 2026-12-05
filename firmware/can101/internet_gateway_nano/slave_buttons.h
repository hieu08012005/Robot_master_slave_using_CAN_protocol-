#pragma once
#include "protocol.h"

struct SlaveButtons {
    bool seen = false;
    uint16_t token = 0;
    uint8_t flags = 0;
    uint32_t receivedAt = 0;

    void receive(const uint8_t data[4], uint32_t now) {
        if (data[0] != PROTOCOL_VERSION || (data[3] & ~(BUTTON_ESTOP | BUTTON_PERMIT))) return;
        token = (uint16_t)data[1] | ((uint16_t)data[2] << 8);
        flags = data[3];
        receivedAt = now;
        seen = true;
    }

    bool fresh(bool hasStatus, uint16_t statusToken, uint32_t now) const {
        return seen && hasStatus && token == statusToken && now - receivedAt < 500U;
    }

    bool permitted(bool hasStatus, uint16_t statusToken, uint32_t now) const {
        return fresh(hasStatus, statusToken, now) && flags == BUTTON_PERMIT;
    }
};
