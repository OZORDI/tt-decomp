/**
 * host_thread.h - the part of the thread-local storage of the console that names the heap of a thread
 * Rockstar Presents Table Tennis
 *
 * On the console word 0 of what the register r13 points to is the address of the block. The host has one such
 * block for each thread, with a heap in it from the start that takes its memory from host_heap.c.
 */
#pragma once

#include <stdint.h>

#include "platform/host_address.h"

#ifdef __cplusplus
extern "C" {
#endif

enum {
    kThreadCurrentHeap = 1,     /* addresses of a sysMemAllocator, see rage/rage_allocator.h */
    kThreadBaseHeap = 2,
    kThreadBlockWords = 5       /* the other words belong to phHeapSelection in physics/ph_heap.hpp */
};

#if TT_PLATFORM_XBOX360
static inline uint32_t* rage_GetThreadBlock(void)
{
    uint32_t** threadData;
    __asm__("mr %0,13" : "=r"(threadData));
    return *threadData;
}

/** A number that no other running thread has, and never 0. */
static inline uint32_t rage_GetThreadNumber(void)
{
    uint32_t threadData;
    __asm__("mr %0,13" : "=r"(threadData));
    return threadData;
}
#else
uint32_t* rage_GetThreadBlock(void);
uint32_t rage_GetThreadNumber(void);
#endif

#ifdef __cplusplus
}
#endif
