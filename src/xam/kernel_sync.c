/**
 * kernel_sync.c - handles, events, semaphores, threads and locks on the host
 * Rockstar Presents Table Tennis
 *
 * One mutex guards the state of all waitable objects. Each waiting thread stands
 * in a list with its objects and has a condition variable of its own, so that a
 * signal wakes only those who wait for that object. This lets the Ke functions
 * work on event objects that the game itself has laid out in its own structures.
 */

#include "xam/kernel.h"
#include "kernel_object.h"

#include <errno.h>
#include <pthread.h>
#include <sched.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdlib.h>
#include <time.h>

enum { kSemaphoreObject = 5, kThreadObject = 6 };     /* more in kernel_object.h */

typedef struct KernelObject {
    DISPATCHER_HEADER m_header;     /* must be first */
    int32_t m_refCount;
    int32_t m_limit;                /* semaphores */
    /* Threads */
    uint32_t m_suspendCount;
    uint32_t m_affinity;
    uint32_t m_exitCode;
    uint32_t m_threadId;
    int32_t m_priority;             /* only recorded */
    struct KernelObject* m_pNextThread;
    void (*m_pXapiThreadStartup)(void* start, void* context);
    void (*m_pStart)(void* context);
    void* m_pContext;
    /* Objects of other files, see kernel_object.h */
    void* m_pData;
    void (*m_pDestroyData)(void* data);
} KernelObject;

static pthread_mutex_t s_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t s_resumed = PTHREAD_COND_INITIALIZER;     /* a suspend count is lower */

/* ── Handles ─────────────────────────────────────────────────────────────── */

enum { kHandleCount = 1024 };
static const uint32_t kHandleBase = 0xF8000000u;    /* handle = base + 4 * index */
static KernelObject* s_handles[kHandleCount];       /* entry 0 is not used */

static KernelObject* NewObject(uint8_t type, int32_t signalState)
{
    KernelObject* const object = (KernelObject*)calloc(1, sizeof(KernelObject));
    if (object != NULL) {
        object->m_header.Type = type;
        object->m_header.SignalState = signalState;
        object->m_refCount = 1;
    }
    return object;
}

/* The functions that end in Locked need s_mutex. */

static void ReleaseLocked(KernelObject* object)
{
    if (--object->m_refCount == 0) {
        if (object->m_pDestroyData != NULL) {
            object->m_pDestroyData(object->m_pData);
        }
        free(object);
    }
}

static NTSTATUS OpenHandle(KernelObject* object, HANDLE* pHandle)
{
    NTSTATUS status = (NTSTATUS)STATUS_NO_MEMORY;

    if (object == NULL) {
        return status;
    }
    pthread_mutex_lock(&s_mutex);
    for (uint32_t i = 1; i < kHandleCount; ++i) {
        if (s_handles[i] == NULL) {
            s_handles[i] = object;
            *pHandle = (HANDLE)(uintptr_t)(kHandleBase + 4 * i);
            status = STATUS_SUCCESS;
            break;
        }
    }
    if (status != STATUS_SUCCESS) {
        ReleaseLocked(object);
    }
    pthread_mutex_unlock(&s_mutex);
    return status;
}

static KernelObject** FindHandleLocked(HANDLE handle)
{
    const uint32_t index = ((uint32_t)(uintptr_t)handle - kHandleBase) / 4;
    return index > 0 && index < kHandleCount && s_handles[index] != NULL
        ? &s_handles[index] : NULL;
}

/** Finds the object of a handle and adds a reference to it. */
static KernelObject* ReferenceHandle(HANDLE handle)
{
    pthread_mutex_lock(&s_mutex);
    KernelObject** const entry = FindHandleLocked(handle);
    KernelObject* const object = entry != NULL ? *entry : NULL;
    if (object != NULL) {
        ++object->m_refCount;
    }
    pthread_mutex_unlock(&s_mutex);
    return object;
}

NTSTATUS NtClose(HANDLE Handle)
{
    NTSTATUS status = (NTSTATUS)STATUS_INVALID_HANDLE;

    pthread_mutex_lock(&s_mutex);
    KernelObject** const entry = FindHandleLocked(Handle);
    if (entry != NULL) {
        ReleaseLocked(*entry);
        *entry = NULL;
        status = STATUS_SUCCESS;
    }
    pthread_mutex_unlock(&s_mutex);
    return status;
}

