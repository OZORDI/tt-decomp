/**
 * function_table.hpp — function tables in the layout of the console
 * Rockstar Presents Table Tennis
 *
 * The objects of XACT keep their original layout, and so the 32-bit address of a function table. The console reads the
 * function from the table. On a host src/platform/xact_functions.cpp has the functions for the same addresses.
 */
#pragma once

#include <cstdint>

#include "platform/host_address.h"

// A PowerPC build without TT_PLATFORM_XBOX360 is made to compare the code with the console's.
#if TT_PLATFORM_XBOX360 || defined(__powerpc__)
inline void* FunctionInTable(uint32_t table, uint32_t offset) {
    return reinterpret_cast<void*>(static_cast<uintptr_t>(*static_cast<uint32_t*>(HostPointer(table + offset))));
}
#else
/** Never null: for a function that is missing it reports the address once, and returns one that does nothing. */
void* FunctionInTable(uint32_t table, uint32_t offset);
#endif
