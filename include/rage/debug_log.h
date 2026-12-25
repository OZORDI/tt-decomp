/**
 * debug_log.h — debug output
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/** Prints a line in a debug build. The function is empty in the shipped game. */
void rage_DebugLog(const char* format, ...);    /* @ 0x8240E6D0 */

#ifdef __cplusplus
}
#endif
