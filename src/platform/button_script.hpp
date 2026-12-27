/**
 * button_script.hpp — buttons pressed without a person, for checks
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. TT_BUTTONS="1500:start,1700:down,1750:a" presses each button at the picture with that
 * number and holds it for a tenth of a second. TT_BUTTONS="1500:a*30" holds it for 30 pictures, "1500:a*30/200" does that every 200 pictures from
 * then on.
 */
#pragma once

#include <cstdint>

#include "xam/input.h"

/** TT_BUTTONS or TT_TAPS (touch_script.hpp) is set. Then only the scripts count, and the window leaves keyboard and foreground to the user. */
bool buttonScript_IsUsed();
/** Adds the buttons that are down at this picture. False: TT_BUTTONS is not set. */
bool buttonScript_Read(uint32_t picture, XINPUT_GAMEPAD& pad);
