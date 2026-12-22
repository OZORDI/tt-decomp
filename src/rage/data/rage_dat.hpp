/**
 * rage_dat.hpp — data parsing and bit-buffer allocator interfaces
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

class dcamPolarCam;

/**
 * DrawDebugText @ 0x8227DEC0 | size: 0x114
 * Draws debug text with a drop shadow at (x, y), returns next Y position.
 */
int DrawDebugText(int x, int y, const char* text, std::uint32_t color);

namespace rage {

// Common RTTI root for many small RAGE data objects.
struct datBase {
    void* m_pVtable;
};

namespace datBitBuffer {

class Allocator {
public:
    virtual ~Allocator() = default;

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

class datSerialize {
public:
    virtual ~datSerialize();  // @ 0x822E7378
};

/**
 * dcamPolarCam_ProcessInput @ 0x823F7128 | size: 0x5D8
 * Moves the camera by its buttons. Returns true if anything changed.
 */
bool dcamPolarCam_ProcessInput(::dcamPolarCam* camera, float deltaTime);

class netBBAllocator {
public:
    virtual ~netBBAllocator();
    virtual bool CanAllocate(std::uint32_t sizeBytes) const;
    virtual void* Allocate(std::uint32_t sizeBytes);
    virtual void* GetBufferBase() const;

private:
    class Backend;
    Backend* m_pBackend = nullptr;
};

} // namespace rage
