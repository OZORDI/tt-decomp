/**
 * netBBAllocator.hpp — heap for the buffers of network messages
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "game/network/net_io_bit_buffer.hpp"

namespace rage {

/** rage::netBBAllocator — vtable @ 0x8204EF34 */
class netBBAllocator final : public datBitBuffer::Allocator {
public:
    ~netBBAllocator() override;                               // [0] @ 0x82239070
    bool CanAllocate(std::uint32_t sizeBytes) const override; // [1] @ 0x82238FF0
    void* Allocate(std::uint32_t sizeBytes) override;         // [2] @ 0x82239040
    void Free(void* memory) override;                         // [3] @ 0x82239058

    /** Creates the heap that the blocks come from. Inlined in the original. */
    void CreateHeap(std::uint32_t heapSize);

private:
    // Functions of sysMemAllocator that are used here.
    class Heap {
    public:
        virtual ~Heap() = default;                                            // [0]
        virtual void* Allocate(std::uint32_t sizeBytes, std::uint32_t align) = 0;   // [1]
        virtual void Free(void* memory) = 0;                                  // [2]
        virtual std::uint32_t GetSize(void* memory) = 0;                      // [3]
        virtual std::uint32_t GetMemoryUsed(int bucket) = 0;                  // [4]
        virtual std::uint32_t GetMemoryAvailable() = 0;                       // [5]
    };

    Heap* m_pHeap = nullptr;   // +0x04  a sysMemSimpleAllocator
};

} // namespace rage
