/**
 * resource_map.cpp — moves the pointers of a loaded resource
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage/resource_map.hpp"

extern "C" {
uint32_t KeTlsAlloc(void);                                          // @ 0x8258623C
void* KeTlsGetValue(uint32_t dwTlsIndex);                           // @ 0x8258621C
uint32_t KeTlsSetValue(uint32_t dwTlsIndex, void* lpTlsValue);      // @ 0x8258622C
}

/** Slot of the current map of each thread. The original takes 0 as "none yet". */
static uint32_t s_currentMapSlot = 0;       // @ 0x825F5AA8
/** Number of maps that exist, not read by the code that is known. */
static int32_t s_mapCount = 0;              // @ 0x826025FC

namespace rage {

static uint32_t GetCurrentMapSlot() {
    if (s_currentMapSlot == 0) {
        s_currentMapSlot = KeTlsAlloc();
    }
    return s_currentMapSlot;
}

/** datResourceMap::datResourceMap @ 0x82188190 | size: 0x90 */
datResourceMap::datResourceMap(void* resource, uint32_t fileBase, uint32_t unk48)
    : m_pResource(resource), m_fileBase(fileBase), m_unk48(unk48) {
    constexpr uint32_t kOneSegment = 0x7FFFFFFF;
    m_pPrevious = static_cast<datResourceMap*>(KeTlsGetValue(GetCurrentMapSlot()));
    KeTlsSetValue(GetCurrentMapSlot(), this);
    m_offsets[0] = static_cast<intptr_t>(reinterpret_cast<uintptr_t>(resource) - fileBase);
    m_segmentSize = kOneSegment;
    ++s_mapCount;
}

/** datResourceMap::~datResourceMap @ 0x82188220 | size: 0x60 */
datResourceMap::~datResourceMap() {
    KeTlsSetValue(GetCurrentMapSlot(), m_pPrevious);
    --s_mapCount;
}

}  // namespace rage
