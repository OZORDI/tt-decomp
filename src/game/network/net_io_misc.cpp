/**
 * net_io_misc.cpp — small helpers shared by the network code
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include <cstdint>

#include "game/pong_network_io.hpp"
#include "rage/debug_log.h"

/**
 * GetPlayerID @ 0x8225E408 | size: 0x78
 *
 * Player that an animation message is addressed to: 0 or 1, or -1 when the low
 * five bits of the byte at +2 name neither.
 */
int GetPlayerID(void* message, uint32_t reportError) {
    const uint8_t target = static_cast<const uint8_t*>(message)[2] & 0x1F;
    if (target == 1) {
        return 0;
    }
    if (target == 2) {
        return 1;
    }
    if (reportError != 0) {
        rage_DebugLog("GetPlayerID - msg tgt not player 0 ^ 1!");
    }
    return -1;
}

extern "C" int Message_GetPlayerID(void* message, uint32_t reportError) {
    return GetPlayerID(message, reportError);
}
