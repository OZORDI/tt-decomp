/**
 * miniheap.cpp — allocator for memory that is only needed for a moment
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "miniheap.hpp"

#include "platform/host_address.h"
#include "platform/platform.h"
#include "rage/debug_log.h"
#include "rage/rage_allocator.h"

rage::miniheapState g_miniheap = {};           // @ 0x82602808
#if TT_PLATFORM_XBOX360
sysMemAllocator g_miniheapAllocator[1] = {{reinterpret_cast<const sysMemAllocatorVtable*>(0x82074BCC)}};  // @ 0x825D1C24  its destructor at exit is 0x82585B40
#else
// Callers use slot numbers of the original, which a class of the host compiler does not have.
static void* Allocate(sysMemAllocator*, uint32_t size, uint32_t alignment) {
    return rage::miniheapAllocator().rage::miniheapAllocator::Allocate(size, alignment);
}
static void Free(sysMemAllocator*, void*) {}
static bool IsBuildingResource(sysMemAllocator*) { return false; }
static const sysMemAllocatorVtable s_functions = {
    .Allocate = Allocate,
    .Free = Free,
    .IsBuildingResource = IsBuildingResource,
};
sysMemAllocator g_miniheapAllocator[1] = {{&s_functions}};
#endif

namespace rage {

/** miniheapAllocator::Allocate @ 0x823F89B8 | size: 0x80 [vtable slot 1] */
void* miniheapAllocator::Allocate(uint32_t size, uint32_t alignment) {
    // Small blocks are aligned to their own size class whatever the caller asks for.
    uint32_t alignMask;
    if (size <= 4) {
        alignMask = 3;
    } else if (size <= 8) {
        alignMask = 7;
    } else {
        alignMask = alignment - 1;
    }

    const uint32_t block = (g_miniheap.current + alignMask) & ~alignMask;
    g_miniheap.current = block + size;
    if (g_miniheap.current > g_miniheap.end) {
        rage_DebugLog("Miniheap overflow");
    }
    return HostPointer(block);
}

/** miniheapAllocator::GetUsedSize @ 0x823F8958 | size: 0x18 [vtable slot 4] */
uint32_t miniheapAllocator::GetUsedSize() const {
    return g_miniheap.current - g_miniheap.start;
}

/** miniheapAllocator::GetFreeSize @ 0x823F8970 | size: 0x18 [vtable slot 5] */
uint32_t miniheapAllocator::GetFreeSize() const {
    return g_miniheap.end - g_miniheap.current;
}

/** miniheapAllocator::IsInRange @ 0x823F8988 | size: 0x30 [vtable slot 20]: whether the address was handed out */
bool miniheapAllocator::IsInRange(uint32_t address) const {
    return address >= g_miniheap.start && address < g_miniheap.current;
}

}  // namespace rage
