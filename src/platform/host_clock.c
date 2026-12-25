/**
 * host_clock.c - a clock that counts like the one of the console
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game.
 */

#include "platform/host_clock.h"

#include <time.h>

#if !TT_PLATFORM_XBOX360

enum { kNanosecondsPerSecond = 1000000000 };

uint64_t hostClock_ReadTimeBase(void)
{
#if TT_PLATFORM_APPLE
    const uint64_t now = clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
    const uint64_t seconds = now / kNanosecondsPerSecond;
    const uint64_t nanoseconds = now % kNanosecondsPerSecond;
#else
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    const uint64_t seconds = (uint64_t)now.tv_sec;
    const uint64_t nanoseconds = (uint64_t)now.tv_nsec;
#endif
    /* 49.875 MHz. Seconds on their own: the product would not fit into 64 bits after a few days. */
    return seconds * 49875000u + nanoseconds * 49875u / 1000000u;
}

#endif
