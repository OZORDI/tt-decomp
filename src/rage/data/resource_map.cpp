/**
 * resource_map.cpp - pointers of objects that were loaded as a resource
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "resource_map.hpp"

#include "xam/kernel.h"

uint32_t g_currentResourceMapSlot = 0;  // @ 0x825F5AA8

/** Number of maps that exist, not read by the code that is known. */
int32_t g_resourceMapCount = 0;  // @ 0x826025FC

namespace rage {

/** ResourceMap::ResourceMap @ 0x82188190 | size: 0x90 */
ResourceMap::ResourceMap(void* resource, uint32_t fileBase, uint32_t size)
    : m_begin(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(resource))), m_fileBase(fileBase), m_size(size) {
    constexpr uint32_t kOneSegment = 0x7FFFFFFF;
    m_previous = const_cast<ResourceMap*>(GetCurrent());
    KeTlsSetValue(GetCurrentSlot(), this);
    m_offsets[0] = m_begin - fileBase;
    m_segmentSize = kOneSegment;
    ++g_resourceMapCount;
}

/** ResourceMap::~ResourceMap @ 0x82188220 | size: 0x60 */
ResourceMap::~ResourceMap() {
    KeTlsSetValue(GetCurrentSlot(), m_previous);
    --g_resourceMapCount;
}

/** SavedVector::Relocate @ 0x8222CCF8 | size: 0xA0 */
void SavedVector::Relocate(const ResourceMap& map) {
    map.Fixup(m_storageEnd);
    map.Fixup(m_begin);
    map.Fixup(m_end);
}

}  // namespace rage

/** FixupResourcePointer @ 0x82121B00 | size: 0xF4 */
void FixupResourcePointer(void* pointerField) {
    using rage::ResourceMap;
    uint32_t& address = *static_cast<uint32_t*>(pointerField);
    if (ResourceMap::GetCurrent() != nullptr && ResourceMap::GetCurrent()->Contains(pointerField)) {
        const ResourceMap& map = *ResourceMap::GetCurrent();
        rage::Relocate(address, map);
    } else {
        address = 0;
    }
}
