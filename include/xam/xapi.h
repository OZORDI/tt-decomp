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

/* ── Events and semaphores. BOOL functions return 1, or 0 with the last error set. */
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
void Sleep(uint32_t milliseconds);

/* ── Time */
int32_t QueryPerformanceFrequency(int64_t* frequency);
int32_t QueryPerformanceCounter(int64_t* counter);

#ifdef __cplusplus
}
#endif

#endif
