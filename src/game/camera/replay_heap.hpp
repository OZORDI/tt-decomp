/**
 * replay_heap.hpp — the heap of the replay manager
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#if defined(__powerpc__)
struct sysMemSimpleAllocator;
extern sysMemSimpleAllocator g_replayHeap;   // @ 0x826198C0
#endif

/**
 * While in scope, the thread allocates from the heap of the replay manager. The original replaces the current
 * allocator at +0x04 of the thread-local storage. The host build has one heap, so it has nothing to replace.
 */
class ReplayHeapScope {
#if defined(__powerpc__)
    static void*& GetCurrent() {
        char** tls;
        __asm__("mr %0,13" : "=r"(tls));
        return *reinterpret_cast<void**>(*tls + 4);
    }

    void* const m_pPrevious;

public:
    ReplayHeapScope() : m_pPrevious(GetCurrent()) { GetCurrent() = &g_replayHeap; }
    ~ReplayHeapScope() { GetCurrent() = m_pPrevious; }

    /** Free bytes, from virtual slot 5 of the allocator. */
    uint32_t GetMemoryAvailable() const {
        typedef uint32_t (*Query)(void* pAllocator);
        void* const pAllocator = GetCurrent();
        return (*static_cast<Query**>(pAllocator))[5](pAllocator);
    }
#else
public:
    ReplayHeapScope() {}
    ~ReplayHeapScope() {}

    uint32_t GetMemoryAvailable() const { return 0; }
#endif
    ReplayHeapScope(const ReplayHeapScope&) = delete;
};
