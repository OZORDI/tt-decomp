/**
 * host_input.h - the controllers of the host
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. src/xam/input.c, which stands for XInput, is the only user.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "xam/input.h"

#ifdef __cplusplus
extern "C" {
#endif

enum { kHostPadCount = 4 };

/** What the player holds down now. False: nothing is connected for this player. `user` is below kHostPadCount. */
bool hostInput_GetPad(uint32_t user, XINPUT_GAMEPAD* pad);
/** Sets both motors until the next call. A controller without motors is no error. False: nothing is connected. */
bool hostInput_SetRumble(uint32_t user, uint16_t lowFrequency, uint16_t highFrequency);

#ifdef __cplusplus
}
#endif
