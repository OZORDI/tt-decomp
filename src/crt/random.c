/**
 * random.c — rand and srand of the C runtime
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage/crt_random.h"

/* Offset +0x14 of the runtime's data block for each thread (_getptd @ 0x8242FC68). */
static _Thread_local uint32_t s_randomState = 1;

/** xe_srand @ 0x825699B8 | size: 0x30 */
void xe_srand(uint32_t seed) {
    s_randomState = seed;
}

/** xe_rand @ 0x825699E8 | size: 0x48 */
int xe_rand(void) {
    s_randomState = s_randomState * 214013u + 2531011u;
    return (int)(s_randomState >> 16 & XE_RAND_MAX);
}
