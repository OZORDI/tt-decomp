/**
 * rage_misc.cpp — RAGE Engine Miscellaneous Systems
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 * 
 * Implements miniheap allocator and other utility classes.
 */

#include "rage_misc.hpp"
#include <cstdint>

void rage_debugLog(const char* fmt, ...);  // @ 0x8240E6D0, no-op in the shipped game

namespace {
    struct MiniheapState {
        uint32_t start;    // +0x00  first address of the heap
        uint32_t end;      // +0x04  address past the heap
        uint32_t current;  // +0x08  address of the next allocation
    };

    MiniheapState g_miniheap = {};  // @ 0x82602808  the one miniheap; all zero in the image
}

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
        rage_debugLog("Miniheap overflow");
    }
    return reinterpret_cast<void*>(static_cast<uintptr_t>(block));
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
