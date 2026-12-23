/**
 * xe_tls.c - the last error of a thread, and memory from the kernel
 * Rockstar Presents Table Tennis (Xbox 360)
 */

#include "crt/crt_internal.h"

void*    MmAllocatePhysicalMemoryEx(uint32_t type, uint32_t size, uint32_t protect,
                                    uint32_t minAddress, uint32_t maxAddress,
                                    uint32_t alignment);          /* @ 0x8258660C */
void     MmFreePhysicalMemory(uint32_t type, void* address);       /* @ 0x8258635C */
int32_t  NtFreeVirtualMemory(void** address, uint32_t* size, uint32_t type,
                             int32_t isDebugMemory);              /* @ 0x82585EAC */
uint32_t RtlNtStatusToDosError(int32_t status);                   /* @ 0x82585E5C */

/* ── Last error ──────────────────────────────────────────────────────────── */

static _Thread_local int32_t s_lastError = 0;   /* thread block +0x160 */

/** SetLastError. @ 0x8242C318, thunk at 0x8242C388 */
void Crt_SetLastError(int32_t error)
{
    s_lastError = error;
}

/** GetLastError. @ 0x8242C368, thunk at 0x8242C3B0 */
int32_t thunk_fn_8242C368(void)
{
    return s_lastError;
}

/**
 * game_CrtFatalExit_thunk @ 0x8242BF10 | size: 0x4 (body at 0x8242C330)
 *
 * Records a kernel status as the thread's last error. The name is wrong: this
 * does not end the program, and callers go on to return an error themselves.
 */
void game_CrtFatalExit_thunk(int32_t status)
{
    Crt_SetLastError((int32_t)RtlNtStatusToDosError(status));
}

/**
 * XPhysicalAlloc @ 0x82566AC8 | size: 0x84
 *
 * @param physicalAddress  Address wanted, or -1 for any.
 * @param alignment        Only used when physicalAddress is -1.
 * @return NULL on failure, with the last error set to 8 (out of memory).
 */
void* XPhysicalAlloc(uint32_t size, int32_t physicalAddress,
                           uint32_t alignment, uint32_t protect)
{
    /* TODO 0x82566AE4: when the word at 0x825EA578 is nonzero, the original
     * clears bit 0x20000000 (and nothing else) from `protect`. */
    uint32_t minAddress = 0;
    uint32_t maxAddress = 0xFFFFFFFFu;
    if (physicalAddress != -1) {
        minAddress = (uint32_t)physicalAddress;
        maxAddress = minAddress + size - 1u;
        alignment  = 0;
    }

    void* memory = MmAllocatePhysicalMemoryEx(0, size, protect, minAddress,
                                              maxAddress, alignment);
    if (memory == NULL) {
        Crt_SetLastError(8);
    }
    return memory;
}

/** XPhysicalFree @ 0x82566B58 | size: 0x10 (was rage_FreePhysicalMemory) */
void XPhysicalFree(void* memory)
{
    MmFreePhysicalMemory(0, memory);
}

/**
 * VirtualFree @ 0x82568948 | size: 0x68
 *
 * @param size  Must be 0 to release a whole reservation.
 * @return 0 on failure, with the last error set.
 */
int32_t VirtualFree(void* address, uint32_t size, uint32_t type)
{
    enum { kRelease = 0x8000 };
    const int32_t kInvalidParameter = (int32_t)0xC000000D;

    const int32_t status = (type & kRelease) != 0 && size != 0 ? kInvalidParameter
                                                               : NtFreeVirtualMemory(&address, &size, type, 0);
    if (status < 0) {
        game_CrtFatalExit_thunk(status);
        return 0;
    }
    return 1;
}
