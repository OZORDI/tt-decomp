/**
 * app_window.hpp — the window for screens of the system that open over the game
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. In the file that makes the window.
 */
#pragma once

#include "platform/platform.h"

#if TT_PLATFORM_MACOS
/** Ends the program between two pictures, as the red button of the window does. */
void appWindow_Quit();
#endif

#if defined(__OBJC__)

#if TT_PLATFORM_MACOS
#import <AppKit/AppKit.h>
using AppWindow = NSWindow;
using AppViewController = NSViewController;
#elif TT_PLATFORM_IOS
#import <UIKit/UIKit.h>
using AppWindow = UIWindow;
using AppViewController = UIViewController;
#endif

/** Main thread. Nil if there is no window yet. */
AppWindow* appWindow_Get();

#if TT_PLATFORM_MACOS
/** Makes the window of the game if it is not there. Nil if this Mac cannot show it. */
AppWindow* appWindow_Open();
/** Handles what has happened, after waiting this long at most. Ends the program if the player has closed the window. */
void appWindow_PollEvents(double seconds);
#endif

#endif  // __OBJC__
