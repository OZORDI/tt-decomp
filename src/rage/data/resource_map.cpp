/**
 * resource_map.cpp - pointers of objects that were loaded as a resource
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "resource_map.hpp"

/** snListNode_Init @ 0x82121B00 | size: 0xF4 */
void snListNode_Init(void* pointerField) {
    using rage::ResourceMap;
    uint32_t& address = *static_cast<uint32_t*>(pointerField);
    if (ResourceMap::GetCurrent() != nullptr && ResourceMap::GetCurrent()->Contains(pointerField)) {
        const ResourceMap& map = *ResourceMap::GetCurrent();
        rage::Relocate(address, map);
    } else {
        address = 0;
    }
}
