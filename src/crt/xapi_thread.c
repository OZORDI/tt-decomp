/**
 * xapi_thread.c - Win32 calls for events, waiting, threads and time
 * Rockstar Presents Table Tennis (Xbox 360)
 *
 * Part of the console's XAPI library. See xam/xapi.h.
 */

#include "xam/xapi.h"

#include "crt/crt_internal.h"
#include "xam/kernel.h"

#include <stddef.h>
#include <string.h>

void game_CrtFatalExit_thunk(int32_t status);   /* status -> last error @ 0x8242BF10 */
void _initterm_e(int isStarting);               /* thread start and end hooks @ 0x8242C118 */

extern void* __imp_ExThreadObjectType;          /* @ 0x82000900 */

/** What the BOOL functions do with the kernel's answer. */
static int32_t ReportStatus(NTSTATUS status)
{
    if (status < 0) {
        game_CrtFatalExit_thunk(status);
        return 0;
    }
    return 1;
}

/* ── Events and semaphores ─────────────────────────────────────────────── */

/**
 * InitNamedObject @ 0x82568D48 | size: 0x58
 *
 * Fills in the attributes of an object that is opened if there already is one
 * with this name.
 */
static const OBJECT_ATTRIBUTES* InitNamedObject(OBJECT_ATTRIBUTES* attributes, ANSI_STRING* string,
                                                const char* name)
{
    enum { kNamedObjects = -4, kOpenIf = 0x80 };

    RtlInitAnsiString(string, name);
    attributes->ObjectName    = string;
    attributes->RootDirectory = (HANDLE)(intptr_t)kNamedObjects;
    attributes->Attributes    = kOpenIf;
    return attributes;
}

/** The handle of a new object, or NULL. */
static void* ReportNewObject(NTSTATUS status, HANDLE handle)
{
    enum { kNameExists = 0x40000000, kErrorAlreadyExists = 0xB7 };

    if (status < 0) {
        game_CrtFatalExit_thunk(status);
        return NULL;
    }
    Crt_SetLastError(status == kNameExists ? kErrorAlreadyExists : 0);
    return handle;
}

/** xam_CreateEvent @ 0x82566C88 | size: 0xA0 */
void* xam_CreateEvent(void* attributes, int manualReset, int initialState, const char* name)
{
    (void)attributes;

    HANDLE handle;
    ANSI_STRING string;
    OBJECT_ATTRIBUTES object;
    const NTSTATUS status =
        NtCreateEvent(&handle, name != NULL ? InitNamedObject(&object, &string, name) : NULL,
                      manualReset ? NotificationEvent : SynchronizationEvent, (uint8_t)initialState);
    return ReportNewObject(status, handle);
}

/** CreateSemaphoreA @ 0x82566D28 (was xam_6D28_g) | size: 0x98 */
void* CreateSemaphoreA(void* attributes, int32_t initialCount, int32_t maximumCount, const char* name)
{
    (void)attributes;

    HANDLE handle;
    ANSI_STRING string;
    OBJECT_ATTRIBUTES object;
    const NTSTATUS status =
        NtCreateSemaphore(&handle, name != NULL ? InitNamedObject(&object, &string, name) : NULL,
                          initialCount, maximumCount);
    return ReportNewObject(status, handle);
}

/** sysIpcSetEvent @ 0x82566C40 | size: 0x3C */
int32_t sysIpcSetEvent(void* event)
{
    return ReportStatus(NtSetEvent(event, NULL));
}

/** sysIpcResetEvent @ 0x82566ED8 | size: 0x38 */
int32_t sysIpcResetEvent(void* event)
{
    return ReportStatus(NtClearEvent(event));
}

/** sysIpcReleaseSema @ 0x82566DC0 | size: 0x38 */
int32_t sysIpcReleaseSema(void* semaphore, int32_t count, int32_t* previousCount)
{
    return ReportStatus(NtReleaseSemaphore(semaphore, count, previousCount));
}

/** sysIpcHandle_Close @ 0x82566F10 | size: 0x38 */
int32_t sysIpcHandle_Close(void* handle)
{
    return ReportStatus(NtClose(handle));
}

/* ── Waiting ───────────────────────────────────────────────────────────── */

/**
 * BaseFormatTimeOut @ 0x8242C390 | size: 0x20
 *
 * Milliseconds to a kernel time counted from now. NULL stands for no limit.
 */
LARGE_INTEGER* BaseFormatTimeOut(LARGE_INTEGER* timeout, uint32_t milliseconds)
{
    if (milliseconds == INFINITE) {
        return NULL;
    }
    *timeout = (int64_t)milliseconds * -10000;
    return timeout;
}

