/**
 * cm_factory_support.hpp — Allocation shared by the operator factories
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#pragma once

#include <stddef.h>
#include <stdint.h>

#include <new>

#include "platform/host_address.h"
#include "platform/host_thread.h"

typedef void* (*AllocFn)(void* self, uint32_t size, uint32_t alignment);

extern "C" void sysMemAllocator_InitMainThread(void);    // @ 0x820C0038

/** Allocates from the current thread's heap with 16-byte alignment. */
static inline void* cmOperatorCtor_Allocate(uint32_t size) {
    sysMemAllocator_InitMainThread();
    uint32_t* const threadData = rage_GetThreadBlock();
    void* const allocator = HostPointer(threadData[1]);
    void** const vtable = *static_cast<void***>(allocator);
    return reinterpret_cast<AllocFn>(vtable[1])(allocator, size, 16);
}

template <typename T>
static inline void* cmCreateOperator() {
    static_assert(alignof(T) <= 16, "the heap aligns to 16 bytes");
    void* const memory = cmOperatorCtor_Allocate(sizeof(T));
    return memory != nullptr ? new (memory) T : nullptr;
}
