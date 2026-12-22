/**
 * ph_heap.hpp — allocation from the thread's current heap. Private to src/physics.
 */
#pragma once

#include <stdint.h>

#include "ph_bound_layout.hpp"

extern "C" void sysMemAllocator_InitMainThread();  // makes sure the thread has a heap @ 0x820C0038
extern "C" void rage_free(void* memory);           // @ 0x820C00C0
extern uint32_t* g_sda_base;                       // thread-local storage block (r13)

namespace rage {

/** 16-byte aligned. The original has this code in every caller. */
inline void* phHeap_Allocate(uint32_t byteCount) {
    sysMemAllocator_InitMainThread();
    void* heap = phGuestPtr(phGuestPtr<uint32_t>(g_sda_base[0])[1]);
    return phGuestVCall<1, void*>(heap, byteCount, 0x10u);
}

/** Size of an array; the largest number if that does not fit. */
inline uint32_t phHeap_ArraySize(uint32_t count, uint32_t elementSize) {
    return count > 0xFFFFFFFF / elementSize ? 0xFFFFFFFF : count * elementSize;
}

} // namespace rage