NTSTATUS KernelObject_Open(KernelObjectKind kind, void* data, void (*destroy)(void* data), HANDLE* handle)
{
    KernelObject* const object = NewObject((uint8_t)kind, 1);    /* transfers are always complete */
    if (object == NULL) {
        destroy(data);
        return (NTSTATUS)STATUS_NO_MEMORY;
    }
    object->m_pData = data;
    object->m_pDestroyData = destroy;
    return OpenHandle(object, handle);
}

void* KernelObject_GetData(HANDLE handle, KernelObjectKind kind, void** object)
{
    KernelObject* const found = ReferenceHandle(handle);
    if (found != NULL && found->m_header.Type != (uint8_t)kind) {
        ObDereferenceObject(found);
        return NULL;
    }
    *object = found;
    return found != NULL ? found->m_pData : NULL;
}

void* KernelObject_GetDataOf(void* object)
{
    return ((const KernelObject*)object)->m_pData;
}

NTSTATUS ObReferenceObjectByHandle(HANDLE Handle, void* ObjectType, void** Object)
{
    (void)ObjectType;

    KernelObject* const object = ReferenceHandle(Handle);
    if (object == NULL) {
        return (NTSTATUS)STATUS_INVALID_HANDLE;
    }
    *Object = object;
    return STATUS_SUCCESS;
}

void ObDereferenceObject(void* Object)
{
    if (Object != NULL) {
        pthread_mutex_lock(&s_mutex);
        ReleaseLocked((KernelObject*)Object);
        pthread_mutex_unlock(&s_mutex);
    }
}

/* ── Waiting ─────────────────────────────────────────────────────────────── */

/** Turns an NT timeout into a host system time. */
static struct timespec GetDeadline(int64_t timeout)
{
    const int64_t kUnixEpoch = 116444736000000000LL;
    LARGE_INTEGER time = timeout;

    if (timeout < 0) {
        KeQuerySystemTime(&time);
        time -= timeout;
    }
    time -= kUnixEpoch;
    if (time < 0) {
        time = 0;
    }
    return (struct timespec){
        .tv_sec = (time_t)(time / 10000000), .tv_nsec = (long)(time % 10000000) * 100,
    };
}

static _Thread_local KernelObject* t_thread;    /* NULL in threads made elsewhere */

/**
 * Stops the calling thread while its suspend count is above 0. A host thread
 * cannot be stopped from outside, so NtSuspendThread takes effect here: when the
 * thread next waits or sleeps.
 */
static void ObeySuspendLocked(void)
{
    while (t_thread != NULL && t_thread->m_suspendCount != 0) {
        pthread_cond_wait(&s_resumed, &s_mutex);
    }
}

/** A thread that waits for objects. */
typedef struct Waiter {
    pthread_cond_t m_signalled;
    DISPATCHER_HEADER* const* m_objects;
    uint32_t m_count;
    struct Waiter* m_pNext;
} Waiter;

static Waiter* s_waiters;       /* who has waited longest comes first */
static _Thread_local Waiter t_waiter = { .m_signalled = PTHREAD_COND_INITIALIZER };

/**
 * Wakes everybody who waits for the object. No signal can be lost: a waiter looks at its objects and joins the list
 * without letting go of s_mutex, and leaves the list only when it has stopped waiting; the state changes under s_mutex too.
 */
static void WakeWaitersLocked(const DISPATCHER_HEADER* header)
{
    for (Waiter* waiter = s_waiters; waiter != NULL; waiter = waiter->m_pNext) {
        for (uint32_t i = 0; i < waiter->m_count; ++i) {
            if (waiter->m_objects[i] == header) {
                pthread_cond_signal(&waiter->m_signalled);
                break;
            }
        }
    }
}

/** Takes what a successful wait takes: an automatic event or one semaphore count. */
static void ConsumeSignal(DISPATCHER_HEADER* header)
{
    if (header->Type == SynchronizationEvent) {
        header->SignalState = 0;
    } else if (header->Type == kSemaphoreObject) {
        --header->SignalState;
    }
}

