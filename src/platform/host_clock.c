/**
 * host_clock.c - a clock that counts like the one of the console
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game.
 */

#include "platform/host_clock.h"

#include <stdatomic.h>
#include <time.h>

#if !TT_PLATFORM_XBOX360

enum { kNanosecondsPerSecond = 1000000000 };

static const uint64_t kTicksPerSecond = 49875000u;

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
    const uint64_t ticks = seconds * kTicksPerSecond + nanoseconds * 49875u / 1000000u;
    /* The console counts from when it is turned on. The game adds that time to its clock, a float, which becomes too coarse for
       single pictures after some hours. So the program counts from its own start, as if the console had been on for a second. */
    static _Atomic uint64_t s_start = 0;
    uint64_t start = 0;
    if (atomic_compare_exchange_strong(&s_start, &start, ticks - kTicksPerSecond)) {
        start = ticks - kTicksPerSecond;
    }
    return ticks - start;
}

#endif
