/**
 * ph_field_access.hpp — access to original-layout objects by byte offset.
 * Private to src/physics.
 *
 * The class declarations under ph_physics.hpp list fields with the offsets
 * found in the binary, but several lists overlap and all of them are preceded
 * by a compiler vtable pointer, so the compiler does not place the members at
 * those offsets. Code that has to match the original layout goes through these
 * helpers. Pointers stored inside such objects are 32 bits wide.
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

inline uint32_t AddressOf(const void* object) {
    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(object));
}

// Function in slot `slot` of the vtable whose address is the first word of the
// object. `Fn` is the function pointer type, including the object parameter.
template <typename Fn>
inline Fn VirtualSlot(const void* object, uint32_t slot) {
    return reinterpret_cast<Fn>(PointerAt(PointerAt(object, 0), slot * 4));
}
