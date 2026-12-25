/**
 * kernel.h - Xbox 360 kernel imports, implemented for the host
 * Rockstar Presents Table Tennis
 *
 * The game binary holds only import thunks for these functions, so nothing
 * here is decompiled: the behaviour is that of the console kernel as far as
 * the game needs it. The addresses are those of the thunks.
 *
 *   kernel.c         threads' local storage, time, strings, status codes
 *   kernel_sync.c    handles, events, semaphores, threads, locks
 *   kernel_file.c    files, see xam/kernel_file.h
 *   kernel_memory.c  physical memory and the XAM heap
 */

#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef ERROR_SUCCESS
#define ERROR_SUCCESS                0
#endif
#define STATUS_SUCCESS               0
#define STATUS_USER_APC              0x000000C0
#define STATUS_ALERTED               0x00000101
#define STATUS_TIMEOUT               0x00000102
#define STATUS_PENDING               0x00000103
#define STATUS_NOT_IMPLEMENTED       0xC0000002
#define STATUS_INVALID_HANDLE        0xC0000008
#define STATUS_INVALID_PARAMETER     0xC000000D
#define STATUS_NO_MEMORY             0xC0000017
#define STATUS_SEMAPHORE_LIMIT_EXCEEDED 0xC0000047

#define WAIT_OBJECT_0                0
#define WAIT_TIMEOUT                 0x00000102
#define WAIT_FAILED                  0xFFFFFFFF

#define INFINITE                     0xFFFFFFFF

/** A small number, not an address, so it also survives in 32 bits. */
typedef void* HANDLE;
typedef void* PVOID;
typedef uint32_t DWORD;
typedef int32_t NTSTATUS;
typedef int64_t LARGE_INTEGER;

typedef struct _ANSI_STRING {
    uint16_t Length;            /* without the terminator */
    uint16_t MaximumLength;
    char* Buffer;
} ANSI_STRING, *PANSI_STRING;

/** The name of an object, and how to look for it. */
typedef struct _OBJECT_ATTRIBUTES {
    HANDLE RootDirectory;           /* +0x00  -3: the name starts with a drive; -4: named events and semaphores */
    const ANSI_STRING* ObjectName;  /* +0x04 */
    uint32_t Attributes;            /* +0x08  0x40: ignore case, 0x80: open it if it exists */
} OBJECT_ATTRIBUTES;

typedef enum _EVENT_TYPE {
    NotificationEvent = 0,      /* manual reset */
    SynchronizationEvent = 1    /* a wait resets it */
} EVENT_TYPE;

/* ── Thread local storage ────────────────────────────────────────────────── */

/** Returns 0xFFFFFFFF if no slot is free. @ 0x8258623C */
uint32_t KeTlsAlloc(void);
uint32_t KeTlsFree(uint32_t dwTlsIndex);                          /* @ 0x8258624C */
void* KeTlsGetValue(uint32_t dwTlsIndex);                         /* @ 0x8258621C */
uint32_t KeTlsSetValue(uint32_t dwTlsIndex, void* lpTlsValue);    /* @ 0x8258622C */

/* ── Objects and handles ─────────────────────────────────────────────────── */

/** Start of every object that can be waited on (16 bytes on the console). */
typedef struct _DISPATCHER_HEADER {
    uint8_t Type;               /* +0x00  EVENT_TYPE, or 5 semaphore, 6 thread */
    int32_t SignalState;        /* +0x04  above 0 when signalled */
    uint32_t WaitListHead[2];   /* +0x08  not used on the host */
} DISPATCHER_HEADER;

NTSTATUS NtClose(HANDLE Handle);                                  /* @ 0x82585D8C */
/** Fails if the handle is unknown. ObjectType is not checked. @ 0x82585D5C */
NTSTATUS ObReferenceObjectByHandle(HANDLE Handle, void* ObjectType, void** Object);
void ObDereferenceObject(void* Object);                           /* @ 0x82585D1C */

/* ── Events and semaphores ───────────────────────────────────────────────── */

/* The Ke functions take the object, the Nt functions a handle. Both return or
 * store the previous signal state. */
