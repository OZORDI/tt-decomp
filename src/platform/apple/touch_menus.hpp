/**
 * touch_menus.hpp — fingers and the mouse on the menus of the game
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. For macOS and iOS, see touch_input.hpp for the way that a finger takes.
 */
#pragma once

#include "platform/platform.h"

#if TT_PLATFORM_APPLE

#include "platform/apple/touch_surface.hpp"
#include "platform/host_input.h"

namespace touch::menus {

/**
 * A finger or a click in pixels of the game's screen of 1280 x 720. reach: so far beside a target it still counts, in the same pixels.
 * Any thread.
 */
void Pass(const Contact& contact, double reach, bool isMouse);

/** The mouse has moved to this place: the line below it is selected. The same pixels; any thread, like the next two. */
void Hover(CGPoint point);

/** Selects a line farther down, or up for less than 0, in the list below this place. */
void Step(CGPoint point, int lines);

/** As the prompt "back" does it, where it is seen. Not in a dialog: there the same button can be an answer. */
void GoBack();

/** Once per picture, when all its movies are drawn: decides what the fingers do. */
void FinishPicture();

/**
 * A point of the game's screen is on the score of one of the players or of a drill, or not farther beside it than reach. Not
 * while something lies over the match. Any thread.
 */
bool IsOnScore(CGPoint point, double reach);

/** As START does it. Any thread. */
void OpenPause();

/** Adds the buttons that fingers have pressed for this player. The game's thread. */
void AddPresses(uint32_t user, XINPUT_GAMEPAD& pad);

}  // namespace touch::menus

#endif  // TT_PLATFORM_APPLE
