/**
 * pointer_rest.hpp — a pointer that hides while the mouse rests on a view
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. It knows nothing of the game, so the installer can use it before the game starts. Only for
 * macOS: iPadOS decides by itself how long its pointer is seen.
 */
#pragma once

#include "platform/platform.h"

#if TT_PLATFORM_MACOS && defined(__OBJC__)

#import <AppKit/AppKit.h>

namespace pointer {

/**
 * The pointer goes when it has rested on this view for a moment, and comes back when the mouse moves. It stays where it could
 * be needed: beside the view, over the title bar or something that lies on the view, while another app or window has the keys,
 * and while a button of the mouse is held. Once for each view; it needs nothing from the view and ends with it.
 */
void HideAtRest(NSView* view);

}  // namespace pointer

#endif
