/**
 * resource_map.hpp - pointers of objects that were loaded as a resource
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>
#include <new>

namespace rage {

/** Says where the segments of a resource were loaded. Only the part that is used here. */
struct ResourceMap {
    uint32_t m_unk00;
    uint32_t m_fileBase;     // +0x04  address the file was saved for
    uint32_t m_offsets[17];  // +0x08  per segment: what to add to an address; the number of segments is not certain
    uint32_t m_segmentSize;  // +0x4C
};
static_assert(sizeof(ResourceMap) == 0x50, "ResourceMap");

/** Turns the saved address in a pointer into the one where the object is now. */
template <typename T>
void Relocate(T*& pointer, const ResourceMap& map) {
    if (pointer != nullptr) {
        const uint32_t address = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(pointer));
        const uint32_t segment = (address - map.m_fileBase) / map.m_segmentSize;
        pointer = reinterpret_cast<T*>(static_cast<uintptr_t>(address + map.m_offsets[segment]));
    }
}

/** The same for a pointer that is declared as its 32-bit address. */
inline void Relocate(uint32_t& address, const ResourceMap& map) {
    if (address != 0) {
        address += map.m_offsets[(address - map.m_fileBase) / map.m_segmentSize];
    }
}

/** Relocates a pointer and restores the object it leads to. */
template <typename T>
void RelocateObject(T*& pointer, const ResourceMap& map) {
    Relocate(pointer, map);
    if (pointer != nullptr) {
        new (pointer) T(map);
    }
}

}  // namespace rage
