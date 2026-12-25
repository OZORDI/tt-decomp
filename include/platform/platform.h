/**
 * platform.h - for which system this is compiled
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. This is the only file that looks at the macros of the compiler. Exactly one of these is 1,
 * the others are 0:
 *
 *     TT_PLATFORM_XBOX360    the console. Its own libraries are used, and nothing of the host is compiled.
 *     TT_PLATFORM_MACOS
 *     TT_PLATFORM_IOS        devices and the simulator, iPadOS too
 *     TT_PLATFORM_DESKTOP    everything else: SDL2 and OpenGL
 *
 * TT_PLATFORM_APPLE is 1 for macOS and iOS. Ask with "#if TT_PLATFORM_X", never with #ifdef.
 *
 * The game itself does not ask. It calls the interfaces in this folder, which are empty for the console, and CMakeLists.txt
 * picks one implementation of each: src/platform/apple (macos, ios) or src/platform/desktop. See docs/PLATFORMS.md.
 *
 * TT_PLATFORM_PC is an old flag that the tester of the decompilation still passes, together with a PowerPC target. It means
 * nothing here.
 */
#pragma once

#if defined(__powerpc__) || defined(_M_PPCBE)      /* first: the target decides, whatever else is defined */
#define TT_PLATFORM_XBOX360 1
#elif defined(__APPLE__)
#include <TargetConditionals.h>
#if TARGET_OS_OSX
#define TT_PLATFORM_MACOS 1
#elif TARGET_OS_IOS && !TARGET_OS_MACCATALYST
#define TT_PLATFORM_IOS 1
#endif
#else
#define TT_PLATFORM_DESKTOP 1
#endif

#ifndef TT_PLATFORM_XBOX360
#define TT_PLATFORM_XBOX360 0
#endif
#ifndef TT_PLATFORM_MACOS
#define TT_PLATFORM_MACOS 0
#endif
#ifndef TT_PLATFORM_IOS
#define TT_PLATFORM_IOS 0
#endif
#ifndef TT_PLATFORM_DESKTOP
#define TT_PLATFORM_DESKTOP 0
#endif

#define TT_PLATFORM_APPLE (TT_PLATFORM_MACOS || TT_PLATFORM_IOS)

#if TT_PLATFORM_XBOX360 + TT_PLATFORM_MACOS + TT_PLATFORM_IOS + TT_PLATFORM_DESKTOP != 1
#error "platform.h: exactly one platform has to be chosen; this system is not known"
#endif

/* Letter for a register that holds a float in an asm statement, see rage::RoundedProduct. */
#if defined(__aarch64__)
#define TT_ASM_FLOAT_REGISTER "w"
#elif defined(__powerpc__)
#define TT_ASM_FLOAT_REGISTER "f"
#elif defined(__x86_64__)
#define TT_ASM_FLOAT_REGISTER "x"
#endif
