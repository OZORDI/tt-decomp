/**
 * critical_section.hpp — lock and scoped lock
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "xam/kernel.h"

class CriticalSection {
public:
    CriticalSection() { RtlInitializeCriticalSection(&m_section); }
    void Enter() { RtlEnterCriticalSection(&m_section); }
    void Leave() { RtlLeaveCriticalSection(&m_section); }

private:
    RTL_CRITICAL_SECTION m_section;
};

/** Holds a lock until the end of the scope, unless Unlock comes first. */
class CriticalSectionLock {
public:
    explicit CriticalSectionLock(CriticalSection& section) : m_section(section) { Lock(); }
    ~CriticalSectionLock() {
        if (m_isLocked) {
            Unlock();
        }
    }
    CriticalSectionLock(const CriticalSectionLock&) = delete;
    CriticalSectionLock& operator=(const CriticalSectionLock&) = delete;

    /** @ 0x821880D0 | size: 0x60 */
    void Lock() {
        if (!m_isLocked) {
            m_section.Enter();
        }
        m_isLocked = true;
    }
    /** @ 0x82188130 | size: 0x60 */
    void Unlock() {
        if (m_isLocked) {
            m_section.Leave();
        }
        m_isLocked = false;
    }

private:
    bool m_isLocked = false;        // +0x00
    CriticalSection& m_section;     // +0x04
};