/** WaitForSingleObjectEx @ 0x8242F5D0 | size: 0x64 */
uint32_t WaitForSingleObjectEx(void* handle, uint32_t milliseconds, int32_t alertable)
{
    enum { kUserMode = 1 };
    LARGE_INTEGER storage;
    LARGE_INTEGER* const timeout = BaseFormatTimeOut(&storage, milliseconds);

    NTSTATUS status;
    do {
        status = NtWaitForSingleObjectEx(handle, kUserMode, (uint8_t)alertable, timeout);
        if (status < 0) {
            game_CrtFatalExit_thunk(status);
            return (uint32_t)kWaitFailed;
        }
    } while (alertable != 0 && status == STATUS_ALERTED);
    return (uint32_t)status;
}

/** sysThread_WaitTimeout @ 0x8242C3B8 | size: 0x8 */
uint32_t sysThread_WaitTimeout(void* handle, uint32_t milliseconds)
{
    return WaitForSingleObjectEx(handle, milliseconds, 0);
}

/** WaitForMultipleObjectsEx @ 0x82566DF8 | size: 0xB0 */
uint32_t WaitForMultipleObjectsEx(uint32_t count, void* const* handles, int32_t waitAll,
                                  uint32_t milliseconds, int32_t alertable)
{
    enum { kUserMode = 1, kMaximumWaitObjects = 64 };
    HANDLE copies[kMaximumWaitObjects];
    LARGE_INTEGER storage;

    if (count > kMaximumWaitObjects) {
        game_CrtFatalExit_thunk((int32_t)STATUS_INVALID_PARAMETER);
        return (uint32_t)kWaitFailed;
    }
    memcpy(copies, handles, count * sizeof(HANDLE));
    LARGE_INTEGER* const timeout = BaseFormatTimeOut(&storage, milliseconds);

    NTSTATUS status;
    do {
        status = NtWaitForMultipleObjectsEx((uint32_t)(int8_t)count, copies, waitAll == 0,
                                            kUserMode, (uint8_t)alertable, timeout);
        if (status < 0) {
            game_CrtFatalExit_thunk(status);
            return (uint32_t)kWaitFailed;
        }
    } while (alertable != 0 && status == STATUS_ALERTED);
    return (uint32_t)status;
}

/** WaitForMultipleObjects @ 0x82566EA8 | size: 0x8 */
uint32_t WaitForMultipleObjects(uint32_t count, void* const* handles, int32_t waitAll,
                                uint32_t milliseconds)
{
    return WaitForMultipleObjectsEx(count, handles, waitAll, milliseconds, 0);
}

/* ── Threads ───────────────────────────────────────────────────────────── */

/**
 * XapiThreadStartup @ 0x825692F8 | size: 0x5C
 *
 * First function of every thread. The thread ends with the start function's result.
 */
void XapiThreadStartup(uint32_t (*start)(void*), void* parameter)
{
    _initterm_e(1);
    const uint32_t exitCode = start(parameter);
    _initterm_e(0);
    ExTerminateThread(exitCode);
}

/**
 * CreateRemoteThread @ 0x82568DA0 | size: 0x70
 *
 * @param processor  Hardware thread 0..5, or -1 for any.
 */
void* CreateRemoteThread(void* attributes, uint32_t stackSize, void* start, void* parameter,
                         uint32_t flags, int32_t processor, uint32_t* threadId)
{
    (void)attributes;

    uint32_t creationFlags = (flags & kCreateSuspended) != 0;
    if (processor != -1) {
        creationFlags |= (1u << processor) << 24;
    }
    HANDLE handle;
    const NTSTATUS status = ExCreateThread(&handle, stackSize, threadId, (void*)XapiThreadStartup,
                                           start, parameter, creationFlags);
    if (status < 0) {
        game_CrtFatalExit_thunk(status);
        return NULL;
    }
    return handle;
}

/** CreateThread @ 0x82566F88 | size: 0xC */
void* CreateThread(void* attributes, uint32_t stackSize, void* start, void* parameter,
                   uint32_t flags, uint32_t* threadId)
{
    return CreateRemoteThread(attributes, stackSize, start, parameter, flags, -1, threadId);
}

/** ExitThread @ 0x82566EB0 | size: 0x24 */
void ExitThread(uint32_t exitCode)
{
    _initterm_e(0);
    ExTerminateThread(exitCode);
}

