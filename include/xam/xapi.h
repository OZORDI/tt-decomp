/**
 * xapi.h - the Win32 functions of the console's XAPI library that the game uses
 * Rockstar Presents Table Tennis (Xbox 360)
 *
 * They are small wrappers around the kernel (xam/kernel.h) that turn an NTSTATUS
 * into a return value and the thread's last error. Where the game has its own
 * name for a function, that name is used.
 */

#ifndef XAM_XAPI_H
#define XAM_XAPI_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    kWaitTimedOut    = 0x102,
    kWaitFailed      = -1,
    kCreateSuspended = 4            /* flag of CreateThread */
};

/* ── Memory. The attributes name the owner, the alignment and whether to clear it. Both are the game's own. */
void* XMemAlloc(uint32_t size, uint32_t attributes);                    /* @ 0x820C01B8 */
void XMemFree(void* memory, uint32_t attributes);                       /* @ 0x820C02D0 */

/** What GlobalMemoryStatus tells. The console has no page file and gives no load: these fields are 0. */
typedef struct MEMORYSTATUS {
    uint32_t dwLength;           /* +0x00 */
    uint32_t dwMemoryLoad;       /* +0x04 */
    uint32_t dwTotalPhys;        /* +0x08 */
    uint32_t dwAvailPhys;        /* +0x0C */
    uint32_t dwTotalPageFile;    /* +0x10 */
    uint32_t dwAvailPageFile;    /* +0x14 */
    uint32_t dwTotalVirtual;     /* +0x18 */
    uint32_t dwAvailVirtual;     /* +0x1C */
} MEMORYSTATUS;
void GlobalMemoryStatus(MEMORYSTATUS* status);                          /* @ 0x82566A48 */

/* ── Events and semaphores. BOOL functions return 1, or 0 with the last error set. */
/** CreateEvent and CreateSemaphore. Both return null on failure. The name may be null. */
void* xam_CreateEvent(void* attributes, int manualReset, int initialState, const char* name); /* @ 0x82566C88 */
void* CreateSemaphoreA(void* attributes, int32_t initialCount, int32_t maximumCount, const char* name); /* @ 0x82566D28 */
int32_t sysIpcSetEvent(void* event);                                    /* SetEvent         @ 0x82566C40 */
int32_t sysIpcResetEvent(void* event);                                  /* ResetEvent       @ 0x82566ED8 */
int32_t sysIpcReleaseSema(void* semaphore, int32_t count, int32_t* previousCount); /* ReleaseSemaphore @ 0x82566DC0 */
int32_t sysIpcHandle_Close(void* handle);                               /* CloseHandle      @ 0x82566F10 */

/* ── Waiting. The time is in milliseconds; -1 waits for ever. */
uint32_t WaitForSingleObjectEx(void* handle, uint32_t milliseconds, int32_t alertable);
/** WaitForSingleObject: 0, kWaitTimedOut or kWaitFailed. @ 0x8242C3B8 */
uint32_t sysThread_WaitTimeout(void* handle, uint32_t milliseconds);
uint32_t WaitForMultipleObjectsEx(uint32_t count, void* const* handles, int32_t waitAll,
                                  uint32_t milliseconds, int32_t alertable);
uint32_t WaitForMultipleObjects(uint32_t count, void* const* handles, int32_t waitAll,
                                uint32_t milliseconds);

/* ── Threads */
void* CreateThread(void* attributes, uint32_t stackSize, void* start, void* parameter,
                   uint32_t flags, uint32_t* threadId);
void* CreateRemoteThread(void* attributes, uint32_t stackSize, void* start, void* parameter,
                         uint32_t flags, int32_t processor, uint32_t* threadId);
void ExitThread(uint32_t exitCode);
void* OpenThread(uint32_t access, int32_t inherit, uint32_t threadId);
/** Both return the old suspend count, or -1. */
int32_t SuspendThread(void* thread);
int32_t ResumeThread(void* thread);
int32_t SetThreadPriority(void* thread, int32_t priority);
/** Returns the old processor, or -1. */
int32_t XSetThreadProcessor(void* thread, uint32_t processor);
uint32_t SleepEx(uint32_t milliseconds, int32_t alertable);
void Sleep(uint32_t milliseconds);                                      /* @ 0x82566C80 */

