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

/** rage::datParserRecord — vtable @ 0x82037494, 0x58 bytes. A named value of a parser. */
class datParserRecord {
public:
    /** Destructor @ 0x82177850 | size: 0x50, body @ 0x82177A68 */
    virtual ~datParserRecord();

    /**
     * Cleanup @ 0x82177A68 | size: 0x68
     * Deletes the owned sub-object when m_type == 10 (pointer-owning record).
     */
    void Cleanup();

private:
    friend class datParser;

    std::int32_t m_type;            // +0x04  record type (10 = pointer-owning)
    std::uint8_t m_pad08[0x44];     // +0x08..+0x4B
    datBase* m_pOwnedObject;        // +0x4C  owned sub-object (deleted if type==10)
    std::uint32_t m_unk50;          // +0x50
    datParserRecord* m_pNext;       // +0x54
};

/** rage::datParser — vtable @ 0x820374A0. The first 64 records need no allocation. */
class datParser {
public:
    /** Destructor @ 0x82177950 | size: 0x50, body @ 0x821779A0 | size: 0xC8 */
    virtual ~datParser();

private:
    static constexpr int kNumPooledRecords = 64;

    std::uint8_t m_unk04[0x48];                   // +0x04
    datParserRecord* m_pFirstRecord;              // +0x4C
    std::uint32_t m_unk50;                        // +0x50
    datParserRecord m_records[kNumPooledRecords]; // +0x54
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
