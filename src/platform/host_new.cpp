/**
 * host_new.cpp — operator new of the host build
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. There operator new takes memory from the heap of the calling thread
 * (rage_Alloc @ 0x820DEC88); here the memory comes from host_heap.c, like that of rage_Alloc. The plain forms of
 * operator delete are in rage/memory/resource_memory.cpp.
 */

#include <cstdlib>
#include <new>

#include "platform/host_heap.h"
#include "rage/resource_memory.hpp"

/** The compiler relies on it: 16 on most systems. */
static constexpr std::size_t kAlignment = __STDCPP_DEFAULT_NEW_ALIGNMENT__;

void* operator new(std::size_t size) {
    void* const memory = hostHeap_Allocate(size, kAlignment);
    if (memory == nullptr) {
        std::abort();
    }
    return memory;
}
void* operator new(std::size_t size, const std::nothrow_t&) noexcept { return hostHeap_Allocate(size, kAlignment); }
void* operator new(std::size_t size, std::align_val_t alignment) {
    void* const memory = hostHeap_Allocate(size, static_cast<std::size_t>(alignment));
    if (memory == nullptr) {
        std::abort();
    }
    return memory;
}
void* operator new[](std::size_t size) { return operator new(size); }
void* operator new[](std::size_t size, const std::nothrow_t&) noexcept { return hostHeap_Allocate(size, kAlignment); }
void* operator new[](std::size_t size, std::align_val_t alignment) { return operator new(size, alignment); }

/** As the plain operator delete: the blocks inside a loaded resource are not freed on their own. */
static void FreeBlock(void* memory) {
    if (memory != nullptr && !rage_FreeResourceMemory(memory)) {
        hostHeap_Free(memory);
    }
}

void operator delete(void* memory, const std::nothrow_t&) noexcept { FreeBlock(memory); }
void operator delete(void* memory, std::align_val_t) noexcept { FreeBlock(memory); }
void operator delete(void* memory, std::size_t, std::align_val_t) noexcept { FreeBlock(memory); }
void operator delete[](void* memory) noexcept { FreeBlock(memory); }
void operator delete[](void* memory, std::size_t) noexcept { FreeBlock(memory); }
void operator delete[](void* memory, const std::nothrow_t&) noexcept { FreeBlock(memory); }
void operator delete[](void* memory, std::align_val_t) noexcept { FreeBlock(memory); }
void operator delete[](void* memory, std::size_t, std::align_val_t) noexcept { FreeBlock(memory); }
