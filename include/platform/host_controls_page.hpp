/**
 * host_controls_page.hpp — the line Motion Controls in the game options of the main menu and of the pause menu
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game: the controller of the console has no motion sensors.
 * Implementation: src/platform/apple/controls_page.cpp.
 */
#pragma once

#include "platform/platform.h"

namespace rage {
class swfCONTEXT;
}

#if TT_PLATFORM_APPLE
/**
 * Once per frame, with the movie locked, after it has read its buttons. page: a state of the movie, FE_... or
 * hudPause::PAGE_...; language: as in gdOptionsValues.
 */
void hostControlsPage_UpdateFrontEnd(rage::swfCONTEXT& movie, int page, int language);
void hostControlsPage_UpdatePause(rage::swfCONTEXT& movie, int page, int language);
#else
inline void hostControlsPage_UpdateFrontEnd(rage::swfCONTEXT&, int, int) {}
inline void hostControlsPage_UpdatePause(rage::swfCONTEXT&, int, int) {}
#endif
