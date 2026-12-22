/**
 * crt_init.c - Microsoft C runtime internals, implemented with the host library
 * Rockstar Presents Table Tennis (Xbox 360)
 *
 * The bodies here are host replacements, not translations. Where the original
 * does something that the host has already done, the comment says so.
 */

#include "crt/crt_internal.h"

#include <errno.h>
#include <limits.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdlib.h>

/* ── Lock table ────────────────────────────────────────────────────────────
 * The original has 36 critical sections in a table at 0x825B0F70 (8 bytes per
 * entry: pointer, kind). Critical sections can be entered again by the thread
 * that holds them, and _doexit depends on that, so these are recursive. */

enum { kCrtLockCount = 36 };

static pthread_mutex_t s_crtLocks[kCrtLockCount];
static pthread_once_t  s_crtLocksOnce = PTHREAD_ONCE_INIT;

static void CrtLocks_Create(void)
{
    pthread_mutexattr_t attributes;
    pthread_mutexattr_init(&attributes);
    pthread_mutexattr_settype(&attributes, PTHREAD_MUTEX_RECURSIVE);
    for (int i = 0; i < kCrtLockCount; ++i) {
        pthread_mutex_init(&s_crtLocks[i], &attributes);
    }
    pthread_mutexattr_destroy(&attributes);
}

/** _crt_spinlock_acquire @ 0x82433F58 | size: 0x60 - the CRT's _lock. */
void _crt_spinlock_acquire(int index)
{
    if (index < 0 || index >= kCrtLockCount) {
        return;
    }
    pthread_once(&s_crtLocksOnce, CrtLocks_Create);
    pthread_mutex_lock(&s_crtLocks[index]);
}

/** _crt_spinlock_release @ 0x82433DF8 | size: 0x14 - the CRT's _unlock. */
void _crt_spinlock_release(int index)
{
    if (index < 0 || index >= kCrtLockCount) {
        return;
    }
    pthread_once(&s_crtLocksOnce, CrtLocks_Create);
    pthread_mutex_unlock(&s_crtLocks[index]);
}

/** __cinit_impl @ 0x82433D00 | size: 0x84 - creates the locks. Returns 1. */
int __cinit_impl(void)
{
    pthread_once(&s_crtLocksOnce, CrtLocks_Create);
    return 1;
}

/**
 * _tls_dtor_cleanup @ 0x82433D88 | size: 0x68
 *
 * The original deletes the locks. They are kept here because other threads may
 * still be running; the host frees them when the process ends.
 */
void _tls_dtor_cleanup(void)
{
}

/* ── Per-thread data ───────────────────────────────────────────────────── */

/**
 * _crt_tls_fiber_setup @ 0x82566B78 | size: 0x0C
 *
 * GetCurrentThreadId. It sets nothing up; the name is wrong. The value is a
 * number, returned as a pointer because that is how callers declare it. It is
 * never 0 and fits in 32 bits.
 */
void* _crt_tls_fiber_setup(void)
{
    static atomic_uint s_nextThreadId = 1;
    static _Thread_local uint32_t s_threadId = 0;

    if (s_threadId == 0) {
        s_threadId = atomic_fetch_add(&s_nextThreadId, 1u);
    }
    return (void*)(uintptr_t)s_threadId;
}

/**
 * _crt_tls_callback @ 0x82434090 | size: 0x64
 *
 * Called when a thread starts (1) or ends (0). The original calls a hook for
 * each case, both of which are empty functions in this game, and frees the
 * thread's CRT data at the end. The host library manages its own.
 */
void _crt_tls_callback(int isStarting)
{
    (void)isStarting;
}

/**
 * _crt_fiber_destroy @ 0x8242FCA8 | size: 0xB0
 *
 * Frees a thread's CRT data. The original also frees seven buffers that library
 * functions attach to it; nothing in this program does that.
 */
void _crt_fiber_destroy(void* threadData)
{
    free(threadData);
}

/* ── Memory ────────────────────────────────────────────────────────────── */

/** _heap_init_impl @ 0x8242C1E8 | size: 0xD8 - malloc needs no set-up. */
int _heap_init_impl(void)
{
    return 1;
}

/** _calloc_crt @ 0x82433FB8 | size: 0xD8 - an empty request gets one byte. */
void* _calloc_crt(size_t count, size_t size)
{
    if (count == 0 || size == 0) {
        return calloc(1, 1);
    }
    return calloc(count, size);
}

/** _realloc_crt @ 0x82433650 - the CRT's realloc. */
void* _realloc_crt(void* block, size_t newSize)
{
    return realloc(block, newSize);
}

/* ── Strings ───────────────────────────────────────────────────────────── */

/**
 * _xe_strcpyn_10 @ 0x82432120 | size: 0x0C
 *
 * atoi: strtol(text, NULL, 10). It copies nothing; the name comes from
 * misreading the base as a length. A 64-bit result is returned because one
 * caller stores it in a pointer variable.
 */
int64_t _xe_strcpyn_10(const char* text)
{
    const int savedErrno = errno;
    const long value = strtol(text, NULL, 10);
    errno = savedErrno;

    /* long has 32 bits on the console, and strtol stops at its limits. */
    if (value > INT32_MAX) {
        return INT32_MAX;
    }
    if (value < INT32_MIN) {
        return INT32_MIN;
    }
    return value;
}

/**
 * _stricmp @ 0x82433A40 | size: 0x54
 *
 * Compares without regard to the case of A..Z. Unlike rage_stricmp it gives
 * '=' and a final 's' no special meaning. Accepting NULL is an addition; the
 * original would crash.
 */
int _stricmp(const char* a, const char* b)
{
    if (a == NULL || b == NULL) {
        return (a != NULL) - (b != NULL);
    }

    for (;;) {
        int left  = (unsigned char)*a++;
        int right = (unsigned char)*b++;
        if (right == 0) {
            return left;
        }
        if (left >= 'A' && left <= 'Z') {
            left |= 0x20;
        }
        if (right >= 'A' && right <= 'Z') {
            right |= 0x20;
        }
        if (left != right) {
            return left - right;
        }
    }
}

/* ── Kernel variables that the game imports ────────────────────────────── */

const char* __imp_ExLoadedCommandLine = NULL;   /* @ 0x820008D4 */
void*       __imp_ExThreadObjectType = NULL;    /* @ 0x82000900 */
