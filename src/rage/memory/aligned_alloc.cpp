/**
 * aligned_alloc.cpp — memory with a larger alignment than operator new gives
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage/rage_allocator.h"
#include "rage/resource_memory.hpp"

extern "C" void* rage_Alloc(uint32_t byteCount);    // operator new @ 0x820DEC88

/**
 * sysMemAllocator_Allocate @ 0x821861A0 | size: 0x84
 *
 * The block that operator new returned is noted in front of the memory. When a
 * resource is built, its allocator does the alignment itself, because nothing
 * may be put between the blocks. `alignment` is a power of two and not smaller
 * than a pointer.
 */
void* sysMemAllocator_Allocate(uint32_t size, uint32_t alignment) {
    if (sysMemAllocator* const allocator = rage_GetThreadAllocator()) {
        if (allocator->vtable->IsBuildingResource(allocator)) {
            return rage_GetThreadAllocator()->vtable->Allocate(rage_GetThreadAllocator(), size, alignment);
        }
    }

    void* const block = rage_Alloc(size + alignment);
    const uintptr_t address = (reinterpret_cast<uintptr_t>(block) + alignment) & ~static_cast<uintptr_t>(alignment - 1);
    reinterpret_cast<void**>(address)[-1] = block;
    return reinterpret_cast<void*>(address);
}

/**
 * sysMemAllocator_Free @ 0x82186228 | size: 0x74
 *
 * Memory of a resource is not freed on its own.
 */
void sysMemAllocator_Free(void* memory) {
    if (sysMemAllocator* const allocator = rage_GetThreadAllocator()) {
        if (allocator->vtable->IsBuildingResource(allocator)) {
            return;
        }
    }
    if (!rage_FreeResourceMemory(memory) && memory != nullptr) {
        rage_free(static_cast<void**>(memory)[-1]);
    }
}
