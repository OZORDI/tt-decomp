/**
 * ph_heap.hpp — the heaps of the current thread. Private to src/physics.
 */
#pragma once

#include "ph_bound_layout.hpp"
#include "platform/host_thread.h"
#include "rage/rage_allocator.h"

extern "C" void sysMemAllocator_InitMainThread();  // makes sure the thread has a heap @ 0x820C0038

/** Start of the thread-local block. */
struct phHeapSelection {
    uint32_t m_reservedAtStart;  // +0x00  purpose unknown
    uint32_t m_pCurrent;   // +0x04
    uint32_t m_pBase;      // +0x08
    int32_t  m_depth;      // +0x0C
    uint32_t m_pPrevious;  // +0x10

    /** Selects the base heap. If it is current already, only counts. */
    void EnterBase() {
        if (m_pCurrent == m_pBase) {
            m_depth++;
        } else {
            m_pPrevious = m_pCurrent;
            m_pCurrent = m_pBase;
        }
    }

    void LeaveBase() {
        if (m_depth != 0) {
            m_depth--;
        } else {
            m_pCurrent = m_pPrevious;
            m_pPrevious = 0;
        }
    }
};

inline phHeapSelection* phHeap_Selection() {
    return reinterpret_cast<phHeapSelection*>(rage_GetThreadBlock());
}

inline sysMemAllocator* phHeap_Current() {
    return phGuestPtr<sysMemAllocator>(phHeap_Selection()->m_pCurrent);
}

/** Allocates from the thread's current heap, 16-byte aligned. Returns a guest address. */
inline uint32_t phHeap_Allocate(uint32_t size) {
    sysMemAllocator_InitMainThread();
    sysMemAllocator* const heap = phHeap_Current();
    return phGuestAddress(heap->vtable->Allocate(heap, size, 16));
}

bool rage_FreeResourceMemory(void* block);  // @ 0x820F90D0, frees a block of a resource; false for other blocks

/** Size of an array; the largest number if that does not fit. */
inline uint32_t phHeap_ArraySize(uint32_t count, uint32_t elementSize) {
    return count > 0xFFFFFFFF / elementSize ? 0xFFFFFFFF : count * elementSize;
}

/** Gives a block back to the thread's current heap unless it belongs to a resource. */
inline void phHeap_Free(uint32_t block) {
    if (!rage_FreeResourceMemory(phGuestPtr(block))) {
        sysMemAllocator* const heap = phHeap_Current();
        heap->vtable->Free(heap, phGuestPtr(block));
    }
}

/** While this object exists the thread allocates from its base heap. */
class phBaseHeapScope {
public:
    phBaseHeapScope() : m_heaps(phHeap_Selection()) { m_heaps->EnterBase(); }
    ~phBaseHeapScope() { m_heaps->LeaveBase(); }

    phBaseHeapScope(const phBaseHeapScope&) = delete;
    phBaseHeapScope& operator=(const phBaseHeapScope&) = delete;

private:
    phHeapSelection* m_heaps;
};

extern uint32_t g_savedHeaps[8];  // @ 0x825EBCC0  heaps of the thread that others replace for a while
extern int32_t g_savedHeapCount;  // @ 0x825EBCE0
