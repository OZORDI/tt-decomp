/**
 * touch_controls.hpp — what the fingers do in play, and what is drawn for them
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. For iPhone, iPad and Macs with a touchscreen. touch_input.mm decides when it is there.
 */
#pragma once

#include "platform/platform.h"

#if TT_PLATFORM_APPLE

#include "platform/apple/touch_surface.hpp"
#include "platform/host_input.h"

#import <QuartzCore/QuartzCore.h>

namespace touch {

/** Points at the edges of a view where nothing should lie: rounded corners, the camera, the bar of the system. */
struct Margins {
    CGFloat m_left, m_top, m_right, m_bottom;
};

namespace controls {

/** Lies over the whole picture; hidden at first. Main thread, like all functions below without a remark. */
CALayer* Create();

/** size and margins in points of the view, scale: pixels per point. */
void LayOut(CGSize size, const Margins& margins, CGFloat scale);

/** Fades in or out. Fingers count from the first moment on, and no longer when it goes. */
void Show(bool isShown);

void Pass(const Contact& contact);

/** Adds what the fingers hold now. The game's thread, like all functions below. */
void Read(XINPUT_GAMEPAD& pad);

/** Nothing is held any more. Show(false) follows. */
void LetGo();

/** True once for each swipe that Read has given to the game. */
bool TakeNewSwipe();

/** The swipe of now is long enough that it cannot become a soft shot. */
bool IsFullSwipe();

/** meter: 0 to 1. The buttons show what can be used. */
void ShowFocus(float meter, bool isOnFire);

}  // namespace controls
}  // namespace touch

#endif  // TT_PLATFORM_APPLE