/** Index of the first signalled object, or -1. With waitAll: 0 if all are. */
static int32_t FindSignalled(DISPATCHER_HEADER* const* objects, uint32_t count, bool waitAll)
{
    for (uint32_t i = 0; i < count; ++i) {
        const bool signalled = objects[i]->SignalState > 0;
        if (signalled != waitAll) {
            return waitAll ? -1 : (int32_t)i;
        }
    }
    return waitAll ? 0 : -1;
}

/** Returns the index of the object that ended the wait, or STATUS_TIMEOUT. */
static NTSTATUS WaitForObjects(DISPATCHER_HEADER* const* objects, uint32_t count, bool waitAll,
                               const LARGE_INTEGER* timeout)
{
    const struct timespec deadline = timeout != NULL ? GetDeadline(*timeout) : (struct timespec){0};
    bool timedOut = false;

    pthread_mutex_lock(&s_mutex);
    ObeySuspendLocked();
    t_waiter.m_objects = objects;
    t_waiter.m_count = count;
    t_waiter.m_pNext = NULL;
    Waiter** link = &s_waiters;
    while (*link != NULL) {
        link = &(*link)->m_pNext;
    }
    *link = &t_waiter;
    int32_t index = FindSignalled(objects, count, waitAll);
    while (index < 0 && !timedOut) {
        if (timeout == NULL) {
            pthread_cond_wait(&t_waiter.m_signalled, &s_mutex);
        } else {
            timedOut = *timeout == 0 ||
                       pthread_cond_timedwait(&t_waiter.m_signalled, &s_mutex, &deadline) == ETIMEDOUT;
        }
        ObeySuspendLocked();
        /* The state may have changed just as the time ran out. */
        index = FindSignalled(objects, count, waitAll);
    }
    link = &s_waiters;
    while (*link != &t_waiter) {
        link = &(*link)->m_pNext;
    }
    *link = t_waiter.m_pNext;
    if (index >= 0) {
        for (uint32_t i = 0; i < count; ++i) {
            if (waitAll || i == (uint32_t)index) {
                ConsumeSignal(objects[i]);
            }
        }
    }
    pthread_mutex_unlock(&s_mutex);
    return index >= 0 ? (NTSTATUS)index : (NTSTATUS)STATUS_TIMEOUT;
}

NTSTATUS KeWaitForSingleObject(void* Object, uint32_t WaitReason, uint32_t WaitMode,
                               uint32_t Alertable, LARGE_INTEGER* Timeout)
{
    (void)WaitReason;
    (void)WaitMode;
    (void)Alertable;

    DISPATCHER_HEADER* const header = (DISPATCHER_HEADER*)Object;
    return WaitForObjects(&header, 1, false, Timeout);
}

NTSTATUS NtWaitForSingleObjectEx(HANDLE Handle, uint32_t WaitMode, uint32_t Alertable,
                                 LARGE_INTEGER* Timeout)
{
    KernelObject* const object = ReferenceHandle(Handle);
    if (object == NULL) {
        /* The thread that loads characters asks again and again for the end of a load that never began when there is no
           file. On the console it does so between its other work; here it would keep a whole core busy. */
        const struct timespec delay = { 0, 1000000 };
        nanosleep(&delay, NULL);
        return (NTSTATUS)STATUS_INVALID_HANDLE;
    }
    const NTSTATUS status = KeWaitForSingleObject(object, 0, WaitMode, Alertable, Timeout);
    ObDereferenceObject(object);
    return status;
}

NTSTATUS NtWaitForMultipleObjectsEx(uint32_t Count, const HANDLE* Handles, uint32_t WaitType,
                                    uint32_t WaitMode, uint32_t Alertable, LARGE_INTEGER* Timeout)
{
    enum { kWaitAny = 1, kMaximumWaitObjects = 64 };
    (void)WaitMode;
    (void)Alertable;

    if (Count == 0 || Count > kMaximumWaitObjects) {
        return (NTSTATUS)STATUS_INVALID_PARAMETER;
    }
    DISPATCHER_HEADER* objects[kMaximumWaitObjects];
    NTSTATUS status = STATUS_SUCCESS;
    uint32_t opened = 0;
    for (; opened < Count; ++opened) {
        KernelObject* const object = ReferenceHandle(Handles[opened]);
        if (object == NULL) {
            status = (NTSTATUS)STATUS_INVALID_HANDLE;
            break;
        }
        objects[opened] = &object->m_header;
    }
    if (status == STATUS_SUCCESS) {
        status = WaitForObjects(objects, Count, WaitType != kWaitAny, Timeout);
    }
    while (opened > 0) {
        ObDereferenceObject(objects[--opened]);
    }
    return status;
}

