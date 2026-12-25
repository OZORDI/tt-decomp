/**
 * rage/grc_setup_types.h — the compiler intrinsic that reads the time base
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once
#include <stdint.h>
#include <stddef.h>
#include "time_base.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The time base register, by the name of the compiler intrinsic. */
static inline uint64_t __mftb(void) { return ReadTimeBase(); }

#ifdef __cplusplus
} // extern "C"
#endif
