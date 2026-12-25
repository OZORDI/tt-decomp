/**
 * miniheap.hpp — allocator for memory that is only needed for a moment
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

namespace rage {

/** Hands out one piece of memory from start to end; nothing is freed.  [vtable @ 0x82074BCC, base sysMemAllocator] */
struct miniheapAllocator {
    virtual ~miniheapAllocator() = default;
    virtual void* Allocate(uint32_t size, uint32_t alignment);  // [1]  @ 0x823F89B8
    virtual uint32_t GetUsedSize() const;                       // [4]  @ 0x823F8958
    virtual uint32_t GetFreeSize() const;                       // [5]  @ 0x823F8970
    virtual bool IsInRange(uint32_t address) const;             // [20] @ 0x823F8988
};

/** Memory of all miniheapAllocators. */
struct miniheapState {
    uint32_t start;    // +0x00
    uint32_t end;      // +0x04
    uint32_t current;  // +0x08  the next allocation starts here
};

}  // namespace rage

extern rage::miniheapState g_miniheap;   // @ 0x82602808
extern struct sysMemAllocator g_miniheapAllocator[1];  // @ 0x825D1C24  the miniheapAllocator; it is only a vtable
