/**
 * lists.h - lists of the online service that the game reads with XEnumerate
 * Rockstar Presents Table Tennis
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "xam/content.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * XamEnumerate for a list of this file: friends, achievements, or rows of a leaderboard. All of them are read at once. False
 * if the handle is not one of them.
 */
bool LiveList_Enumerate(void* enumerator, void* buffer, uint32_t bufferSize, uint32_t* itemCount, XOVERLAPPED* overlapped,
                        uint32_t* error);

#ifdef __cplusplus
}
#endif
