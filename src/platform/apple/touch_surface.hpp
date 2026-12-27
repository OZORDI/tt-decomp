/**
 * touch_surface.hpp — the fingers on a view
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. It knows nothing of the game, so the installer can use it before the game starts. What the
 * game does with a finger is in touch_menus.cpp.
 */
#pragma once

#include "platform/platform.h"

#if TT_PLATFORM_APPLE

#import <CoreGraphics/CoreGraphics.h>
#import <Foundation/Foundation.h>

namespace touch {

enum class Phase { kBegan, kMoved, kEnded, kCancelled };

struct Contact {
    uintptr_t m_finger;     // the same number from kBegan to kEnded or kCancelled
    Phase     m_phase;
    CGPoint   m_point;      // in the view, y down
};

}  // namespace touch

#if TT_PLATFORM_MACOS && defined(__OBJC__)

#import <AppKit/AppKit.h>

namespace touch {

/**
 * Calls `onContact` on the main thread for each finger on the screen of a touchscreen Mac, or of an iPad with Sidecar. A
 * view on top of this one that has its own surface keeps its fingers for itself. A trackpad does not count.
 */
void AddSurface(NSView* view, void (^onContact)(const Contact& contact));

/**
 * AppKit also turns a finger into events of the mouse for a view that has mouseDown: or mouseUp:. True for those: a view
 * with a surface leaves them out, or each tap would count twice.
 */
bool IsMouseFromFinger();

}  // namespace touch

#endif

#endif  // TT_PLATFORM_APPLE
