/**
 * array_alloc.hpp — storage for the arrays of the STL library
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

/** The three pointers of a std::vector of 4-byte elements. */
struct DynArrayU32 {
    std::uint32_t* m_pBegin;
    std::uint32_t* m_pEnd;
    std::uint32_t* m_pCapacityEnd;
};

extern "C" {

// Room for `count` elements, null for none. The first argument is the allocator object, which has no data and is not used.
// Too large a count prints "out of memory" and ends the program.
void* stlAllocator_AllocateUint8(void* allocatorContext, std::uint32_t count); // @ 0x8222D588 | size: 0x60
void* stlAllocator_AllocateUint16(void* allocatorContext, std::uint32_t count); // @ 0x822DF168 | size: 0x64
void* stlAllocator_AllocateUint32(void* allocatorContext, std::uint32_t count); // @ 0x820E76D8 | size: 0x64
void* stlAllocator_Allocate16Bytes(void* allocatorContext, std::uint32_t count); // @ 0x82238598 | size: 0x64

// std::vector(count, value). It reads the value again for each element.
DynArrayU32* stlVector_Constructor(DynArrayU32* array, std::uint32_t count,
                                   const std::uint32_t* fillValue); // @ 0x8222CC50 | size: 0xA8

} // extern "C"
