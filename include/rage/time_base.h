/**
 * rage/time_base.h — The clock of the processor
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <stdint.h>
#if !defined(__powerpc__)
#include <time.h>
#endif

/** Milliseconds of one tick: the clock of the console runs at 49.875 MHz. @ 0x8202D9A4 */
#define TIME_BASE_MILLISECONDS 2.0050125e-05f

/** Seconds of one tick. @ 0x8202D998 */
#define TIME_BASE_SECONDS 2.00501251e-08f

/** The time base register (mftb), or a host clock that counts at the same rate. */
static inline uint64_t ReadTimeBase(void) {
#if defined(__powerpc__)
    return __builtin_ppc_get_timebase();
#else
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (uint64_t)now.tv_sec * 49875000u + (uint64_t)now.tv_nsec * 49875u / 1000000u;
#endif
}
