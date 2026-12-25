/**
 * spin_lock.c — Locks that wait without giving up the processor
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage/spin_lock.h"

extern void* GetCurrentThreadId(void);      /* @ 0x82566B78 (was _crt_tls_fiber_setup)  GetCurrentThreadId */

/** sysSpinLock_Enter @ 0x82187D90 | size: 0xB8 */
void sysSpinLock_Enter(uint32_t* lock)
{
    uint32_t delay = 8;
    while (__sync_val_compare_and_swap(lock, 0u, 1u) == 1u) {
        for (volatile uint32_t i = 0; i < delay; i = i + 1) {
        }
        if (delay < 0x4000) {
            delay <<= 1;
        }
    }
    __sync_synchronize();
}

/** sysRecursiveLock_Enter @ 0x82187E48 | size: 0x5C */
void sysRecursiveLock_Enter(sysRecursiveLock* lock)
{
    const uint32_t threadId = (uint32_t)(uintptr_t)GetCurrentThreadId();
    if (threadId != lock->m_owner) {
        sysSpinLock_Enter(&lock->m_isTaken);
        lock->m_owner = threadId;
    }
    ++lock->m_depth;
}

/** sysRecursiveLock_TryEnter @ 0x82187EA8 | size: 0xB8 */
bool sysRecursiveLock_TryEnter(sysRecursiveLock* lock)
{
    const uint32_t threadId = (uint32_t)(uintptr_t)GetCurrentThreadId();
    if (lock->m_owner != threadId) {
        if (!__sync_bool_compare_and_swap(&lock->m_isTaken, 0u, 1u)) {
            return false;
        }
        lock->m_owner = threadId;
    }
    ++lock->m_depth;
    return true;
}
