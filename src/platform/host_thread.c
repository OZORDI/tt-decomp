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

static void* Allocate(sysMemAllocator* self, uint32_t size, uint32_t alignment)
{
    (void)self;
    return hostHeap_Allocate(size, alignment);
}

static void Free(sysMemAllocator* self, void* memory)
{
    (void)self;
    hostHeap_Free(memory);
}

static uint32_t GetSize(sysMemAllocator* self, const void* memory)
{
    (void)self;
    return hostHeap_GetSize(memory);
}

static uint32_t GetMemoryAvailable(sysMemAllocator* self)
{
    (void)self;
    return hostHeap_GetAvailable();
}

static bool IsBuildingResource(sysMemAllocator* self)
{
    (void)self;
    return false;
}

/* The other functions stay null: nothing calls them for the heap of a thread. */
static const sysMemAllocatorVtable s_hostHeapFunctions = {
    .Allocate = Allocate,
    .Free = Free,
    .GetSize = GetSize,
    .GetMemoryAvailable = GetMemoryAvailable,
    .IsBuildingResource = IsBuildingResource,
};
static sysMemAllocator s_hostHeap = { &s_hostHeapFunctions };

uint32_t* rage_GetThreadBlock(void)
{
    static _Thread_local uint32_t block[kThreadBlockWords];
    if (block[kThreadCurrentHeap] == 0) {
        block[kThreadCurrentHeap] = HostAddress(&s_hostHeap);
        block[kThreadBaseHeap] = HostAddress(&s_hostHeap);
    }
    return block;
}
