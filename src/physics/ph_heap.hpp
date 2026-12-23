/**
 * ph_heap.hpp — the heaps of the current thread. Private to src/physics.
 */
#pragma once

#include "ph_bound_layout.hpp"

extern "C" void sysMemAllocator_InitMainThread();  // makes sure the thread has a heap @ 0x820C0038
extern "C" uint32_t* g_sda_base;                   // thread-local storage block (r13)

/** Start of the thread-local block. */
struct phHeapSelection {
    uint32_t m_unk00;      // +0x00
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
    return phGuestPtr<phHeapSelection>(g_sda_base[0]);
}

/** Allocates from the thread's current heap, 16-byte aligned. Returns a guest address. */
inline uint32_t phHeap_Allocate(uint32_t size) {
    sysMemAllocator_InitMainThread();
    return phGuestVCall<1, uint32_t>(phGuestPtr<void>(phHeap_Selection()->m_pCurrent), size, 0x10u);
}

extern "C" void rage_free(void* memory);             // @ 0x820C00C0
extern "C" uint8_t rage_FindSingleton(void* block);  // @ 0x820F90D0, whether the address registry owns a block

/** Size of an array; the largest number if that does not fit. */
inline uint32_t phHeap_ArraySize(uint32_t count, uint32_t elementSize) {
    return count > 0xFFFFFFFF / elementSize ? 0xFFFFFFFF : count * elementSize;
}

/** Gives a block back to the thread's current heap unless the address registry owns it. */
inline void phHeap_Free(uint32_t block) {
    if (rage_FindSingleton(phGuestPtr(block)) == 0) {
        phGuestVCall<2>(phGuestPtr<void>(phHeap_Selection()->m_pCurrent), block);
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
