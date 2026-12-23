/**
 * array_alloc.cpp — Element allocation separated from tokenizer/parser code.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * They allocate through operator new of the game (rage_Alloc), which goes to the
 * heap of the calling thread. A count that overflows prints a message and ends
 * the program: the original calls puts (0x82431F08) and exit (0x8242FB40).
 */

#include "rage/array_alloc.hpp"

#include <stdio.h>
#include <stdlib.h>

extern "C" {
extern "C" void* rage_Alloc(std::uint32_t byteCount);                    // @ 0x820DEC88 (was xe_EC88)
}

namespace {
// Original NUL-terminated bytes at 0x8202E2B8, including the embedded newline.
constexpr char ALLOCATION_OVERFLOW_MESSAGE[] = "out of memory\n";
}

/** stlAllocator_AllocateUint8 @ 0x8222D588 (was fiAsciiTokenizer_D588_g) | size: 0x60 — allocate count raw bytes. */
extern "C" void* stlAllocator_AllocateUint8(void* allocatorContext, std::uint32_t count) {
    (void)allocatorContext;
    // Its unsigned comparison against UINT32_MAX cannot reject a uint32_t count.
    return count == 0 ? nullptr : rage_Alloc(count);
}

/** stlAllocator_AllocateUint16 @ 0x822DF168 (was fiAsciiTokenizer_F168_g) | size: 0x64 — allocate two-byte elements. */
extern "C" void* stlAllocator_AllocateUint16(void* allocatorContext, std::uint32_t count) {
    (void)allocatorContext;
    if (count > 0x7FFFFFFFu) {
        puts(ALLOCATION_OVERFLOW_MESSAGE);
        exit(1);
    }
    return count == 0 ? nullptr : rage_Alloc(count * 2u);
}

/** stlAllocator_AllocateUint32 @ 0x820E76D8 (was fiAsciiTokenizer_76D8_g) | size: 0x64 — allocate four-byte elements. */
extern "C" void* stlAllocator_AllocateUint32(void* allocatorContext, std::uint32_t count) {
    (void)allocatorContext;
    if (count > 0x3FFFFFFFu) {
        puts(ALLOCATION_OVERFLOW_MESSAGE);
        exit(1);
    }
    return count == 0 ? nullptr : rage_Alloc(count * 4u);
}

/** stlAllocator_Allocate16Bytes @ 0x82238598 (was fiAsciiTokenizer_8598_g) | size: 0x64 — allocate sixteen-byte elements. */
extern "C" void* stlAllocator_Allocate16Bytes(void* allocatorContext, std::uint32_t count) {
    (void)allocatorContext;
    if (count > 0x0FFFFFFFu) {
        puts(ALLOCATION_OVERFLOW_MESSAGE);
        exit(1);
    }
    return count == 0 ? nullptr : rage_Alloc(count * 16u);
}

/**
 * stlVector_Constructor @ 0x8222CC50 (was fiAsciiTokenizer_CC50_g) | size: 0xA8
 *
 * Clear the array header, allocate and fill its storage, then return the header.
 * Clearing precedes even the overflow diagnostic and allocation call. A zero
 * count neither reads fillValue nor performs arithmetic on a null pointer.
 */
extern "C" DynArrayU32* stlVector_Constructor(DynArrayU32* array, std::uint32_t count,
                                               const std::uint32_t* fillValue) {
    array->m_pBegin = nullptr;
    array->m_pEnd = nullptr;
    array->m_pCapacityEnd = nullptr;
    if (count > 0x3FFFFFFFu) {
        puts(ALLOCATION_OVERFLOW_MESSAGE);
        exit(1);
    }
    if (count == 0) {
        return array;
    }

    auto* data = static_cast<std::uint32_t*>(rage_Alloc(count * 4u));
    array->m_pBegin = data;
    array->m_pEnd = data;
    array->m_pCapacityEnd = data + count;

    std::uint32_t* destination = data;
    for (std::uint32_t remaining = count; remaining != 0; --remaining) {
        *destination = *fillValue;
        ++destination;
    }
    array->m_pEnd = destination;
    return array;
}

// ─────────────────────────────────────────────────────────────────────────────
// Other template copies of the STL library (STLport) in the original
//
// The port gets them from std::vector and std::basic_string, so they have no
// source here. Which member each one is follows from its code.
//
// std::vector, elements of 4 bytes (floats, pointers)
//   vector(n, value)               0x8222EA28
//   vector(const vector&)          0x8222EAB0
//   operator=                      0x8222D150
//   resize(n, value)               0x822330F0
//   erase(first, last)             0x822331A8
//   fill insert, room / no room    0x8222D7E8, 0x8222D278
// std::vector, elements of 8 bytes: destructor 0x8222EB58, end test of its reverse loop 0x82234330
// std::vector, elements of 12 bytes (mfRegistrationTrack::Point)
//   resize(n, value)               0x82236E40
//   fill insert, room / no room    0x822377E8, 0x82237618
// std::vector, elements of 32 bytes (mfRootSample): push_back without room 0x82234210
// std::vector, elements of 64 bytes (mfMatrix)
//   resize(n, value)               0x8222CD98
//   fill insert, room / no room    0x8222DAF0, 0x8222D958
//   copy to new storage            0x8222DDD0
// std::string
//   basic_string(const char*)      0x8222CF40
//   first storage                  0x8222CEB8
//   construct from a range         0x8222D480
//   assign from a range            0x8222CFA8
//   append of a range              0x8222D5E8
//   copy to new storage            0x8222DD78
// std::wstring (the static strings "true" and "false" at 0x8262F2B8 and 0x8262F310)
//                                  0x822DEFD0, 0x822DF060, 0x822DF1D0
// ─────────────────────────────────────────────────────────────────────────────

// Compatibility aliases: no second copy of the allocation/overflow policy.
extern "C" std::uint8_t* fiAsciiTokenizer_AllocateByteArray(void* allocatorContext, std::uint32_t count) {
    return static_cast<std::uint8_t*>(stlAllocator_AllocateUint8(allocatorContext, count));
}

extern "C" std::uint16_t* fiAsciiTokenizer_AllocateUint16Array(void* allocatorContext, std::uint32_t count) {
    return static_cast<std::uint16_t*>(stlAllocator_AllocateUint16(allocatorContext, count));
}

extern "C" std::uint32_t* fiAsciiTokenizer_AllocateUint32Array(void* allocatorContext, std::uint32_t count) {
    return static_cast<std::uint32_t*>(stlAllocator_AllocateUint32(allocatorContext, count));
}