/* ── Events ──────────────────────────────────────────────────────────────── */

static int32_t SetSignalState(DISPATCHER_HEADER* header, int32_t signalState)
{
    pthread_mutex_lock(&s_mutex);
    const int32_t previous = header->SignalState;
    header->SignalState = signalState;
    if (signalState > 0) {
        WakeWaitersLocked(header);
    }
    pthread_mutex_unlock(&s_mutex);
    return previous;
}

int32_t KeSetEvent(void* Event, int32_t Increment, uint32_t Wait)
{
    (void)Increment;
    (void)Wait;
    return SetSignalState((DISPATCHER_HEADER*)Event, 1);
}

int32_t KeResetEvent(void* Event)
{
    return SetSignalState((DISPATCHER_HEADER*)Event, 0);
}

NTSTATUS NtCreateEvent(HANDLE* EventHandle, const OBJECT_ATTRIBUTES* ObjectAttributes,
                       uint32_t EventType, uint32_t InitialState)
{
    (void)ObjectAttributes;

    if (EventHandle == NULL || EventType > SynchronizationEvent) {
        return (NTSTATUS)STATUS_INVALID_PARAMETER;
    }
    return OpenHandle(NewObject((uint8_t)EventType, InitialState != 0), EventHandle);
}

static NTSTATUS SetHandleState(HANDLE handle, int32_t signalState, int32_t* pPrevious)
{
    KernelObject* const object = ReferenceHandle(handle);
    if (object == NULL || object->m_header.Type > SynchronizationEvent) {
        ObDereferenceObject(object);
        return (NTSTATUS)STATUS_INVALID_HANDLE;
    }
    const int32_t previous = SetSignalState(&object->m_header, signalState);
    if (pPrevious != NULL) {
        *pPrevious = previous;
    }
    ObDereferenceObject(object);
    return STATUS_SUCCESS;
}

NTSTATUS NtSetEvent(HANDLE EventHandle, int32_t* PreviousState)
{
    return SetHandleState(EventHandle, 1, PreviousState);
}

NTSTATUS NtClearEvent(HANDLE EventHandle)
{
    return SetHandleState(EventHandle, 0, NULL);
}

/* ── Semaphores ──────────────────────────────────────────────────────────── */

NTSTATUS NtCreateSemaphore(HANDLE* SemaphoreHandle, const OBJECT_ATTRIBUTES* ObjectAttributes,
                           int32_t InitialCount, int32_t MaximumCount)
{
    (void)ObjectAttributes;

    if (SemaphoreHandle == NULL || InitialCount < 0 || MaximumCount <= 0 ||
        InitialCount > MaximumCount) {
        return (NTSTATUS)STATUS_INVALID_PARAMETER;
    }
    KernelObject* const object = NewObject(kSemaphoreObject, InitialCount);
    if (object != NULL) {
        object->m_limit = MaximumCount;
    }
    return OpenHandle(object, SemaphoreHandle);
}

NTSTATUS NtReleaseSemaphore(HANDLE SemaphoreHandle, int32_t ReleaseCount, int32_t* PreviousCount)
{
    if (ReleaseCount <= 0) {
        return (NTSTATUS)STATUS_INVALID_PARAMETER;
    }
    KernelObject* const object = ReferenceHandle(SemaphoreHandle);
    if (object == NULL || object->m_header.Type != kSemaphoreObject) {
        ObDereferenceObject(object);
        return (NTSTATUS)STATUS_INVALID_HANDLE;
    }

    NTSTATUS status = STATUS_SUCCESS;
    pthread_mutex_lock(&s_mutex);
    const int32_t previous = object->m_header.SignalState;
    if (ReleaseCount > object->m_limit - previous) {
        status = (NTSTATUS)STATUS_SEMAPHORE_LIMIT_EXCEEDED;
    } else {
        object->m_header.SignalState = previous + ReleaseCount;
        WakeWaitersLocked(&object->m_header);
        if (PreviousCount != NULL) {
            *PreviousCount = previous;
        }
    }
    pthread_mutex_unlock(&s_mutex);
    ObDereferenceObject(object);
    return status;
}