/* ── Time */
int32_t QueryPerformanceFrequency(int64_t* frequency);
int32_t QueryPerformanceCounter(int64_t* counter);
/** Milliseconds since the console was started. */
uint32_t GetTickCount(void);                                            /* @ 0x82566F98 */

/* ── Files. Times count 100 ns since 1601. */
enum {
    kGenericRead            = (int)0x80000000,
    kGenericWrite           = 0x40000000,
    kFileShareRead          = 1,
    kFileShareWrite         = 2,
    kCreateNew              = 1,            /* CreateFile dispositions */
    kCreateAlways           = 2,
    kOpenExisting           = 3,
    kOpenAlways             = 4,
    kTruncateExisting       = 5,
    kFileAttributeDirectory = 0x10,
    kFileAttributeNormal    = 0x80,
    kFileFlagOverlapped     = 0x40000000,
    kFileBegin              = 0,            /* SetFilePointer methods */
    kFileCurrent            = 1,
    kFileEnd                = 2
};

/** For transfers that signal an event. The first two words are the kernel's status block. */
typedef struct OVERLAPPED {
    uint32_t Internal;                      /* +0x00  status, 0x103 while it runs */
    uint32_t InternalHigh;                  /* +0x04  bytes moved */
    uint32_t Offset;                        /* +0x08 */
    uint32_t OffsetHigh;                    /* +0x0C */
    void* hEvent;                           /* +0x10 */
} OVERLAPPED;

/** 0x140 bytes. The 64-bit values start with the high word. */
typedef struct WIN32_FIND_DATA {
    uint32_t dwFileAttributes;              /* +0x00 */
    uint32_t ftCreationTime[2];             /* +0x04 */
    uint32_t ftLastAccessTime[2];           /* +0x0C */
    uint32_t ftLastWriteTime[2];            /* +0x14 */
    uint32_t nFileSizeHigh;                 /* +0x1C */
    uint32_t nFileSizeLow;                  /* +0x20 */
    uint32_t dwReserved[2];                 /* +0x24 */
    char cFileName[260];                    /* +0x2C */
    char cAlternateFileName[14];            /* +0x130  always empty */
} WIN32_FIND_DATA;

/** CreateFile and FindFirstFile return this on failure. */
#define INVALID_HANDLE_VALUE ((void*)(intptr_t)-1)

void* CreateFile(const char* name, uint32_t access, uint32_t share, void* security,
                 uint32_t disposition, uint32_t flags, void* templateFile);
int32_t ReadFile(void* file, void* buffer, uint32_t size, uint32_t* bytesRead,
                 OVERLAPPED* overlapped);
int32_t WriteFile(void* file, const void* buffer, uint32_t size, uint32_t* bytesWritten,
                  OVERLAPPED* overlapped);
/** For transfers with kFileFlagOverlapped. Fails with error 996 while the transfer runs, unless `wait` is set. */
int32_t GetOverlappedResult(void* file, OVERLAPPED* overlapped, uint32_t* bytes, int32_t wait);
int32_t FlushFileBuffers(void* file);
/** Returns the low word of the new position, or -1. */
uint32_t SetFilePointer(void* file, int32_t distance, int32_t* distanceHigh, uint32_t method);
int32_t SetEndOfFile(void* file);
int32_t GetFileSizeEx(void* file, int64_t* size);
/** Each time may be NULL. */
int32_t GetFileTime(void* file, int64_t* creation, int64_t* lastAccess, int64_t* lastWrite);
int32_t SetFileTime(void* file, const int64_t* creation, const int64_t* lastAccess,
                    const int64_t* lastWrite);
/** Returns -1 on failure. */
uint32_t GetFileAttributes(const char* name);
int32_t SetFileAttributes(const char* name, uint32_t attributes);
int32_t DeleteFile(const char* name);
int32_t MoveFile(const char* name, const char* newName);
int32_t CreateDirectory(const char* name, void* security);
int32_t RemoveDirectory(const char* name);
void* FindFirstFile(const char* pattern, WIN32_FIND_DATA* data);
int32_t FindNextFile(void* find, WIN32_FIND_DATA* data);
/** Each result may be NULL. */
int32_t GetDiskFreeSpaceEx(const char* directory, uint64_t* freeForCaller, uint64_t* total,
                           uint64_t* totalFree);

/** The calling thread's last error. */
int32_t GetLastError(void);                 /* GetLastError @ 0x8242C368, thunk at 0x8242C3B0 */

#ifdef __cplusplus
}
#endif

#endif