int32_t KeSetEvent(void* Event, int32_t Increment, uint32_t Wait);     /* @ 0x825864EC */
int32_t KeResetEvent(void* Event);                                     /* @ 0x825864DC */
/** EventType is an EVENT_TYPE. @ 0x82585D9C */
NTSTATUS NtCreateEvent(HANDLE* EventHandle, const OBJECT_ATTRIBUTES* ObjectAttributes,
                       uint32_t EventType, uint32_t InitialState);
NTSTATUS NtSetEvent(HANDLE EventHandle, int32_t* PreviousState);       /* @ 0x8258663C */
NTSTATUS NtClearEvent(HANDLE EventHandle);                             /* @ 0x8258669C */

NTSTATUS NtCreateSemaphore(HANDLE* SemaphoreHandle, const OBJECT_ATTRIBUTES* ObjectAttributes,
                           int32_t InitialCount,
                           int32_t MaximumCount);                      /* @ 0x8258665C */
NTSTATUS NtReleaseSemaphore(HANDLE SemaphoreHandle, int32_t ReleaseCount,
                            int32_t* PreviousCount);                   /* @ 0x8258666C */

/**
 * Timeout is in units of 100 ns: negative from now, otherwise a system time.
 * NULL waits for ever. Alertable waits are not supported. @ 0x8258652C
 */
NTSTATUS KeWaitForSingleObject(void* Object, uint32_t WaitReason, uint32_t WaitMode,
                               uint32_t Alertable, LARGE_INTEGER* Timeout);
NTSTATUS NtWaitForSingleObjectEx(HANDLE Handle, uint32_t WaitMode, uint32_t Alertable,
                                 LARGE_INTEGER* Timeout);              /* @ 0x82585EFC */
/** WaitType 0 waits for all, 1 for any. Returns the index of the object. @ 0x8258667C */
NTSTATUS NtWaitForMultipleObjectsEx(uint32_t Count, const HANDLE* Handles, uint32_t WaitType,
                                    uint32_t WaitMode, uint32_t Alertable,
                                    LARGE_INTEGER* Timeout);

/* ── Threads ─────────────────────────────────────────────────────────────── */

/**
 * Runs XapiThreadStartup(StartAddress, StartContext), or StartAddress itself if
 * the first is NULL. Bit 0 of the flags creates the thread suspended; the top
 * byte is a processor mask, which is only recorded. @ 0x825864FC
 */
NTSTATUS ExCreateThread(HANDLE* ThreadHandle, uint32_t StackSize, uint32_t* ThreadId,
                        void* XapiThreadStartup, void* StartAddress, void* StartContext,
                        uint32_t CreationFlags);
/** Ends the calling thread. @ 0x8258668C */
void ExTerminateThread(uint32_t ExitCode);
NTSTATUS NtResumeThread(HANDLE ThreadHandle, uint32_t* SuspendCount);  /* @ 0x825866AC */
/** A running thread stops when it next waits or sleeps. @ 0x82585D6C */
NTSTATUS NtSuspendThread(HANDLE ThreadHandle, uint32_t* SuspendCount);
/** Number of the calling thread, never 0. The console keeps it in the thread block. */
uint32_t KeGetCurrentThreadId(void);
/** Finds threads made by ExCreateThread only. Adds a reference. @ 0x82585D3C */
NTSTATUS ObLookupThreadByThreadId(uint32_t ThreadId, void** Thread);
NTSTATUS ObOpenObjectByPointer(void* Object, HANDLE* Handle);          /* @ 0x82585D2C */
/** Only recorded. Returns the old value. @ 0x82585D4C */
int32_t KeSetBasePriorityThread(void* Thread, int32_t Increment);
/** Only records the mask: the host schedules its own threads. @ 0x82585D7C */
NTSTATUS KeSetAffinityThread(void* Thread, uint32_t Affinity, uint32_t* PreviousAffinity);
NTSTATUS NtYieldExecution(void);                                       /* @ 0x8258659C */
/** Interval as in KeWaitForSingleObject. @ 0x8258674C */
NTSTATUS KeDelayExecutionThread(uint32_t WaitMode, uint32_t Alertable, LARGE_INTEGER* Interval);

