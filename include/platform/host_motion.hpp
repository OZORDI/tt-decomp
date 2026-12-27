/**
 * host_motion.hpp — swings with a flick of the controller or a swipe on the screen
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. Implementation: src/platform/apple/host_input.mm. See docs/apple/MOTION_CONTROLS.md.
 */
#pragma once

#include "platform/platform.h"

#if TT_PLATFORM_APPLE
/**
 * The right stick of this controller shows a flick or a long swipe and not the thumb. These are always meant as full ones, so
 * the game does not have to wait whether the stick comes back.
 */
bool hostMotion_IsFlick(int controller);
#else
inline bool hostMotion_IsFlick(int) { return false; }
#endif
