/**
 * array_delete.hpp — delete[] for arrays that may be part of a loaded resource file
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "platform/platform.h"

#if !TT_PLATFORM_XBOX360
#include <type_traits>

bool hostResource_Contains(const void* pointer);    // rage/resource_memory.hpp
#endif

/**
 * delete[]
 *
 * For elements with a destructor it reads their number in front of them. The original's files have it there, those of
 * the host do not.
 *
 * @param count The number of elements that the memory was made for. Only the host uses it.
 */
template <class T> void DeleteArray(T* elements, [[maybe_unused]] int count) {
#if !TT_PLATFORM_XBOX360
    if constexpr (!std::is_trivially_destructible_v<T>) {
        if (hostResource_Contains(elements)) {
            while (count > 0) {
                elements[--count].~T();
            }
            return;
        }
    }
#endif
    delete[] elements;
}
