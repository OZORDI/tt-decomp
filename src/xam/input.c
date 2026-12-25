/**
 * input.c - Xbox 360 controller and user imports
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

void* XamNotifyCreateListener(uint64_t qwAreas, uint32_t dwMaxVersion)
{
    (void)qwAreas;
    (void)dwMaxVersion;
    return NULL;
}

/** XNotifyCreateListener @ 0x825670A8 | size: 0x8 */
void* XNotifyCreateListener(uint64_t qwAreas)
{
    return XamNotifyCreateListener(qwAreas, 0);
}

int32_t XNotifyGetNext(void* hListener, uint32_t dwMsgFilter, uint32_t* pdwId, uint32_t* pParam)
{
    (void)hListener;
    (void)dwMsgFilter;
    (void)pdwId;
    (void)pParam;
    return 0;
}

static uint32_t FailScreen(const char* function)
{
    fprintf(stderr, "[XAM] %s is not implemented\n", function);
    return ERROR_FUNCTION_FAILED;
}

uint32_t XamShowSigninUI(uint32_t cPanes, uint32_t dwFlags)
{
    (void)cPanes;
    (void)dwFlags;
    return FailScreen(__func__);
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

/* ── Users ───────────────────────────────────────────────────────────────── */

static int IsSignedIn(uint32_t userIndex)
{
    return userIndex == 0;
}

uint32_t XamUserGetXUID(uint32_t dwUserIndex, uint32_t dwTypes, uint64_t* pXuid)
{
    (void)dwTypes;
    if (dwUserIndex >= kUserCount || pXuid == NULL) {
        return ERROR_INVALID_PARAMETER;
    }
    /* Ids of local users start with 0xE. */
    *pXuid = IsSignedIn(dwUserIndex) ? 0xE000000000000001ull : 0;
    return IsSignedIn(dwUserIndex) ? ERROR_SUCCESS : ERROR_NO_SUCH_USER;
}

uint32_t XamUserGetSigninState(uint32_t dwUserIndex)
{
    return IsSignedIn(dwUserIndex) ? eXUserSigninState_SignedInLocally
                                   : eXUserSigninState_NotSignedIn;
}

uint32_t XamUserGetName(uint32_t dwUserIndex, char* pchName, uint32_t cchName)
{
    if (dwUserIndex >= kUserCount || pchName == NULL || cchName == 0) {
        return ERROR_INVALID_PARAMETER;
    }
    const char* const name = IsSignedIn(dwUserIndex) ? "Player1" : "";
    uint32_t length = 0;
    for (; name[length] != '\0' && length + 1 < cchName; ++length) {
        pchName[length] = name[length];
    }
    pchName[length] = '\0';
    return IsSignedIn(dwUserIndex) ? ERROR_SUCCESS : ERROR_NO_SUCH_USER;
}

uint32_t XamUserCheckPrivilege(uint32_t dwUserIndex, uint32_t dwPrivilege, int32_t* pfResult)
{
    (void)dwUserIndex;
    (void)dwPrivilege;
    *pfResult = 0;
    return ERROR_NOT_LOGGED_ON;
}
