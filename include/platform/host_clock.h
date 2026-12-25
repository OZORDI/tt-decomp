/**
 * host_clock.h - the clock of the processor
 * Rockstar Presents Table Tennis
 *
 * On the console it is a register that counts at 49.875 MHz. The host counts at the same rate.
 */
#pragma once

#include <stdint.h>

#include "platform/platform.h"

#ifdef __cplusplus
extern "C" {
#endif

#if TT_PLATFORM_XBOX360
static inline uint64_t hostClock_ReadTimeBase(void)
{
    return __builtin_ppc_get_timebase();
}
#else
/** Never runs backwards. On Apple's systems it stands still while the device sleeps. */
uint64_t hostClock_ReadTimeBase(void);
#endif

#ifdef __cplusplus
}
#endif
