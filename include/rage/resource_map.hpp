/**
 * resource_map.hpp — moves the pointers of a loaded resource
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A resource file is an image of the objects in it. Every object has a
 * constructor that leaves the fields alone, apart from the virtual table, and
 * adds to each pointer the distance its segment has moved.
 *
 * cvResourceMap (cv_ui.hpp) and the word based code in src/anim describe the
 * same object.
 */
#pragma once

#include <cstdint>

namespace rage {

class datResourceMap {
public:
    datResourceMap(void* resource, uint32_t fileBase, uint32_t unk48);  // @ 0x82188190
    ~datResourceMap();                                                  // @ 0x82188220

    /** Moves a pointer unless it is null. */
    template <typename T>
    void Fix(T*& pointer) const {
        if (pointer != nullptr) {
            const uint32_t segment = (static_cast<uint32_t>(reinterpret_cast<uintptr_t>(pointer)) - m_fileBase) / m_segmentSize;
            pointer = reinterpret_cast<T*>(reinterpret_cast<uintptr_t>(pointer) + m_offsets[segment]);
        }
    }

    /** The same for a pointer that is kept as a 32-bit address. */
    void FixAddress(uint32_t& address) const {
        if (address != 0) {
            address += static_cast<uint32_t>(m_offsets[(address - m_fileBase) / m_segmentSize]);
        }
    }

private:
    void* m_pResource;              // +0x00
    uint32_t m_fileBase;            // +0x04  address the file was saved for
    intptr_t m_offsets[16];         // +0x08  per segment: what to add to a pointer
    uint32_t m_unk48;               // +0x48
    uint32_t m_segmentSize;         // +0x4C
    datResourceMap* m_pPrevious;    // +0x50  map that was current for this thread
};

}  // namespace rage
