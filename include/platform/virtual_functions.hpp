/**
 * virtual_functions.hpp — virtual functions of objects that keep the layout of the console
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. Such an object begins with the 32-bit address of its class's function table in the
 * original program. The console reads the function there. A host has no such table: src/platform/virtual_functions.cpp
 * knows our functions for the same address. The object may also be one of a C++ class of the host, with a table of its own.
 */
#pragma once

#include <cstdint>

#include "platform/host_address.h"

// A PowerPC build without TT_PLATFORM_XBOX360 is made to compare the code with the console's.
#if TT_PLATFORM_XBOX360 || defined(__powerpc__)
inline void* VirtualFunction(const void* object, int slot) {
    const uint32_t* const table = HostPointerTo<const uint32_t>(*static_cast<const uint32_t*>(object));
    return reinterpret_cast<void*>(static_cast<uintptr_t>(table[slot]));
}
#else
/**
 * The function in `slot`, counted as on the console, where slot 0 of a class with a destructor deletes the object.
 * For a function that we do not have it names the table and the slot, and ends the program.
 */
void* VirtualFunction(const void* object, int slot);
#endif
