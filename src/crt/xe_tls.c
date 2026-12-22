/**
 * xe_tls.c - main thread heap set-up, physical memory and last-error shims
 * Rockstar Presents Table Tennis (Xbox 360)
 *
 * See crt_internal.h: "XeTlsBlock" is the main thread's memory heap.
 */

#include "crt/crt_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void*    MmAllocatePhysicalMemoryEx(uint32_t type, uint32_t size, uint32_t protect,
                                    uint32_t minAddress, uint32_t maxAddress,
                                    uint32_t alignment);          /* @ 0x8258660C */
void     MmFreePhysicalMemory(uint32_t type, void* address);      /* @ 0x8258635C */
uint32_t RtlNtStatusToDosError(int32_t status);                   /* @ 0x82585E5C */

/* The header that starts every block in the heap (first 0x18 bytes). */
typedef struct HeapBlock {
    uint32_t m_self;      /* +0x00  own address, used as a check value */
    uint32_t m_size;      /* +0x04  usable bytes after the header      */
    uint32_t m_unk08[4];  /* +0x08 */
} HeapBlock;

enum {
    kHeapHeaderSize  = 16,
    kSizeClassCount  = 16,
    kNoBreakIndex    = -1
};

static uint32_t HostToGuest(const void* pointer)
{
    const uintptr_t address = (uintptr_t)pointer;
    if (address > UINT32_MAX) {
        fprintf(stderr, "[CRT] heap memory at %p is not reachable from a 32-bit "
                        "guest pointer\n", pointer);
        abort();
    }
    return (uint32_t)address;
}

/**
 * XeTlsBlock_InitStack @ 0x82187AE8 | size: 0xB8
 *
 * Turns one block of memory into a heap that has a single free block. Despite
 * the name it has nothing to do with stacks.
 */
void XeTlsBlock_InitStack(XeTlsBlock* heap, void* memory, uint32_t size)
{
    const uint32_t allocation = HostToGuest(memory);
    const uint32_t start      = (allocation + 15u) & ~15u;
    const uint32_t heapSize   = size + (allocation - start);
    const uint32_t freeSize   = heapSize - kHeapHeaderSize;

    heap->m_allocation = allocation;
    heap->m_heapStart  = start;
    heap->m_heapSize   = heapSize;
    memset(heap->m_freeLists, 0, sizeof(heap->m_freeLists));

    /* The last list takes every block too large for the others. */
    int32_t sizeClass = (int32_t)freeSize / 16;
    if (sizeClass >= kSizeClassCount - 1) {
        sizeClass = kSizeClassCount - 1;
    }
    heap->m_freeLists[sizeClass] = start;

    heap->m_unk54            = kHeapHeaderSize;
    heap->m_largestFreeBlock = freeSize;
    memset(heap->m_unk58, 0, sizeof(heap->m_unk58));

    HeapBlock* const block = (HeapBlock*)(uintptr_t)start;
    block->m_self = start;
    block->m_size = freeSize;
    memset(block->m_unk08, 0, sizeof(block->m_unk08));

    heap->m_allocCount      = 0;
    heap->m_breakAllocIndex = (uint32_t)kNoBreakIndex;
    heap->m_snapshotIndex   = 0;
    heap->m_logStream       = 0;
}

/**
 * XeTlsBlock_BindMainThread @ 0x82186D40 | size: 0x58
 *
 * Heap destructor: frees the memory if the heap owns it. It binds nothing.
 */
void XeTlsBlock_BindMainThread(XeTlsBlock* heap)
{
    heap->m_vtable = 0x82038C4Cu;      /* rage::sysMemSimpleAllocator */
    if ((heap->m_flags & 0x80u) != 0) {
        MmFreePhysicalMemory(0, (void*)(uintptr_t)heap->m_allocation);
    }
    heap->m_vtable = 0x820332C4u;      /* base class */
}

/* Two more names that other files use for 0x820C0038. */
void xe_main_thread_init(void)      { sysMemAllocator_InitMainThread(); }
void xe_main_thread_init_0038(void) { sysMemAllocator_InitMainThread(); }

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
 * XePhysicalAlloc_stub @ 0x82566AC8 | size: 0x84
 *
 * @param physicalAddress  Address wanted, or -1 for any.
 * @param alignment        Only used when physicalAddress is -1.
 * @return NULL on failure, with the last error set to 8 (out of memory).
 */
void* XePhysicalAlloc_stub(uint32_t size, int32_t physicalAddress,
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
