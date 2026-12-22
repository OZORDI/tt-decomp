/**
 * input.c - Xbox 360 controller and user imports on SDL2
 * Rockstar Presents Table Tennis
 *
 * See include/xam/input.h.
 */

#include "xam/input.h"

#include <SDL2/SDL.h>
#include <stdio.h>
#include <string.h>

enum { kUserCount = 4 };

/* ── Controllers ─────────────────────────────────────────────────────────── */

static struct {
    SDL_GameController* m_pController;      /* NULL when not connected */
    XINPUT_STATE m_state;
} s_pads[kUserCount];

static int FindPad(SDL_JoystickID id)
{
    for (int i = 0; i < kUserCount; ++i) {
        if (s_pads[i].m_pController != NULL &&
            SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(s_pads[i].m_pController)) == id) {
            return i;
        }
    }
    return -1;
}

/** Drops controllers that are gone and gives new ones to the first free user. */
static void UpdatePads(void)
{
    if (!SDL_WasInit(SDL_INIT_GAMECONTROLLER)) {
        static int s_bFailed = 0;
        if (s_bFailed || SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER) < 0) {
            if (!s_bFailed) {
                fprintf(stderr, "[INPUT] no controllers: %s\n", SDL_GetError());
            }
            s_bFailed = 1;
            return;
        }
    }
    SDL_GameControllerUpdate();

    for (int i = 0; i < kUserCount; ++i) {
        if (s_pads[i].m_pController != NULL &&
            !SDL_GameControllerGetAttached(s_pads[i].m_pController)) {
            SDL_GameControllerClose(s_pads[i].m_pController);
            s_pads[i].m_pController = NULL;
        }
    }
    for (int device = 0; device < SDL_NumJoysticks(); ++device) {
        if (!SDL_IsGameController(device) || FindPad(SDL_JoystickGetDeviceInstanceID(device)) >= 0) {
            continue;
        }
        for (int i = 0; i < kUserCount; ++i) {
            if (s_pads[i].m_pController == NULL) {
                s_pads[i].m_pController = SDL_GameControllerOpen(device);
                memset(&s_pads[i].m_state, 0, sizeof(s_pads[i].m_state));
                break;
            }
        }
    }
}

static SDL_GameController* GetController(uint32_t userIndex)
{
    UpdatePads();
    return userIndex < kUserCount ? s_pads[userIndex].m_pController : NULL;
}

static uint8_t GetTrigger(SDL_GameController* controller, SDL_GameControllerAxis axis)
{
    const int value = SDL_GameControllerGetAxis(controller, axis);      /* 0 to 32767 */
    return (uint8_t)(value > 0 ? value * 255 / 32767 : 0);
}

/** Up is positive on the console and negative in SDL. */
static int16_t GetVerticalAxis(SDL_GameController* controller, SDL_GameControllerAxis axis)
{
    return (int16_t)~SDL_GameControllerGetAxis(controller, axis);
}

