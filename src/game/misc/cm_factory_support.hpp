/**
 * cm_factory_support.hpp — Allocation shared by the operator factories
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#pragma once

#include <stddef.h>
#include <stdint.h>

#include <new>

typedef void* (*AllocFn)(void* self, uint32_t size, uint32_t alignment);

extern "C" void sysMemAllocator_InitMainThread(void);    // @ 0x820C0038
extern "C" uint32_t* g_sda_base;                         // thread-local storage block (r13)

/** Allocates from the current thread's heap with 16-byte alignment. */
static inline void* cmOperatorCtor_Allocate(uint32_t size) {
    sysMemAllocator_InitMainThread();
    uint32_t* const threadData = reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(g_sda_base[0]));
    void* const allocator = reinterpret_cast<void*>(static_cast<uintptr_t>(threadData[1]));
    void** const vtable = *static_cast<void***>(allocator);
    return reinterpret_cast<AllocFn>(vtable[1])(allocator, size, 16);
}

template <typename T>
static inline void* cmCreateOperator() {
    static_assert(alignof(T) <= 16, "the heap aligns to 16 bytes");
    void* const memory = cmOperatorCtor_Allocate(sizeof(T));
    return memory != nullptr ? new (memory) T : nullptr;
}
