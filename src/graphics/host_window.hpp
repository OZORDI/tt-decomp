/**
 * host_window.hpp — Window and OpenGL context of the PC build
 */
#pragma once

#if defined(TT_PLATFORM_PC) && !defined(__powerpc__)
void hostWindow_Init();          // once; later calls do nothing
void hostWindow_PollAndSwap();   // events, and show the frame
void hostWindow_Clear();
#else
inline void hostWindow_Init() {}
inline void hostWindow_PollAndSwap() {}
inline void hostWindow_Clear() {}
#endif
