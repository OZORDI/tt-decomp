/**
 * alternate_allocator.hpp — temporary switch of a thread's allocator
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#pragma once

#include <cstdint>

/** The start of the thread-local storage: which allocator the thread uses. The host build has one heap. */
class ThreadAllocators {
#if defined(__powerpc__)
    void*    m_pDefault;    // +0x00  named by its use: what the thread was given (sys_thread.cpp)
    void*    m_pCurrent;    // +0x04
    void*    m_pAlternate;  // +0x08
    int32_t  m_nesting;     // +0x0C
    void*    m_pSaved;      // +0x10

    static ThreadAllocators* Get() {
        ThreadAllocators** tls;
        __asm__("mr %0,13" : "=r"(tls));
        return *tls;
    }

public:
    static void SelectAlternate() {
        ThreadAllocators* thread = Get();
        if (thread->m_pCurrent == thread->m_pAlternate) {
            thread->m_nesting++;
        } else {
            thread->m_pSaved = thread->m_pCurrent;
            thread->m_pCurrent = thread->m_pAlternate;
        }
    }
    static void Restore() {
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
    static void SelectAlternate() {}
    static void Restore() {}
#endif
};

/**
 * While in scope, allocations come from the thread's third allocator slot
 * instead of its current one. Nothing changes when `isNeeded` is false.
 */
class AlternateAllocatorScope {
    const bool m_isNeeded;

public:
    explicit AlternateAllocatorScope(bool isNeeded = true) : m_isNeeded(isNeeded) {
        if (m_isNeeded) {
            ThreadAllocators::SelectAlternate();
        }
    }
    ~AlternateAllocatorScope() {
        if (m_isNeeded) {
            ThreadAllocators::Restore();
        }
    }
};

/** The usual allocator again, for a part of what an AlternateAllocatorScope encloses. */
class UsualAllocatorScope {
public:
    UsualAllocatorScope() { ThreadAllocators::Restore(); }
    ~UsualAllocatorScope() { ThreadAllocators::SelectAlternate(); }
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
