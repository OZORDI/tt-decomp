/**
 * host_window.hpp — Window and OpenGL context of the PC build
 */
#pragma once

#if defined(TT_PLATFORM_PC) && !defined(__powerpc__)
void hostWindow_Update();        // main thread, once per frame: window, events, show the finished frame
void hostWindow_FinishFrame();   // any thread
void hostWindow_Clear();         // any thread
#else
inline void hostWindow_Update() {}
inline void hostWindow_FinishFrame() {}
inline void hostWindow_Clear() {}
#endif
