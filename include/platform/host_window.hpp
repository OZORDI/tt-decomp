/**
 * host_window.hpp — the window and the end of the frame
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game: there Direct3D owns the screen. Implementations: src/platform/apple,
 * src/platform/desktop/host_window.cpp.
 */
#pragma once

#include "platform/platform.h"

#if TT_PLATFORM_XBOX360
inline void hostWindow_Update() {}
inline void hostWindow_FinishFrame() {}
inline void hostWindow_Clear() {}
#else
void hostWindow_Update();        // main thread, once per frame: window, events, show the finished frame
void hostWindow_FinishFrame();   // any thread
void hostWindow_Clear();         // any thread
#endif
