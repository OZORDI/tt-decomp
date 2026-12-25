/**
 * touch_controls.hpp — a controller drawn on the screen of iPhone and iPad
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. It is there as long as no real controller is connected.
 */
#pragma once

#include "platform/platform.h"

#if TT_PLATFORM_IOS

#include "platform/host_input.h"

#import <UIKit/UIKit.h>

namespace touch {

/** Lies over the whole picture. First thread. */
UIView* CreateControls();

/** Adds what the fingers hold now. False if the controls are not shown. Any thread. */
bool Read(XINPUT_GAMEPAD& pad);

}  // namespace touch

#endif  // TT_PLATFORM_IOS
