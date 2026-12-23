/**
 * crt_random.h — the random numbers of the Xbox 360 C runtime
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The game relies on results of 15 bits, which rand() of the host does not
 * guarantee.
 */
#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define XE_RAND_MAX 32767

void xe_srand(uint32_t seed);       /* @ 0x825699B8 */
int xe_rand(void);                  /* @ 0x825699E8  0..XE_RAND_MAX */

#ifdef __cplusplus
}
#endif
