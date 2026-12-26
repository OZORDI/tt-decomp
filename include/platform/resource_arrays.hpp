/**
 * resource_arrays.hpp — arrays of objects with a destructor that can be part of a loaded resource file
 * Rockstar Presents Table Tennis
 *
 * delete[] reads the number of elements in front of the array. The files of the host do not have it at that place.
 */
#pragma once

#include "platform/platform.h"

#if TT_PLATFORM_XBOX360
// Not functions, so that nothing of them is left in the code of the game.
#define hostResource_DeleteArray(array, count) delete[] (array)
#define hostResource_GetArrayLength(array, stored, count) (stored)
#else
#include <type_traits>

bool hostResource_Contains(const void* pointer);    // rage/resource_memory.hpp

/**
 * delete[].
 * @param count The number of elements in use. Only needed for an array in a file: elements of a file that are not in
 *              use have never been placed.
 */
template <typename T>
inline void hostResource_DeleteArray(T* array, int count) {
    if constexpr (!std::is_trivially_destructible_v<T>) {
        if (hostResource_Contains(array)) {
            while (count > 0) {
                array[--count].~T();
            }
            return;
        }
    }
    delete[] array;
}

/**
 * For code that reads the number in front of an array itself.
 * @param stored That number.
 * @param count The number as the owner of the array has it, which counts for an array in a file.
 */
inline int hostResource_GetArrayLength(const void* array, int stored, int count) {
    return hostResource_Contains(array) ? count : stored;
}
#endif
