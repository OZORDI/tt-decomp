/**
 * xaudio_lock.hpp — recursive spin lock used by the XAudio functions.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <stdint.h>

#include "platform/host_thread.h"

extern "C" {
uint32_t KeRaiseIrqlToDpcLevel(void);
void KeAcquireSpinLockAtRaisedIrql(uint32_t* spinLock);
uint32_t KeTryToAcquireSpinLockAtRaisedIrql(uint32_t* spinLock);
void KeReleaseSpinLockFromRaisedIrql(uint32_t* spinLock);
void KfLowerIrql(uint32_t irql);
}

/** The original inlines Lock and Unlock everywhere; it is 16 bytes. */
struct xaudSpinLock {
    uint32_t m_spinLock;  // +0x0
    int32_t  m_depth;     // +0x4
    uint32_t m_owner;     // +0x8 — r13 of the owner, which is per hardware thread
    uint8_t  m_oldIrql;   // +0xC

    void Lock() {
        const uint32_t oldIrql = KeRaiseIrqlToDpcLevel();
        const uint32_t self = CurrentOwner();
        if (m_depth == 0 || m_owner != self) {
            KeAcquireSpinLockAtRaisedIrql(&m_spinLock);
            m_owner = self;
            m_oldIrql = static_cast<uint8_t>(oldIrql);
        }
        m_depth++;
    }

    /** Returns false, with nothing changed, if another thread holds the lock. */
    bool TryLock() {
        const uint32_t oldIrql = KeRaiseIrqlToDpcLevel();
        const uint32_t self = CurrentOwner();
        if (m_depth == 0 || m_owner != self) {
            if (static_cast<uint8_t>(KeTryToAcquireSpinLockAtRaisedIrql(&m_spinLock)) == 0) {
                KfLowerIrql(oldIrql);
                return false;
            }
            m_owner = self;
            m_oldIrql = static_cast<uint8_t>(oldIrql);
        }
        m_depth++;
        return true;
    }

    void Unlock() {
        if (m_depth == 0 || m_owner != CurrentOwner() || --m_depth != 0) {
            return;
        }
        const uint8_t oldIrql = m_oldIrql;
        m_oldIrql = 0;
        m_owner = 0;
        KeReleaseSpinLockFromRaisedIrql(&m_spinLock);
        KfLowerIrql(oldIrql);
    }

private:
    static uint32_t CurrentOwner() {
        return rage_GetThreadNumber();
    }
};
static_assert(sizeof(xaudSpinLock) == 0x10, "xaudSpinLock");

extern xaudSpinLock g_audioLock;  // @ 0x825E7870  xaudSpinLock

class xaudSpinLockScope {
public:
    explicit xaudSpinLockScope(xaudSpinLock& lock) : m_lock(lock) { m_lock.Lock(); }
    ~xaudSpinLockScope() { m_lock.Unlock(); }
    xaudSpinLockScope(const xaudSpinLockScope&) = delete;
    xaudSpinLockScope& operator=(const xaudSpinLockScope&) = delete;

private:
    xaudSpinLock& m_lock;
};

/** A critical section of the XAudio library, which is an object there. */
struct xaudCriticalSection {
    uint32_t m_pVtable;     // +0x00
    uint32_t m_section[7];  // +0x04  RTL_CRITICAL_SECTION
};

extern xaudCriticalSection g_audioCriticalSection;  // @ 0x825B2320  guest vtable, then the critical section
