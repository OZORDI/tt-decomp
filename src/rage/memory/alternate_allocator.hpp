/**
 * alternate_allocator.hpp — temporary switch of a thread's allocator
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#pragma once

#include <cstdint>

/**
 * While in scope, allocations come from the thread's third allocator slot
 * instead of its current one. The original does this with four words of
 * thread-local storage: +0x04 current, +0x08 alternate, +0x0C nesting count,
 * +0x10 saved current. Nothing changes when `isNeeded` is false.
 * The host build has one heap, so it has nothing to swap.
 */
class AlternateAllocatorScope {
#if defined(__powerpc__)
    struct ThreadAllocators {
        uint32_t m_unk00;
        void*    m_pCurrent;    // +0x04
        void*    m_pAlternate;  // +0x08
        int32_t  m_nesting;     // +0x0C
        void*    m_pSaved;      // +0x10
    };
    static ThreadAllocators* Get() {
        ThreadAllocators** tls;
        __asm__("mr %0,13" : "=r"(tls));
        return *tls;
    }

    const bool m_isNeeded;

public:
    explicit AlternateAllocatorScope(bool isNeeded = true) : m_isNeeded(isNeeded) {
        if (!m_isNeeded) {
            return;
        }
        ThreadAllocators* thread = Get();
        if (thread->m_pCurrent == thread->m_pAlternate) {
            thread->m_nesting++;
        } else {
            thread->m_pSaved = thread->m_pCurrent;
            thread->m_pCurrent = thread->m_pAlternate;
        }
    }
    ~AlternateAllocatorScope() {
        if (!m_isNeeded) {
            return;
        }
        ThreadAllocators* thread = Get();
        if (thread->m_nesting != 0) {
            thread->m_nesting--;
        } else {
            thread->m_pCurrent = thread->m_pSaved;
            thread->m_pSaved = nullptr;
        }
    }
#else
public:
    explicit AlternateAllocatorScope(bool isNeeded = true) { (void)isNeeded; }
    ~AlternateAllocatorScope() {}
#endif
};

/** True if the thread's current allocator builds a resource file (virtual slot 17 of the allocator). */
inline bool IsBuildingResource() {
#if defined(__powerpc__)
    struct Allocator {
        typedef bool (*Query)(Allocator*);
        Query* m_pVtable;
    };
    char** tls;
    __asm__("mr %0,13" : "=r"(tls));
    Allocator* const pAllocator = *reinterpret_cast<Allocator**>(*tls + 4);
    return pAllocator->m_pVtable[17](pAllocator);
#else
    return false;
#endif
}
