/**
 * ph_audio_lock.hpp — recursive spin lock used by the XAudio functions.
 * Private to src/physics.
 */
#pragma once

#include <stdint.h>

extern "C" {
uint32_t KeRaiseIrqlToDpcLevel(void);
void KeAcquireSpinLockAtRaisedIrql(uint32_t* spinLock);
uint32_t KeTryToAcquireSpinLockAtRaisedIrql(uint32_t* spinLock);
void KeReleaseSpinLockFromRaisedIrql(uint32_t* spinLock);
void KfLowerIrql(uint32_t irql);
}

/** The original inlines Lock and Unlock everywhere; it is 16 bytes. */
struct phAudioLock {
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
#if defined(__powerpc__)
        uint32_t owner;
        __asm__("mr %0, 13" : "=r"(owner));
        return owner;
#else
        static thread_local char token;
        return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&token));
#endif
    }
};
static_assert(sizeof(phAudioLock) == 0x10, "phAudioLock");

extern phAudioLock g_audioLock;  // @ 0x825E7870

class phAudioLockScope {
public:
    explicit phAudioLockScope(phAudioLock& lock) : m_lock(lock) { m_lock.Lock(); }
    ~phAudioLockScope() { m_lock.Unlock(); }
    phAudioLockScope(const phAudioLockScope&) = delete;
    phAudioLockScope& operator=(const phAudioLockScope&) = delete;

private:
    phAudioLock& m_lock;
};
