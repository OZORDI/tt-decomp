/**
 * input.c - Xbox 360 controllers and screens of the system
 * Rockstar Presents Table Tennis
 *
 * See include/xam/input.h. The controllers come from platform/host_input.h.
 */

#include "xam/input.h"

#include "platform/host_input.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

enum { kUserCount = kHostPadCount };

/* ── Controllers ─────────────────────────────────────────────────────────── */

static struct {
    bool m_isConnected;
    XINPUT_STATE m_state;
} s_pads[kUserCount];

uint32_t XamInputGetState(uint32_t dwUserIndex, uint32_t dwFlags, XINPUT_STATE* pState)
{
    (void)dwFlags;

    XINPUT_GAMEPAD pad;
    if (dwUserIndex >= kUserCount) {
        return ERROR_DEVICE_NOT_CONNECTED;
    }
    const bool wasConnected = s_pads[dwUserIndex].m_isConnected;
    s_pads[dwUserIndex].m_isConnected = hostInput_GetPad(dwUserIndex, &pad);
    if (!s_pads[dwUserIndex].m_isConnected) {
        return ERROR_DEVICE_NOT_CONNECTED;
    }
    XINPUT_STATE* const state = &s_pads[dwUserIndex].m_state;
    if (!wasConnected) {
        memset(state, 0, sizeof(*state));
    }
    if (memcmp(&state->Gamepad, &pad, sizeof(pad)) != 0) {
        state->Gamepad = pad;
        ++state->dwPacketNumber;
    }
    if (pState != NULL) {       /* NULL asks only whether it is connected */
        *pState = *state;
    }
    return ERROR_SUCCESS;
}

uint32_t XamInputSetState(uint32_t dwUserIndex, uint32_t dwFlags,
                          const XINPUT_VIBRATION* pVibration, uint32_t dwReserved1, uint32_t dwReserved2,
                          uint32_t dwReserved3)
{
    (void)dwFlags;
    (void)dwReserved1;
    (void)dwReserved2;
    (void)dwReserved3;

    if (dwUserIndex >= kUserCount ||
        !hostInput_SetRumble(dwUserIndex, pVibration->wLeftMotorSpeed, pVibration->wRightMotorSpeed)) {
        return ERROR_DEVICE_NOT_CONNECTED;
    }
    return ERROR_SUCCESS;
}

/* ── System ──────────────────────────────────────────────────────────────── */

uint32_t XamGetSystemVersion(void)
{
    return 2u << 28 | 17559u << 8;      /* 2.0.17559.0, a late release */
}

static uint32_t FailScreen(const char* function)
{
    fprintf(stderr, "[XAM] %s is not implemented\n", function);
    return ERROR_FUNCTION_FAILED;
}

uint32_t XamShowFriendsUI(uint32_t dwUserIndex)
{
    (void)dwUserIndex;
    return FailScreen(__func__);
}

uint32_t XamShowGamerCardUIForXUID(uint32_t dwUserIndex, uint64_t xuid)
{
    (void)dwUserIndex;
    (void)xuid;
    return FailScreen(__func__);
}

uint32_t XamShowAchievementsUI(uint32_t dwUserIndex)
{
    (void)dwUserIndex;
    return FailScreen(__func__);
}

uint32_t XamShowPlayerReviewUI(uint32_t dwUserIndex, uint64_t xuid)
{
    (void)dwUserIndex;
    (void)xuid;
    return FailScreen(__func__);
}

uint32_t XamShowDirtyDiscErrorUI(uint32_t dwUserIndex)
{
    (void)dwUserIndex;
    return FailScreen(__func__);
}
