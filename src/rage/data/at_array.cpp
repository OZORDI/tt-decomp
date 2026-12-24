/**
 * at_array.cpp — growing array, for code that keeps its arrays untyped
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage/at_array.hpp"

/**
 * atArray<T*>::Append @ 0x822665C0 | size: 0xD8
 *
 * All arrays of pointers share this instance, which always grows by 16.
 * Returns the new element, which the caller fills.
 */
extern "C" void* atPtrArray_Append(void* array, int /*growBy*/) {
    return &static_cast<atArray<void*>*>(array)->Append(16);
}