/* ── Locks ───────────────────────────────────────────────────────────────── */

/**
 * 28 bytes, as on the console. The host keeps the lock itself elsewhere, under
 * the address of this structure, and leaves the contents alone; so any 28 bytes
 * of game memory will do, and a lock works without being initialised.
 */
typedef struct _RTL_CRITICAL_SECTION {
    uint32_t Header[4];         /* +0x00 */
    int32_t LockCount;          /* +0x10 */
    int32_t RecursionCount;     /* +0x14 */
    uint32_t OwningThread;      /* +0x18 */
} RTL_CRITICAL_SECTION, *PRTL_CRITICAL_SECTION;

void RtlInitializeCriticalSection(RTL_CRITICAL_SECTION* CriticalSection);      /* @ 0x82585ECC */
void RtlEnterCriticalSection(RTL_CRITICAL_SECTION* CriticalSection);           /* @ 0x82585E0C */
void RtlLeaveCriticalSection(RTL_CRITICAL_SECTION* CriticalSection);           /* @ 0x82585DFC */
uint32_t RtlTryEnterCriticalSection(RTL_CRITICAL_SECTION* CriticalSection);    /* @ 0x8258625C */

typedef uint32_t KSPIN_LOCK;
void KeAcquireSpinLockAtRaisedIrql(KSPIN_LOCK* SpinLock);                      /* @ 0x8258634C */
void KeReleaseSpinLockFromRaisedIrql(KSPIN_LOCK* SpinLock);                    /* @ 0x8258631C */
uint32_t KeTryToAcquireSpinLockAtRaisedIrql(KSPIN_LOCK* SpinLock);             /* @ 0x8258658C */

/* The interrupt level is a number for each thread. It masks nothing. */
uint32_t KeRaiseIrqlToDpcLevel(void);     /* @ 0x8258653C, returns the old level */
void KfLowerIrql(uint32_t NewIrql);       /* @ 0x8258654C */

/* These do nothing: the host has no kernel APCs and no lockable L2 cache. */
void KeEnterCriticalRegion(void);         /* @ 0x825864AC */
void KeLeaveCriticalRegion(void);         /* @ 0x8258649C */
void KeLockL2(void);                      /* @ 0x8258650C */
void KeUnlockL2(void);                    /* @ 0x8258651C */

/* ── Time ────────────────────────────────────────────────────────────────── */

/** 100 ns units since 1601. @ 0x825866BC */
void KeQuerySystemTime(LARGE_INTEGER* CurrentTime);
/** 49,875,000 ticks per second, as on the console. @ 0x825865EC */
uint64_t KeQueryPerformanceFrequency(void);
/** hostClock_ReadTimeBase. The console reads the register of the processor. */
uint64_t KeQueryPerformanceCounter(void);

/* ── Memory ──────────────────────────────────────────────────────────────── */

/** Zeroed, to be released with XamFree. Flags are ignored. @ 0x8258676C */
void* XamAlloc(uint32_t dwFlags, uint32_t dwSize);
void XamFree(void* pAddress);                                          /* @ 0x8258675C */

/**
 * The address range is ignored, and so is the protection. Alignment 0 means one
 * 4 KB page. The memory is zeroed. @ 0x8258660C
 */
void* MmAllocatePhysicalMemoryEx(uint32_t dwFlags, uint32_t dwSize, uint32_t dwProtect,
                                 uint32_t dwMinAddress, uint32_t dwMaxAddress,
                                 uint32_t dwAlignment);
