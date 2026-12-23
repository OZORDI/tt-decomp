/**
 * rage_dat.hpp — data parsing and bit-buffer allocator interfaces
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "rage/data/dat_base.hpp"
#include <cstdint>

/**
 * DrawDebugText @ 0x8227DEC0 | size: 0x114
 * Draws debug text with a drop shadow at (x, y), returns next Y position.
 */
int DrawDebugText(int x, int y, const char* text, std::uint32_t color);

namespace rage {

namespace datBitBuffer {

class Allocator {
public:
    virtual ~Allocator() = default;    // [0] @ 0x82238FA8, also of the default allocator

    virtual bool CanAllocate(std::uint32_t sizeBytes) const = 0;
    virtual void* Allocate(std::uint32_t sizeBytes) = 0;
    virtual void Free(void* memory) = 0;
};

} // namespace datBitBuffer

class datBitBufferDefaultAllocator final : public datBitBuffer::Allocator {
public:
    bool CanAllocate(std::uint32_t sizeBytes) const override;
    void* Allocate(std::uint32_t sizeBytes) override;
    void Free(void* memory) override;
};

} // namespace rage
