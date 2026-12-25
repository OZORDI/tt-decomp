/**
 * rage_allocator.h — the interface of the engine's heaps, sysMemAllocator
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Each thread has a current allocator, the second word of its thread-local
 * storage. In the host build that is a stand-in, see platform/host_thread.h.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct sysMemAllocator sysMemAllocator;

/** Slots without an address in the comment are empty in every allocator of the game. */
typedef struct sysMemAllocatorVtable {
    void     (*Destroy)(sysMemAllocator* self, uint32_t flags);                       /* [0] */
    void*    (*Allocate)(sysMemAllocator* self, uint32_t size, uint32_t alignment);   /* [1] */
    void     (*Free)(sysMemAllocator* self, void* memory);                            /* [2] */
    uint32_t (*GetSize)(sysMemAllocator* self, const void* memory);                   /* [3] */
    uint32_t (*GetMemoryUsed)(sysMemAllocator* self, uint32_t bucket);                /* [4] */
    uint32_t (*GetMemoryAvailable)(sysMemAllocator* self);                            /* [5] */
    uint32_t (*GetLargestAvailableBlock)(sysMemAllocator* self);                      /* [6] */
    void     (*SetBreakAllocId)(sysMemAllocator* self, uint32_t allocId);             /* [7] */
    void     (*Lock)(sysMemAllocator* self);                                          /* [8] */
    void     (*Unlock)(sysMemAllocator* self);                                        /* [9] */
    void     (*SetLocked)(sysMemAllocator* self, bool locked);                        /* [10] */
    bool     (*IsLocked)(sysMemAllocator* self);                                      /* [11] */
    void*    m_reservedAfterIsLocked;                                               /* [12] purpose unknown */
    void     (*BeginLayer)(sysMemAllocator* self);                                    /* [13] */
    void     (*EndLayer)(sysMemAllocator* self, const char* name, const char* path);  /* [14] */
    void     (*BeginLogging)(sysMemAllocator* self, const char* path, bool withStack);/* [15] */
    void     (*EndLogging)(sysMemAllocator* self);                                    /* [16] */
    /** True for the allocator that resource files are built with. */
    bool     (*IsBuildingResource)(sysMemAllocator* self);                            /* [17] */
} sysMemAllocatorVtable;

struct sysMemAllocator {
    const sysMemAllocatorVtable* vtable;  /* +0x00 */
};

/** The calling thread's allocator; null in the host build, for callers that report on the state of the heap. */
static inline sysMemAllocator* rage_GetThreadAllocator(void)
{
#if defined(__powerpc__)
    sysMemAllocator** const* threadData;
    __asm__("mr %0,13" : "=r"(threadData));
    return (*threadData)[1];
#else
    return NULL;
#endif
}

/** Operator delete. @ 0x820C00C0 */
void rage_free(void* memory);

/** Allocates with any alignment, also from the allocator that builds resources. @ 0x821861A0 */
void* sysMemAllocator_Allocate(uint32_t size, uint32_t alignment);
/** Frees what sysMemAllocator_Allocate returned. @ 0x82186228 */
void sysMemAllocator_Free(void* memory);

#ifdef __cplusplus
}
#endif
