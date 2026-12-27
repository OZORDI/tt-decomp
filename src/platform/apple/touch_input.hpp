/**
 * touch_input.hpp — the way of a finger from the view of the game to a menu or to the controls for play
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. The windows of macOS and iOS give their fingers to Pass. While a person can play they go to
 * touch_controls.mm, otherwise to touch_menus.mm. A tap on the score of a match opens the pause menu. A finger stays where it
 * began. The mouse takes the same way to the menus, and in play it does nothing.
 *
 * The controls for play are only there when neither a controller nor a keyboard is connected. The keyboard of a MacBook counts.
 */
#pragma once

#include "platform/platform.h"

#if TT_PLATFORM_APPLE

#include "platform/apple/touch_controls.hpp"
#include "platform/apple/touch_surface.hpp"
#include "platform/host_input.h"

namespace touch {

/** Points of a scroll for one line of a menu. */
constexpr CGFloat kWheelLine = 30.0;

enum class Source {
    kFinger,
    kMouse,     // for menus only; in play the pointer does nothing
};

/** Puts the controls for play into the layer of the game's view. Main thread, like all functions below without a remark. */
void Attach(CALayer* layer);

/** After each change of the view. size and margins in points, scale: pixels per point. */
void LayOut(CGSize size, const Margins& margins, CGFloat scale);

void Pass(const Contact& contact, Source source);

/**
 * The mouse has moved without a button, in points of the view. Then the line below it is selected. A mouse that rests or
 * trembles selects nothing, so it leaves the selection of a controller alone.
 */
void Hover(CGPoint point);

/** The wheel or two fingers on a trackpad: so many points down, or up for less than 0. It selects another line. */
void Scroll(CGPoint point, CGFloat distance);

/** The other button of the mouse, in menus with a prompt for it. */
void GoBack();

/** Once per picture. Shows and hides the controls and moves the fingers of TT_TAPS. The game's thread. */
void Update();

/** Adds what the fingers press for this player. The game's thread. */
void AddButtons(uint32_t user, XINPUT_GAMEPAD& pad);

}  // namespace touch

#endif  // TT_PLATFORM_APPLE