/* ── Threads ─────────────────────────────────────────────────────────────── */

static KernelObject* s_threads;                 /* running threads, for the look-up by number */
static atomic_uint s_nextThreadId = 1;

uint32_t KeGetCurrentThreadId(void)
{
    static _Thread_local uint32_t t_threadId = 0;

    if (t_threadId == 0) {
        t_threadId = t_thread != NULL ? t_thread->m_threadId : atomic_fetch_add(&s_nextThreadId, 1u);
    }
    return t_threadId;
}

NTSTATUS ObLookupThreadByThreadId(uint32_t ThreadId, void** Thread)
{
    pthread_mutex_lock(&s_mutex);
    KernelObject* thread = s_threads;
    while (thread != NULL && thread->m_threadId != ThreadId) {
        thread = thread->m_pNextThread;
    }
    if (thread != NULL) {
        ++thread->m_refCount;
    }
    pthread_mutex_unlock(&s_mutex);
    *Thread = thread;
    return thread != NULL ? STATUS_SUCCESS : (NTSTATUS)STATUS_INVALID_PARAMETER;
}

NTSTATUS ObOpenObjectByPointer(void* Object, HANDLE* Handle)
{
    KernelObject* const object = (KernelObject*)Object;
    pthread_mutex_lock(&s_mutex);
    ++object->m_refCount;           /* the handle's; OpenHandle drops it on failure */
    pthread_mutex_unlock(&s_mutex);
    return OpenHandle(object, Handle);
}

static void UnlinkThread(KernelObject* thread)
{
    pthread_mutex_lock(&s_mutex);
    KernelObject** link = &s_threads;
    while (*link != NULL && *link != thread) {
        link = &(*link)->m_pNextThread;
    }
    if (*link != NULL) {
        *link = thread->m_pNextThread;
    }
    pthread_mutex_unlock(&s_mutex);
}

static void FinishThread(uint32_t exitCode)
{
    if (t_thread != NULL) {
        t_thread->m_exitCode = exitCode;
        UnlinkThread(t_thread);
        SetSignalState(&t_thread->m_header, 1);
        ObDereferenceObject(t_thread);
        t_thread = NULL;
        pthread_cond_destroy(&t_waiter.m_signalled);
    }
}

static void* ThreadMain(void* argument)
{
    KernelObject* const thread = (KernelObject*)argument;
    t_thread = thread;

    pthread_mutex_lock(&s_mutex);
    ObeySuspendLocked();
    pthread_mutex_unlock(&s_mutex);

    if (thread->m_pXapiThreadStartup != NULL) {
        thread->m_pXapiThreadStartup((void*)thread->m_pStart, thread->m_pContext);
    } else {
        thread->m_pStart(thread->m_pContext);
    }
    FinishThread(0);
    return NULL;
}

NTSTATUS ExCreateThread(HANDLE* ThreadHandle, uint32_t StackSize, uint32_t* ThreadId,
                        void* XapiThreadStartup, void* StartAddress, void* StartContext,
                        uint32_t CreationFlags)
{
    /* Host frames are larger than those of the console. */
    enum { kMinimumStackSize = 512 * 1024 };

    if (ThreadHandle == NULL || StartAddress == NULL) {
        return (NTSTATUS)STATUS_INVALID_PARAMETER;
    }
    KernelObject* const thread = NewObject(kThreadObject, 0);
    if (thread == NULL) {
        return (NTSTATUS)STATUS_NO_MEMORY;
    }
    thread->m_suspendCount = CreationFlags & 1;
    thread->m_affinity = CreationFlags >> 24;
    thread->m_pXapiThreadStartup = (void (*)(void*, void*))XapiThreadStartup;
    thread->m_pStart = (void (*)(void*))StartAddress;
    thread->m_pContext = StartContext;
    thread->m_refCount = 2;     /* one for the handle, one for the thread */
    thread->m_threadId = atomic_fetch_add(&s_nextThreadId, 1u);
    const uint32_t threadId = thread->m_threadId;

    pthread_attr_t attributes;
    pthread_attr_init(&attributes);
    pthread_attr_setdetachstate(&attributes, PTHREAD_CREATE_DETACHED);
    if (StackSize > kMinimumStackSize) {
        pthread_attr_setstacksize(&attributes, ((size_t)StackSize + 0xFFFF) & ~(size_t)0xFFFF);
    }

    NTSTATUS status = OpenHandle(thread, ThreadHandle);
    pthread_t hostThread;
    if (status == STATUS_SUCCESS) {
        pthread_mutex_lock(&s_mutex);
        thread->m_pNextThread = s_threads;
        s_threads = thread;
        pthread_mutex_unlock(&s_mutex);
    }
    if (status != STATUS_SUCCESS) {
        ObDereferenceObject(thread);
    } else if (pthread_create(&hostThread, &attributes, ThreadMain, thread) != 0) {
        UnlinkThread(thread);
        NtClose(*ThreadHandle);
        ObDereferenceObject(thread);
        *ThreadHandle = NULL;
        status = (NTSTATUS)STATUS_NO_MEMORY;
    } else if (ThreadId != NULL) {
        *ThreadId = threadId;
    }
    pthread_attr_destroy(&attributes);
    return status;
}

