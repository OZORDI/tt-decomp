/**
 * host_graphics_page.hpp — a page with graphics settings in the options of the main menu
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game: the console has one screen size and one chip, so there is nothing to choose.
 * Implementation: src/platform/apple/graphics_page.cpp.
 */
#pragma once

#include "platform/platform.h"

namespace rage {
class swfCONTEXT;
}

#if TT_PLATFORM_APPLE
/**
 * Once per frame, with the movie of the main menu locked. page: a state of the movie, FE_...; language: as in
 * gdOptionsValues. True while the page is open; to the movie it is the page of the audio options. On macOS it also adds the
 * line Quit Game to the main menu.
 */
bool hostGraphicsPage_Update(rage::swfCONTEXT& movie, int page, int language);
#else
inline bool hostGraphicsPage_Update(rage::swfCONTEXT&, int, int) { return false; }
#endif
