/**
 * ph_resource.hpp — pointers of objects that are loaded in place. Private to src/physics.
 */
#pragma once

#include "ph_bound_layout.hpp"
#include "graphics/grc_texture.hpp"

/** Moves a pointer to where the resource was loaded. */
inline void phResource_Fixup(uint32_t* pointer, const grcResourceMap* map) {
    if (*pointer != 0) {
        *pointer = map->GetOffset(*pointer) + *pointer;
    }
}

/** Whether the resource that is being loaded now holds this pointer, and it is not null. */
inline bool phResource_IsLoading(const uint32_t* pointer) {
    return grcResourceMap::GetCurrent() != nullptr && *pointer != 0 &&
           grcResourceMap::GetCurrent()->Contains(pointer);
}