void ExTerminateThread(uint32_t ExitCode)
{
    FinishThread(ExitCode);
    pthread_exit(NULL);
}

NTSTATUS NtResumeThread(HANDLE ThreadHandle, uint32_t* SuspendCount)
{
    KernelObject* const thread = ReferenceHandle(ThreadHandle);
    if (thread == NULL || thread->m_header.Type != kThreadObject) {
        ObDereferenceObject(thread);
        return (NTSTATUS)STATUS_INVALID_HANDLE;
    }
    pthread_mutex_lock(&s_mutex);
    const uint32_t previous = thread->m_suspendCount;
    if (previous != 0) {
        --thread->m_suspendCount;
        pthread_cond_broadcast(&s_resumed);
    }
    pthread_mutex_unlock(&s_mutex);
    if (SuspendCount != NULL) {
        *SuspendCount = previous;
    }
    ObDereferenceObject(thread);
    return STATUS_SUCCESS;
}

NTSTATUS NtSuspendThread(HANDLE ThreadHandle, uint32_t* SuspendCount)
{
    KernelObject* const thread = ReferenceHandle(ThreadHandle);
    if (thread == NULL || thread->m_header.Type != kThreadObject) {
        ObDereferenceObject(thread);
        return (NTSTATUS)STATUS_INVALID_HANDLE;
    }
    pthread_mutex_lock(&s_mutex);
    const uint32_t previous = thread->m_suspendCount++;
    if (SuspendCount != NULL) {
        *SuspendCount = previous;
    }
    if (thread == t_thread) {
        ObeySuspendLocked();
    }
    pthread_mutex_unlock(&s_mutex);
    ObDereferenceObject(thread);
    return STATUS_SUCCESS;
}

int32_t KeSetBasePriorityThread(void* Thread, int32_t Increment)
{
    KernelObject* const thread = (KernelObject*)Thread;
    pthread_mutex_lock(&s_mutex);
    const int32_t previous = thread->m_priority;
    thread->m_priority = Increment;
    pthread_mutex_unlock(&s_mutex);
    return previous;
}

NTSTATUS KeSetAffinityThread(void* Thread, uint32_t Affinity, uint32_t* PreviousAffinity)
{
    KernelObject* const thread = (KernelObject*)Thread;
    if (thread == NULL || Affinity == 0) {
        return (NTSTATUS)STATUS_INVALID_PARAMETER;
    }
    pthread_mutex_lock(&s_mutex);
    if (PreviousAffinity != NULL) {
        *PreviousAffinity = thread->m_affinity;
    }
    thread->m_affinity = Affinity;
    pthread_mutex_unlock(&s_mutex);
    return STATUS_SUCCESS;
}

NTSTATUS NtYieldExecution(void)
{
    sched_yield();
    return STATUS_SUCCESS;
}

NTSTATUS KeDelayExecutionThread(uint32_t WaitMode, uint32_t Alertable, LARGE_INTEGER* Interval)
{
    (void)WaitMode;
    (void)Alertable;

    pthread_mutex_lock(&s_mutex);
    ObeySuspendLocked();
    pthread_mutex_unlock(&s_mutex);

    int64_t remaining = *Interval;
    if (remaining >= 0) {
        LARGE_INTEGER now;
        KeQuerySystemTime(&now);
        remaining = now - remaining;    /* negative while the time is to come */
    }
    if (remaining >= 0) {
        sched_yield();
        return STATUS_SUCCESS;
    }
    remaining = -remaining;

    struct timespec delay = {
        .tv_sec = (time_t)(remaining / 10000000), .tv_nsec = (long)(remaining % 10000000) * 100,
    };
    while (nanosleep(&delay, &delay) != 0 && errno == EINTR) {
    }
    return STATUS_SUCCESS;
}

