/**
 * host_touch.hpp — fingers on the menus and in play
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game, which knows only controllers. A host with a touchscreen has to know what lies under a
 * finger: it looks at each Flash movie as it is drawn. The answers reach the game as buttons, through host_input.h.
 * Implementation: src/platform/apple/touch_menus.mm and host_input.mm.
 */
#pragma once

#include "platform/platform.h"

namespace rage {
class swfCONTEXT;
}

#if TT_PLATFORM_APPLE
/** After a movie is drawn and while nobody else changes it. Later movies lie over earlier ones. */
void hostTouch_SeeMovie(rage::swfCONTEXT& movie);
/**
 * True once for each swipe on the screen. The right stick of this controller then shows a new push, also if it has not been
 * in the middle: a finger does not have to be lifted for the next swipe.
 */
bool hostTouch_TakeNewSwipe(int controller);
#else
inline void hostTouch_SeeMovie(rage::swfCONTEXT&) {}
inline bool hostTouch_TakeNewSwipe(int) { return false; }
#endif
