/**
 * host_input_sdl.cpp - controllers with SDL2
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game.
 */
#include "platform/platform.h"

#if TT_PLATFORM_DESKTOP

#include "platform/host_input.h"
#include "platform/host_renderer.hpp"
#include "../button_script.hpp"

#include <SDL2/SDL.h>
#include <stdio.h>

static SDL_GameController* s_controllers[kHostPadCount];    /* NULL when not connected */

static int FindPad(SDL_JoystickID id)
{
    for (int i = 0; i < kHostPadCount; ++i) {
        if (s_controllers[i] != NULL &&
            SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(s_controllers[i])) == id) {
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

    for (int i = 0; i < kHostPadCount; ++i) {
        if (s_controllers[i] != NULL &&
            !SDL_GameControllerGetAttached(s_controllers[i])) {
            SDL_GameControllerClose(s_controllers[i]);
            s_controllers[i] = NULL;
        }
    }
    for (int device = 0; device < SDL_NumJoysticks(); ++device) {
        if (!SDL_IsGameController(device) || FindPad(SDL_JoystickGetDeviceInstanceID(device)) >= 0) {
            continue;
        }
        for (int i = 0; i < kHostPadCount; ++i) {
            if (s_controllers[i] == NULL) {
                s_controllers[i] = SDL_GameControllerOpen(device);
                break;
            }
        }
    }
}

static SDL_GameController* GetController(uint32_t userIndex)
{
    UpdatePads();
    return userIndex < kHostPadCount ? s_controllers[userIndex] : NULL;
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

bool hostInput_GetPad(uint32_t user, XINPUT_GAMEPAD* pad)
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
    *pad = {};
    if (buttonScript_IsUsed()) {
        return user == 0 && buttonScript_Read(hostRenderer_GetPictureNumber(), *pad);
    }
    SDL_GameController* const controller = GetController(user);
    if (controller == NULL) {
        return false;
    }
    for (size_t i = 0; i < sizeof(kButtons) / sizeof(kButtons[0]); ++i) {
        if (SDL_GameControllerGetButton(controller, kButtons[i].m_button)) {
            pad->wButtons |= kButtons[i].m_mask;
        }
    }
    pad->bLeftTrigger = GetTrigger(controller, SDL_CONTROLLER_AXIS_TRIGGERLEFT);
    pad->bRightTrigger = GetTrigger(controller, SDL_CONTROLLER_AXIS_TRIGGERRIGHT);
    pad->sThumbLX = SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_LEFTX);
    pad->sThumbLY = GetVerticalAxis(controller, SDL_CONTROLLER_AXIS_LEFTY);
    pad->sThumbRX = SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_RIGHTX);
    pad->sThumbRY = GetVerticalAxis(controller, SDL_CONTROLLER_AXIS_RIGHTY);
    return true;
}

bool hostInput_SetRumble(uint32_t user, uint16_t lowFrequency, uint16_t highFrequency)
{
    SDL_GameController* const controller = GetController(user);
    if (controller == NULL) {
        return false;
    }
    /* SDL stops the motors after 65.5 seconds, the console never. */
    SDL_GameControllerRumble(controller, lowFrequency, highFrequency, 0xFFFF);
    return true;
}

#endif
