/**
 * sys_mem_simple_allocator.h — rage::sysMemSimpleAllocator, the general heap
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * One block of memory divided into nodes. Free nodes are kept in 16 lists by
 * size. The functions are the virtual functions of the vtable at 0x82038C4C.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** 0xC4 bytes. Pointers are 32-bit addresses, as in the heap itself. */
typedef struct sysMemSimpleAllocator {
    uint32_t m_vtable;                /* +0x00 */
    uint32_t m_heapStart;             /* +0x04  m_allocation rounded up to 16 */
    uint32_t m_allocation;            /* +0x08  what the destructor frees */
    uint32_t m_freeLists[16];         /* +0x0C  one list per 16 bytes of size */
    uint32_t m_heapSize;              /* +0x4C  from m_heapStart to the end */
    uint32_t m_requestedSize;         /* +0x50 */
    uint32_t m_bytesUsed;             /* +0x54  node headers included */
    uint32_t m_bucketBytesUsed[16];   /* +0x58  by the bucket, a tag of each allocation */
    uint32_t m_bytesAvailable;        /* +0x98  over all free nodes */
    uint32_t m_allocCount;            /* +0x9C */
    uint32_t m_breakAllocIndex;       /* +0xA0  the number of the allocation that traps */
    uint32_t m_layerStart[4];         /* +0xA4  m_allocCount at the start of each open layer */
    uint32_t m_layerCount;            /* +0xB4 */
    uint8_t  m_unkB8;                 /* +0xB8  third constructor argument */
    uint8_t  m_isLocked;              /* +0xB9 */
    bool     m_isLogCounted;          /* +0xBA  the open log counts in g_activeLoggingAllocatorCount */
    uint8_t  m_padBB;                 /* +0xBB */
    uint32_t m_logStream;             /* +0xBC */
    uint8_t  m_flags;                 /* +0xC0  0x80: the heap owns m_allocation */
    uint8_t  m_padC1[3];              /* +0xC1 */
} sysMemSimpleAllocator;

/** Allocates memory and makes a heap of it. @ 0x82186CA8 */
void     sysMemSimpleAllocator_Constructor(sysMemSimpleAllocator* heap, uint32_t heapSize, uint32_t unkB8);
/** Uses the memory of the caller. Inlined in the original. */
void     sysMemSimpleAllocator_ConstructorInPlace(sysMemSimpleAllocator* heap, void* memory, uint32_t heapSize,
                                                  uint8_t unkB8);
/** Makes a heap out of one block of memory. @ 0x82187AE8 */
void     sysMemSimpleAllocator_Init(sysMemSimpleAllocator* heap, void* memory, uint32_t size);
/** The destructor. @ 0x82186D40 */
void     sysMemSimpleAllocator_Destroy(sysMemSimpleAllocator* heap);

void*    sysMemSimpleAllocator_Allocate(sysMemSimpleAllocator* heap, uint32_t size, uint32_t alignment);  /* [1] */
void     sysMemSimpleAllocator_Free(sysMemSimpleAllocator* heap, void* memory);                           /* [2] */
uint32_t sysMemSimpleAllocator_GetSize(const sysMemSimpleAllocator* heap, const void* memory);            /* [3] */
uint32_t sysMemSimpleAllocator_GetMemoryUsed(const sysMemSimpleAllocator* heap, uint32_t bucket);         /* [4] */
uint32_t sysMemSimpleAllocator_GetMemoryAvailable(const sysMemSimpleAllocator* heap);                     /* [5] */
uint32_t sysMemSimpleAllocator_GetLargestAvailableBlock(const sysMemSimpleAllocator* heap);               /* [6] */
void     sysMemSimpleAllocator_SetBreakAllocId(sysMemSimpleAllocator* heap, uint32_t allocId);            /* [7] */
void     sysMemSimpleAllocator_Lock(sysMemSimpleAllocator* heap);                                         /* [8] */
void     sysMemSimpleAllocator_Unlock(sysMemSimpleAllocator* heap);                                       /* [9] */
void     sysMemSimpleAllocator_SetLocked(sysMemSimpleAllocator* heap, bool locked);                       /* [10] */
bool     sysMemSimpleAllocator_IsLocked(const sysMemSimpleAllocator* heap);                               /* [11] */
void     sysMemSimpleAllocator_BeginLayer(sysMemSimpleAllocator* heap);                                   /* [13] */
void     sysMemSimpleAllocator_EndLayer(sysMemSimpleAllocator* heap, const char* name, const char* path); /* [14] */
void     sysMemSimpleAllocator_BeginLogging(sysMemSimpleAllocator* heap, const char* path, bool counted); /* [15] */
void     sysMemSimpleAllocator_EndLogging(sysMemSimpleAllocator* heap);                                   /* [16] */
void     sysMemSimpleAllocator_SanityCheck(sysMemSimpleAllocator* heap);                                  /* [19] */
bool     sysMemSimpleAllocator_IsValidPointer(const sysMemSimpleAllocator* heap, const void* memory);     /* [20] */

#ifdef __cplusplus
}
#endif