uint32_t XamInputGetState(uint32_t dwUserIndex, uint32_t dwFlags, XINPUT_STATE* pState)
{
    static const struct { SDL_GameControllerButton m_button; uint16_t m_mask; } kButtons[] = {
        { SDL_CONTROLLER_BUTTON_DPAD_UP,       XINPUT_GAMEPAD_DPAD_UP },
        { SDL_CONTROLLER_BUTTON_DPAD_DOWN,     XINPUT_GAMEPAD_DPAD_DOWN },
        { SDL_CONTROLLER_BUTTON_DPAD_LEFT,     XINPUT_GAMEPAD_DPAD_LEFT },
        { SDL_CONTROLLER_BUTTON_DPAD_RIGHT,    XINPUT_GAMEPAD_DPAD_RIGHT },
        { SDL_CONTROLLER_BUTTON_START,         XINPUT_GAMEPAD_START },
        { SDL_CONTROLLER_BUTTON_BACK,          XINPUT_GAMEPAD_BACK },
        { SDL_CONTROLLER_BUTTON_LEFTSTICK,     XINPUT_GAMEPAD_LEFT_THUMB },
        { SDL_CONTROLLER_BUTTON_RIGHTSTICK,    XINPUT_GAMEPAD_RIGHT_THUMB },
        { SDL_CONTROLLER_BUTTON_LEFTSHOULDER,  XINPUT_GAMEPAD_LEFT_SHOULDER },
        { SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, XINPUT_GAMEPAD_RIGHT_SHOULDER },
        { SDL_CONTROLLER_BUTTON_A,             XINPUT_GAMEPAD_A },
        { SDL_CONTROLLER_BUTTON_B,             XINPUT_GAMEPAD_B },
        { SDL_CONTROLLER_BUTTON_X,             XINPUT_GAMEPAD_X },
        { SDL_CONTROLLER_BUTTON_Y,             XINPUT_GAMEPAD_Y },
    };
    (void)dwFlags;

    SDL_GameController* const controller = GetController(dwUserIndex);
    if (controller == NULL) {
        return ERROR_DEVICE_NOT_CONNECTED;
    }

    XINPUT_GAMEPAD pad = {0};
    for (size_t i = 0; i < sizeof(kButtons) / sizeof(kButtons[0]); ++i) {
        if (SDL_GameControllerGetButton(controller, kButtons[i].m_button)) {
            pad.wButtons |= kButtons[i].m_mask;
        }
    }
    pad.bLeftTrigger = GetTrigger(controller, SDL_CONTROLLER_AXIS_TRIGGERLEFT);
    pad.bRightTrigger = GetTrigger(controller, SDL_CONTROLLER_AXIS_TRIGGERRIGHT);
    pad.sThumbLX = SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_LEFTX);
    pad.sThumbLY = GetVerticalAxis(controller, SDL_CONTROLLER_AXIS_LEFTY);
    pad.sThumbRX = SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_RIGHTX);
    pad.sThumbRY = GetVerticalAxis(controller, SDL_CONTROLLER_AXIS_RIGHTY);

    XINPUT_STATE* const state = &s_pads[dwUserIndex].m_state;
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
                          const XINPUT_VIBRATION* pVibration, uint32_t dwUnk6, uint32_t dwUnk7,
                          uint32_t dwUnk8)
{
    (void)dwFlags;
    (void)dwUnk6;
    (void)dwUnk7;
    (void)dwUnk8;

    SDL_GameController* const controller = GetController(dwUserIndex);
    if (controller == NULL) {
        return ERROR_DEVICE_NOT_CONNECTED;
    }
    /* SDL stops the motors after 65.5 seconds, the console never. A controller
     * without motors is no error on the console. */
    SDL_GameControllerRumble(controller, pVibration->wLeftMotorSpeed,
                             pVibration->wRightMotorSpeed, 0xFFFF);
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

uint32_t XamShowDeviceSelectorUI(uint32_t dwUserIndex, uint32_t dwContentType,
                                 uint32_t dwContentFlags, uint64_t qwTotalRequested,
                                 void* pDeviceID)
{
    (void)dwUserIndex;
    (void)dwContentType;
    (void)dwContentFlags;
    (void)qwTotalRequested;
    (void)pDeviceID;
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

uint32_t XamUserGetName(uint32_t dwUserIndex, uint16_t* pchName, uint32_t cchName)
{
    if (dwUserIndex >= kUserCount || pchName == NULL || cchName == 0) {
        return ERROR_INVALID_PARAMETER;
    }
    const char* const name = IsSignedIn(dwUserIndex) ? "Player1" : "";
    uint32_t length = 0;
    for (; name[length] != '\0' && length + 1 < cchName; ++length) {
        pchName[length] = (uint8_t)name[length];
    }
    pchName[length] = 0;
    return IsSignedIn(dwUserIndex) ? ERROR_SUCCESS : ERROR_NO_SUCH_USER;
}

uint32_t XamUserCheckPrivilege(uint32_t dwUserIndex, uint32_t dwPrivilege, int32_t* pfResult)
{
    (void)dwUserIndex;
    (void)dwPrivilege;
    *pfResult = 0;
    return ERROR_NOT_LOGGED_ON;
}
