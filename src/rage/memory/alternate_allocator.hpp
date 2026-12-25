/**
 * alternate_allocator.hpp — temporary switch of a thread's allocator
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#pragma once

#include <cstdint>

#include "platform/host_thread.h"
#include "rage/rage_allocator.h"

/** The start of the thread-local storage: which allocator the thread uses. */
class ThreadAllocators {
    uint32_t m_pDefault;    // +0x00  named by its use: what the thread was given (sys_thread.cpp)
    uint32_t m_pCurrent;    // +0x04
    uint32_t m_pAlternate;  // +0x08
    int32_t  m_nesting;     // +0x0C
    uint32_t m_pSaved;      // +0x10

    static ThreadAllocators* Get() { return reinterpret_cast<ThreadAllocators*>(rage_GetThreadBlock()); }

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
            thread->m_pSaved = 0;
        }
    }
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

/** True if the thread's current allocator builds a resource file. */
inline bool IsBuildingResource() {
    sysMemAllocator* const allocator = rage_GetThreadAllocator();
    return allocator->vtable->IsBuildingResource(allocator);
}
