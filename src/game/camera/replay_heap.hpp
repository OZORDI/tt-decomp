/**
 * replay_heap.hpp — the heap of the replay manager
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "platform/host_heap.h"
#include "platform/host_thread.h"
#include "rage/rage_allocator.h"

struct sysMemSimpleAllocator;
extern sysMemSimpleAllocator g_replayHeap;   // @ 0x826198C0  not used where the heap is unlimited

/** While in scope, the thread allocates from the heap of the replay manager. */
class ReplayHeapScope {
    const uint32_t m_previous;

public:
    ReplayHeapScope() : m_previous(rage_GetThreadBlock()[kThreadCurrentHeap]) {
        if constexpr (!HOST_HEAP_IS_UNLIMITED) {
            rage_GetThreadBlock()[kThreadCurrentHeap] = HostAddress(&g_replayHeap);
        }
    }
    ~ReplayHeapScope() { rage_GetThreadBlock()[kThreadCurrentHeap] = m_previous; }
    ReplayHeapScope(const ReplayHeapScope&) = delete;

    /** Free bytes. */
    uint32_t GetMemoryAvailable() const {
        sysMemAllocator* const allocator = rage_GetThreadAllocator();
        return allocator->vtable->GetMemoryAvailable(allocator);
    }
};
