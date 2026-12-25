/**
 * overlapped.h - ends operations that the caller expects to go on in the background
 * Rockstar Presents Table Tennis
 */

#pragma once

#include <stddef.h>

#include "xam/content.h"
#include "xam/kernel.h"

/**
 * The host does such work at once. With an XOVERLAPPED the caller must still be told that it was only started, and
 * finds the outcome in there; without one the error is the answer.
 */
static inline uint32_t FinishOverlapped(XOVERLAPPED* overlapped, uint32_t error, uint32_t result)
{
    if (overlapped == NULL) {
        return error;
    }
    overlapped->InternalHigh = result;
    overlapped->dwExtendedError = error == 0 ? 0 : 0x80070000u | error;    /* HRESULT_FROM_WIN32 */
    overlapped->InternalLow = error;
    if (overlapped->hEvent != NULL) {
        NtSetEvent(overlapped->hEvent, NULL);
    }
    return kErrorIoPending;
}
