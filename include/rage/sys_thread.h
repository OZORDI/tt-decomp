/**
 * sys_thread.h — starting threads
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Starts a thread that uses the allocator of the calling thread. The stack has
 * at least 64 KB. Priority 8 is the normal one; lower numbers are more urgent.
 * `name` and `unused` have no effect. Returns the thread's id, or -1.
 * @ 0x82187FD0
 */
uint32_t rage_RegisterThread(void (*function)(void*), void* parameter, uint32_t stackSize,
                             int32_t priority, const char* name, int unused, uint32_t processor);

#ifdef __cplusplus
}
#endif
