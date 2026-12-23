/**
 * rage/spin_lock.h — Locks that wait without giving up the processor
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Takes a lock that is 0 when free. Waits longer after each failure. @ 0x82187D90 */
void sysSpinLock_Enter(uint32_t* lock);

/** Inlined in the original. */
static inline void sysSpinLock_Leave(uint32_t* lock) {
    __sync_synchronize();
    *lock = 0;
}

/** A lock its owner can take several times. */
typedef struct sysRecursiveLock {
    uint32_t m_owner;               /* +0x00  thread id, 0xFFFFFFFF when free */
    int32_t  m_depth;               /* +0x04 */
    uint32_t m_isTaken;             /* +0x08  spin lock */
} sysRecursiveLock;

void sysRecursiveLock_Enter(sysRecursiveLock* lock);     /* @ 0x82187E48 */
/** Returns false if another thread holds the lock. @ 0x82187EA8 */
bool sysRecursiveLock_TryEnter(sysRecursiveLock* lock);

/** Inlined in the original. */
static inline void sysRecursiveLock_Leave(sysRecursiveLock* lock) {
    if (--lock->m_depth == 0) {
        lock->m_owner = 0xFFFFFFFFu;
        sysSpinLock_Leave(&lock->m_isTaken);
    }
}

#ifdef __cplusplus
}
#endif