void MmFreePhysicalMemory(uint32_t dwFlags, void* pAddress);           /* @ 0x8258635C */
/** Fails on the host, where nothing comes from NtAllocateVirtualMemory. @ 0x82585EAC */
NTSTATUS NtFreeVirtualMemory(void** ppAddress, uint32_t* pdwSize, uint32_t dwFreeType, int32_t bDebugMemory);
/** Pages have 4 KB. */
typedef struct MM_STATISTICS {
    uint32_t Length;                            /* +0x00 */
    uint32_t TotalPhysicalPages;                /* +0x04 */
    uint32_t KernelPages;                       /* +0x08 */
    uint32_t TitleAvailablePages;               /* +0x0C */
    uint32_t TitleTotalVirtualMemoryBytes;      /* +0x10 */
    uint32_t TitleReservedVirtualMemoryBytes;   /* +0x14 */
    uint32_t OtherPages[20];                    /* +0x18  not used here */
} MM_STATISTICS;
/** On the host the numbers are those of the game's heap, not of the machine. @ 0x825865FC */
NTSTATUS MmQueryStatistics(MM_STATISTICS* pStatistics);
/** Size of a block from MmAllocatePhysicalMemoryEx, else 0. @ 0x8258661C */
uint32_t MmQueryAllocationSize(void* pAddress);
/** The host has one address space: returns the address. @ 0x8258630C */
uint64_t MmGetPhysicalAddress(void* BaseAddress);

/* ── Strings, errors and the executable's header ─────────────────────────── */

typedef struct _UNICODE_STRING {
    uint16_t Length;            /* in bytes, without the terminator */
    uint16_t MaximumLength;
    uint16_t* Buffer;
} UNICODE_STRING, *PUNICODE_STRING;

/** Refers to the source, does not copy it. @ 0x8258664C */
void RtlInitAnsiString(ANSI_STRING* DestinationString, const char* SourceString);
/** Covers only the codes listed in kernel.c. @ 0x82585E5C */
uint32_t RtlNtStatusToDosError(NTSTATUS Status);
void DbgBreakPoint(void);                                              /* @ 0x8258662C */

#define XEX_HEADER_RESOURCE_INFO        0x000002FF
#define XEX_HEADER_FILE_FORMAT_INFO     0x000003FF
#define XEX_HEADER_BASE_REFERENCE       0x00000405
#define XEX_HEADER_DELTA_PATCH_DESCRIPTOR 0x000005FF
#define XEX_HEADER_BOUNDING_PATH        0x000080FF
#define XEX_HEADER_DEVICE_ID            0x00008105
#define XEX_HEADER_ORIGINAL_BASE_ADDRESS 0x00010001
#define XEX_HEADER_ENTRY_POINT          0x00010100
#define XEX_HEADER_IMAGE_BASE_ADDRESS   0x00010201
#define XEX_HEADER_IMPORT_LIBRARIES     0x000103FF
#define XEX_HEADER_CHECKSUM_TIMESTAMP   0x00018002
#define XEX_HEADER_ENABLED_FOR_CALLCAP  0x00018102
#define XEX_HEADER_ENABLED_FOR_FASTCAP  0x00018200
#define XEX_HEADER_ORIGINAL_PE_NAME     0x000183FF
#define XEX_HEADER_STATIC_LIBRARIES     0x000200FF
#define XEX_HEADER_TLS_INFO             0x00020104
#define XEX_HEADER_DEFAULT_STACK_SIZE   0x00020200
#define XEX_HEADER_DEFAULT_FILESYSTEM_CACHE_SIZE 0x00020301
#define XEX_HEADER_DEFAULT_HEAP_SIZE    0x00020401
#define XEX_HEADER_PAGE_HEAP_SIZE_AND_FLAGS 0x00028002
#define XEX_HEADER_SYSTEM_FLAGS         0x00030000
#define XEX_HEADER_EXECUTION_INFO       0x00040006
#define XEX_HEADER_TITLE_WORKSPACE_SIZE 0x00040201
#define XEX_HEADER_GAME_RATINGS         0x00040310
#define XEX_HEADER_LAN_KEY              0x00040404
#define XEX_HEADER_XBOX360_LOGO         0x000405FF
#define XEX_HEADER_MULTIDISC_MEDIA_IDS  0x000406FF
#define XEX_HEADER_ALTERNATE_TITLE_IDS  0x000407FF
#define XEX_HEADER_ADDITIONAL_TITLE_MEMORY 0x00040801

/** There is no XEX header on the host: always NULL. @ 0x82585E3C */
void* RtlImageXexHeaderField(void* XexHeaderBase, uint32_t ImageField);

#ifdef __cplusplus
}
#endif
