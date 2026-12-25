/**
 * host_cache.h - the cache of the processor, as far as other hardware reads the memory behind it
 * Rockstar Presents Table Tennis
 *
 * The GPU of the console reads the memory, not the cache. On the host the graphics library takes care of that.
 */
#pragma once

#include <stdint.h>

#include "platform/host_address.h"

/** Writes changed lines of this memory back. At least one line, also for size 0. */
static inline void hostCache_WriteBack(const void* memory, uint32_t size)
{
#if TT_PLATFORM_XBOX360
    const uint32_t kLineSize = 128;
    const uint32_t last = (HostAddress(memory) + size - 1) & ~(kLineSize - 1);
    uint32_t line = HostAddress(memory) & ~(kLineSize - 1);
    do {
        __asm__ volatile("dcbst 0,%0" : : "r"(line));
        line += kLineSize;
    } while (line <= last);
#else
    (void)memory;
    (void)size;
#endif
}
