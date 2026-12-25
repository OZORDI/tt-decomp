/**
 * new_memory.hpp — flags that the game never sets but reads
 * Rockstar Presents Table Tennis
 *
 * The allocator of the original fills new memory with 0xCD (FillNewMemory @ 0x821862A0), so a flag that a constructor
 * forgets is on. The memory of the host is zeroed and the flag would be off. Where the game depends on this, the
 * constructor says so with newMemory_LeaveOn. For the console the function is empty: the original has no store there.
 */
#pragma once

#include "platform/platform.h"

/** No host has a PowerPC processor: such a build shows the code of the console, also when it is made for a comparison. */
#if TT_PLATFORM_XBOX360 || defined(__powerpc__)
__attribute__((always_inline)) inline void newMemory_LeaveOn(bool& /*flag*/) {}
#else
inline void newMemory_LeaveOn(bool& flag) {
    flag = true;
}
#endif
