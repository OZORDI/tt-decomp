/**
 * field_access.hpp — members of library objects by their offset
 *
 * For the parts of the console's libraries whose classes are not described. Pointers stored in
 * such objects are 32 bits wide. The game's own classes have members; it does not use this file.
 */
#pragma once

#include <stdint.h>

#include "platform/host_address.h"

template <typename T>
inline T& FieldAt(void* object, uint32_t offset) {
    return *reinterpret_cast<T*>(static_cast<uint8_t*>(object) + offset);
}

template <typename T>
inline const T& FieldAt(const void* object, uint32_t offset) {
    return *reinterpret_cast<const T*>(static_cast<const uint8_t*>(object) + offset);
}

// Address of an object embedded at `offset`.
inline void* SubObject(void* object, int32_t offset) {
    return static_cast<uint8_t*>(object) + offset;
}

// Pointer stored as a 32-bit address at `offset`.
inline void* PointerAt(const void* object, uint32_t offset) {
    return HostPointer(FieldAt<uint32_t>(object, offset));
}

// Function in slot `slot` of the vtable whose address is the first word of the
// object. `Fn` is the function pointer type, including the object parameter.
template <typename Fn>
inline Fn VirtualSlot(const void* object, uint32_t slot) {
    return reinterpret_cast<Fn>(PointerAt(PointerAt(object, 0), slot * 4));
}
