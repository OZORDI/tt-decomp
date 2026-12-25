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

typedef struct rageAllocator rageAllocator;

/** Slots without an address in the comment are empty in every allocator of the game. */
typedef struct rageAllocatorVtable {
    void     (*Destroy)(rageAllocator* self, uint32_t flags);                       /* [0] */
    void*    (*Allocate)(rageAllocator* self, uint32_t size, uint32_t alignment);   /* [1] */
    void     (*Free)(rageAllocator* self, void* memory);                            /* [2] */
    uint32_t (*GetSize)(rageAllocator* self, const void* memory);                   /* [3] */
    uint32_t (*GetMemoryUsed)(rageAllocator* self, uint32_t bucket);                /* [4] */
    uint32_t (*GetMemoryAvailable)(rageAllocator* self);                            /* [5] */
    uint32_t (*GetLargestAvailableBlock)(rageAllocator* self);                      /* [6] */
    void     (*SetBreakAllocId)(rageAllocator* self, uint32_t allocId);             /* [7] */
    void     (*Lock)(rageAllocator* self);                                          /* [8] */
    void     (*Unlock)(rageAllocator* self);                                        /* [9] */
    void     (*SetLocked)(rageAllocator* self, bool locked);                        /* [10] */
    bool     (*IsLocked)(rageAllocator* self);                                      /* [11] */
    void*    m_reservedAfterIsLocked;                                               /* [12] purpose unknown */
    void     (*BeginLayer)(rageAllocator* self);                                    /* [13] */
    void     (*EndLayer)(rageAllocator* self, const char* name, const char* path);  /* [14] */
    void     (*BeginLogging)(rageAllocator* self, const char* path, bool withStack);/* [15] */
    void     (*EndLogging)(rageAllocator* self);                                    /* [16] */
    /** True for the allocator that resource files are built with. */
    bool     (*IsBuildingResource)(rageAllocator* self);                            /* [17] */
} rageAllocatorVtable;

struct rageAllocator {
    const rageAllocatorVtable* vtable;  /* +0x00 */
};

/** The calling thread's allocator; null in the host build, for callers that report on the state of the heap. */
static inline rageAllocator* rage_GetThreadAllocator(void)
{
#if defined(__powerpc__)
    rageAllocator** const* threadData;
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
