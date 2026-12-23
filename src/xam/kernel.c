/**
 * kernel.c - thread local storage, time, strings and status codes
 * Rockstar Presents Table Tennis
 *
 * See include/xam/kernel.h. Events, threads and locks are in kernel_sync.c,
 * memory in kernel_memory.c.
 */

#include "xam/kernel.h"

#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* ── Thread local storage ────────────────────────────────────────────────── */

enum { kTlsSlotCount = 64 };

static struct {
    pthread_key_t m_key;
    uint8_t m_bAllocated;
} s_tlsSlots[kTlsSlotCount];
static pthread_mutex_t s_tlsMutex = PTHREAD_MUTEX_INITIALIZER;

uint32_t KeTlsAlloc(void)
{
    uint32_t index = 0xFFFFFFFFu;

    pthread_mutex_lock(&s_tlsMutex);
    for (uint32_t i = 0; i < kTlsSlotCount; ++i) {
        if (!s_tlsSlots[i].m_bAllocated) {
            if (pthread_key_create(&s_tlsSlots[i].m_key, NULL) == 0) {
                s_tlsSlots[i].m_bAllocated = 1;
                index = i;
            }
            break;
        }
    }
    pthread_mutex_unlock(&s_tlsMutex);
    return index;
}

uint32_t KeTlsFree(uint32_t dwTlsIndex)
{
    uint32_t bFreed = 0;

    pthread_mutex_lock(&s_tlsMutex);
    if (dwTlsIndex < kTlsSlotCount && s_tlsSlots[dwTlsIndex].m_bAllocated) {
        pthread_key_delete(s_tlsSlots[dwTlsIndex].m_key);
        s_tlsSlots[dwTlsIndex].m_bAllocated = 0;
        bFreed = 1;
    }
    pthread_mutex_unlock(&s_tlsMutex);
    return bFreed;
}

void* KeTlsGetValue(uint32_t dwTlsIndex)
{
    if (dwTlsIndex >= kTlsSlotCount || !s_tlsSlots[dwTlsIndex].m_bAllocated) {
        return NULL;
    }
    return pthread_getspecific(s_tlsSlots[dwTlsIndex].m_key);
}

uint32_t KeTlsSetValue(uint32_t dwTlsIndex, void* lpTlsValue)
{
    if (dwTlsIndex >= kTlsSlotCount || !s_tlsSlots[dwTlsIndex].m_bAllocated) {
        return 0;
    }
    return pthread_setspecific(s_tlsSlots[dwTlsIndex].m_key, lpTlsValue) == 0;
}

/* ── Time ────────────────────────────────────────────────────────────────── */

void KeQuerySystemTime(LARGE_INTEGER* CurrentTime)
{
    const int64_t kUnixEpoch = 116444736000000000LL;   /* 1970 in 100 ns since 1601 */
    struct timespec now;

    clock_gettime(CLOCK_REALTIME, &now);
    *CurrentTime = kUnixEpoch + (int64_t)now.tv_sec * 10000000LL + now.tv_nsec / 100;
}

uint64_t KeQueryPerformanceFrequency(void)
{
    return 1000000000ULL;
}

uint64_t KeQueryPerformanceCounter(void)
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (uint64_t)now.tv_sec * 1000000000ULL + (uint64_t)now.tv_nsec;
}

/* ── Strings and errors ──────────────────────────────────────────────────── */

void RtlInitAnsiString(ANSI_STRING* DestinationString, const char* SourceString)
{
    size_t length = 0;

    if (SourceString != NULL) {
        length = strlen(SourceString);
        if (length > 0xFFFE) {
            length = 0xFFFE;
        }
    }
    DestinationString->Length = (uint16_t)length;
    DestinationString->MaximumLength = (uint16_t)(SourceString != NULL ? length + 1 : 0);
    DestinationString->Buffer = (char*)SourceString;
}

uint32_t RtlNtStatusToDosError(NTSTATUS Status)
{
    static const struct { uint32_t m_status, m_error; } kErrors[] = {
        { STATUS_SUCCESS,           0 },
        { STATUS_TIMEOUT,           1460 },   /* ERROR_TIMEOUT */
        { STATUS_PENDING,           997 },    /* ERROR_IO_PENDING */
        { 0xC0000001u,              31 },     /* unsuccessful: ERROR_GEN_FAILURE */
        { STATUS_NOT_IMPLEMENTED,   1 },      /* ERROR_INVALID_FUNCTION */
        { STATUS_INVALID_HANDLE,    6 },      /* ERROR_INVALID_HANDLE */
        { STATUS_INVALID_PARAMETER, 87 },     /* ERROR_INVALID_PARAMETER */
        { 0xC000000Fu,              2 },      /* no such file: ERROR_FILE_NOT_FOUND */
        { 0x80000006u,              18 },     /* ERROR_NO_MORE_FILES */
        { 0xC0000011u,              38 },     /* end of file: ERROR_HANDLE_EOF */
        { 0xC000003Au,              3 },      /* ERROR_PATH_NOT_FOUND */
        { 0xC000007Fu,              112 },    /* ERROR_DISK_FULL */
        { 0xC00000BAu,              5 },      /* file is a directory: ERROR_ACCESS_DENIED */
        { 0xC0000101u,              145 },    /* ERROR_DIR_NOT_EMPTY */
        { 0xC0000010u,              1 },      /* bad device request: ERROR_INVALID_FUNCTION */
        { STATUS_NO_MEMORY,         8 },      /* ERROR_NOT_ENOUGH_MEMORY */
        { 0xC0000022u,              5 },      /* ERROR_ACCESS_DENIED */
        { 0xC0000034u,              2 },      /* name not found: ERROR_FILE_NOT_FOUND */
        { 0xC0000035u,              183 },    /* name collision: ERROR_ALREADY_EXISTS */
        { STATUS_SEMAPHORE_LIMIT_EXCEEDED, 298 },   /* ERROR_TOO_MANY_POSTS */
        { 0xC000009Au,              1450 },   /* ERROR_NO_SYSTEM_RESOURCES */
        { 0xC00000BBu,              50 },     /* ERROR_NOT_SUPPORTED */
    };

    for (size_t i = 0; i < sizeof(kErrors) / sizeof(kErrors[0]); ++i) {
        if (kErrors[i].m_status == (uint32_t)Status) {
            return kErrors[i].m_error;
        }
    }
    return 317;   /* ERROR_MR_MID_NOT_FOUND, what Windows gives for unknown codes */
}

void DbgBreakPoint(void)
{
    __builtin_trap();
}

void* RtlImageXexHeaderField(void* XexHeaderBase, uint32_t ImageField)
{
    (void)XexHeaderBase;
    (void)ImageField;
    return NULL;
}
