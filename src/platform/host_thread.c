/**
 * host_thread.c - the heap of each thread in the host build
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. Code that allocates through the heap of the thread gets this one, unless it has
 * chosen another. All threads share its memory.
 */

#include "platform/host_heap.h"
#include "platform/host_thread.h"
#include "rage/rage_allocator.h"

#include <stdatomic.h>

static void* Allocate(rageAllocator* self, uint32_t size, uint32_t alignment)
{
    (void)self;
    return hostHeap_Allocate(size, alignment);
}

static void Free(rageAllocator* self, void* memory)
{
    (void)self;
    hostHeap_Free(memory);
}

static uint32_t GetSize(rageAllocator* self, const void* memory)
{
    (void)self;
    return hostHeap_GetSize(memory);
}

/* The host's heap does not count by buckets. */
static uint32_t GetMemoryUsed(rageAllocator* self, uint32_t bucket)
{
    (void)self;
    (void)bucket;
    return 0;
}

static uint32_t GetMemoryAvailable(rageAllocator* self)
{
    (void)self;
    return hostHeap_GetAvailable();
}

static bool IsBuildingResource(rageAllocator* self)
{
    (void)self;
    return false;
}

/* The host's heap has a lock of its own. It keeps no record of the allocations, so the options that report on them have
 * no effect. */
static void DoNothing(rageAllocator* self)
{
    (void)self;
}

static void Destroy(rageAllocator* self, uint32_t flags)
{
    (void)self;
    (void)flags;
}

static void SetBreakAllocId(rageAllocator* self, uint32_t allocId)
{
    (void)self;
    (void)allocId;
}

static void SetLocked(rageAllocator* self, bool locked)
{
    (void)self;
    (void)locked;
}

static bool IsLocked(rageAllocator* self)
{
    (void)self;
    return false;
}

static void EndLayer(rageAllocator* self, const char* name, const char* path)
{
    (void)self;
    (void)name;
    (void)path;
}

static void BeginLogging(rageAllocator* self, const char* path, bool withStack)
{
    (void)self;
    (void)path;
    (void)withStack;
}

static const rageAllocatorVtable s_hostHeapFunctions = {
    .Destroy = Destroy,
    .Allocate = Allocate,
    .Free = Free,
    .GetSize = GetSize,
    .GetMemoryUsed = GetMemoryUsed,
    .GetMemoryAvailable = GetMemoryAvailable,
    .GetLargestAvailableBlock = GetMemoryAvailable,
    .SetBreakAllocId = SetBreakAllocId,
    .Lock = DoNothing,
    .Unlock = DoNothing,
    .SetLocked = SetLocked,
    .IsLocked = IsLocked,
    .BeginLayer = DoNothing,
    .EndLayer = EndLayer,
    .BeginLogging = BeginLogging,
    .EndLogging = DoNothing,
    .IsBuildingResource = IsBuildingResource,
};
static rageAllocator s_hostHeap = { &s_hostHeapFunctions };

uint32_t* rage_GetThreadBlock(void)
{
    static _Thread_local uint32_t block[kThreadBlockWords];
    if (block[kThreadCurrentHeap] == 0) {
        block[kThreadCurrentHeap] = HostAddress(&s_hostHeap);
        block[kThreadBaseHeap] = HostAddress(&s_hostHeap);
    }
    return block;
}

uint32_t rage_GetThreadNumber(void)
{
    static atomic_uint s_threadCount;
    static _Thread_local uint32_t number;
    if (number == 0) {
        number = atomic_fetch_add(&s_threadCount, 1) + 1;
    }
    return number;
}
