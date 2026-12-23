/**
 * host_log.h - messages of the host build about what it does not do
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game.
 */
#pragma once

#include <stdio.h>

/** Says once, on the error output, that the function it is in does not do its work. `what` names the work. */
#define HOST_NOT_IMPLEMENTED(what)                                                              \
    do {                                                                                        \
        static int s_wasReported = 0;                                                           \
        if (!__atomic_exchange_n(&s_wasReported, 1, __ATOMIC_RELAXED)) {                        \
            fprintf(stderr, "[host] not implemented: %s (%s)\n", __func__, what);               \
        }                                                                                       \
    } while (0)