/* ── Critical sections ───────────────────────────────────────────────────── */

/* The host lock that belongs to the critical section at an address. An entry
 * stays for good, so that looking one up needs no lock. */
typedef struct HostLock {
    struct HostLock* m_pNext;
    const void* m_pSection;
    pthread_mutex_t m_mutex;
} HostLock;

enum { kLockBucketCount = 256 };
static _Atomic(HostLock*) s_locks[kLockBucketCount];

static HostLock* FindLock(HostLock* lock, const void* section)
{
    while (lock != NULL && lock->m_pSection != section) {
        lock = lock->m_pNext;
    }
    return lock;
}

static pthread_mutex_t* GetLock(const void* section)
{
    static pthread_mutex_t s_insertMutex = PTHREAD_MUTEX_INITIALIZER;
    _Atomic(HostLock*)* const bucket = &s_locks[((uintptr_t)section >> 2) % kLockBucketCount];

    HostLock* lock = FindLock(atomic_load(bucket), section);
    if (lock == NULL) {
        pthread_mutex_lock(&s_insertMutex);
        lock = FindLock(atomic_load(bucket), section);
        if (lock == NULL) {
            lock = (HostLock*)malloc(sizeof(HostLock));
            if (lock == NULL) {
                abort();    /* going on without the lock would be worse */
            }
            pthread_mutexattr_t attributes;
            pthread_mutexattr_init(&attributes);
            pthread_mutexattr_settype(&attributes, PTHREAD_MUTEX_RECURSIVE);
            pthread_mutex_init(&lock->m_mutex, &attributes);
            pthread_mutexattr_destroy(&attributes);
            lock->m_pSection = section;
            lock->m_pNext = atomic_load(bucket);
            atomic_store(bucket, lock);
        }
        pthread_mutex_unlock(&s_insertMutex);
    }
    return &lock->m_mutex;
}

void RtlInitializeCriticalSection(RTL_CRITICAL_SECTION* CriticalSection)
{
    /* A lock left at this address by an earlier object is used again. */
    (void)GetLock(CriticalSection);
}

void RtlEnterCriticalSection(RTL_CRITICAL_SECTION* CriticalSection)
{
    pthread_mutex_lock(GetLock(CriticalSection));
}

void RtlLeaveCriticalSection(RTL_CRITICAL_SECTION* CriticalSection)
{
    pthread_mutex_unlock(GetLock(CriticalSection));
}

uint32_t RtlTryEnterCriticalSection(RTL_CRITICAL_SECTION* CriticalSection)
{
    return pthread_mutex_trylock(GetLock(CriticalSection)) == 0;
}

/* ── Spin locks and interrupt level ──────────────────────────────────────── */

uint32_t KeTryToAcquireSpinLockAtRaisedIrql(KSPIN_LOCK* SpinLock)
{
    return atomic_exchange_explicit((_Atomic uint32_t*)SpinLock, 1, memory_order_acquire) == 0;
}

void KeAcquireSpinLockAtRaisedIrql(KSPIN_LOCK* SpinLock)
{
    while (!KeTryToAcquireSpinLockAtRaisedIrql(SpinLock)) {
        sched_yield();      /* the owner may not be running */
    }
}

void KeReleaseSpinLockFromRaisedIrql(KSPIN_LOCK* SpinLock)
{
    atomic_store_explicit((_Atomic uint32_t*)SpinLock, 0, memory_order_release);
}

static _Thread_local uint32_t t_irql;

uint32_t KeRaiseIrqlToDpcLevel(void)
{
    const uint32_t previous = t_irql;
    t_irql = 2;     /* DISPATCH_LEVEL */
    return previous;
}

void KfLowerIrql(uint32_t NewIrql)
{
    t_irql = NewIrql;
}

void KeEnterCriticalRegion(void)
{
}

void KeLeaveCriticalRegion(void)
{
}

void KeLockL2(void)
{
}

void KeUnlockL2(void)
{
}