/** OpenThread @ 0x8242B760 | size: 0x6C - access and inherit are ignored. */
void* OpenThread(uint32_t access, int32_t inherit, uint32_t threadId)
{
    (void)access;
    (void)inherit;

    void* thread;
    HANDLE handle;
    NTSTATUS status = ObLookupThreadByThreadId(threadId, &thread);
    if (status >= 0) {
        status = ObOpenObjectByPointer(thread, &handle);
        ObDereferenceObject(thread);
    }
    if (status < 0) {
        game_CrtFatalExit_thunk(status);
        return NULL;
    }
    return handle;
}

/** SuspendThread @ 0x8242B850 | size: 0x3C */
int32_t SuspendThread(void* thread)
{
    uint32_t previousCount;
    const NTSTATUS status = NtSuspendThread(thread, &previousCount);
    if (status < 0) {
        game_CrtFatalExit_thunk(status);
        return -1;
    }
    return (int32_t)previousCount;
}

/** ResumeThread @ 0x82566F48 | size: 0x3C */
int32_t ResumeThread(void* thread)
{
    uint32_t previousCount;
    const NTSTATUS status = NtResumeThread(thread, &previousCount);
    if (status < 0) {
        game_CrtFatalExit_thunk(status);
        return -1;
    }
    return (int32_t)previousCount;
}

/**
 * SetThreadPriority @ 0x8242B7D0 | size: 0x80
 *
 * The limits of Win32, 15 (time critical) and -15 (idle), become 16 and -16.
 */
int32_t SetThreadPriority(void* thread, int32_t priority)
{
    void* object;
    const NTSTATUS status = ObReferenceObjectByHandle(thread, __imp_ExThreadObjectType, &object);
    if (status < 0) {
        game_CrtFatalExit_thunk(status);
        return 0;
    }
    if (priority == 15) {
        priority = 16;
    } else if (priority == -15) {
        priority = -16;
    }
    KeSetBasePriorityThread(object, priority);
    ObDereferenceObject(object);
    return 1;
}

/** XSetThreadProcessor @ 0x8242B8A8 | size: 0xB0 */
int32_t XSetThreadProcessor(void* thread, uint32_t processor)
{
    enum { kProcessorCount = 6 };
    uint32_t previousAffinity;
    NTSTATUS status = (NTSTATUS)STATUS_INVALID_PARAMETER;

    if (processor < kProcessorCount) {
        void* object;
        status = ObReferenceObjectByHandle(thread, __imp_ExThreadObjectType, &object);
        if (status >= 0) {
            status = KeSetAffinityThread(object, 1u << processor, &previousAffinity);
            ObDereferenceObject(object);
        }
    }
    if (status < 0) {
        game_CrtFatalExit_thunk(status);
        return -1;
    }
    /* Number of the highest processor in the old mask. */
    return previousAffinity != 0 ? 31 - __builtin_clz(previousAffinity) : 0;
}

/**
 * SleepEx @ 0x82568CC0 | size: 0x88
 *
 * Returns 0, or 0xC0 if an asynchronous call ended an alertable sleep.
 */
uint32_t SleepEx(uint32_t milliseconds, int32_t alertable)
{
    enum { kUserMode = 1 };
    LARGE_INTEGER interval = milliseconds != INFINITE ? (int64_t)milliseconds * -10000
                                                      : INT64_MIN;
    NTSTATUS status;
    do {
        status = KeDelayExecutionThread(kUserMode, (uint32_t)alertable, &interval);
    } while ((alertable & 0xFF) != 0 && status == STATUS_ALERTED);
    return status == STATUS_USER_APC ? STATUS_USER_APC : 0;
}

/** Sleep @ 0x82566C80 | size: 0x8 */
void Sleep(uint32_t milliseconds)
{
    SleepEx(milliseconds, 0);
}

/* ── Time ──────────────────────────────────────────────────────────────── */

/** QueryPerformanceFrequency @ 0x82568800 | size: 0x38 */
int32_t QueryPerformanceFrequency(int64_t* frequency)
{
    *frequency = (int64_t)KeQueryPerformanceFrequency();
    return 1;
}

/**
 * QueryPerformanceCounter @ 0x825681B0 | size: 0x14
 *
 * The original reads the processor's time base register.
 */
int32_t QueryPerformanceCounter(int64_t* counter)
{
    *counter = (int64_t)KeQueryPerformanceCounter();
    return 1;
}

/**
 * GetTickCount @ 0x82566F98 | size: 0x10
 *
 * The original reads the milliseconds from the kernel's KeTimeStampBundle.
 */
uint32_t GetTickCount(void)
{
    return (uint32_t)(KeQueryPerformanceCounter() / (KeQueryPerformanceFrequency() / 1000));
}
