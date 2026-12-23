/**
 * array_alloc.hpp — Recovered element-allocation and array-initialization helpers.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The index's fiAsciiTokenizer prefix is retained for symbol lookup; these
 * routines do not parse tokens. All pointers below are host-native. A PPC32
 * allocator context or returned guest address needs a separate runtime adapter.
 */
#pragma once

#include <cstdint>

/** Existing native three-pointer record; not the original 12-byte guest record. */
struct DynArrayU32 {
    std::uint32_t* m_pBegin;
    std::uint32_t* m_pEnd;
    std::uint32_t* m_pCapacityEnd;
};

extern "C" {

// The original count is in r4, not r3. allocatorContext is the unused first
// argument and is never dereferenced. Zero count returns null without allocating.
// Multiplication overflow reports the original diagnostic, then exits with code 1.
void* stlAllocator_AllocateUint8(void* allocatorContext, std::uint32_t count); // @ 0x8222D588 (was fiAsciiTokenizer_D588_g) | size: 0x60
void* stlAllocator_AllocateUint16(void* allocatorContext, std::uint32_t count); // @ 0x822DF168 (was fiAsciiTokenizer_F168_g) | size: 0x64
void* stlAllocator_AllocateUint32(void* allocatorContext, std::uint32_t count); // @ 0x820E76D8 (was fiAsciiTokenizer_76D8_g) | size: 0x64
void* stlAllocator_Allocate16Bytes(void* allocatorContext, std::uint32_t count); // @ 0x82238598 (was fiAsciiTokenizer_8598_g) | size: 0x64

// Initializes rather than replaces an owned array: it does not free prior data.
// array must be writable. Nonzero count requires a readable fillValue and an
// allocator result with storage for that many uint32_t objects. The fill value
// is read after allocation and again for each element; do not pre-cache it.
// Zero count permits a null fillValue. Returns array, including for zero count.
DynArrayU32* stlVector_Constructor(DynArrayU32* array, std::uint32_t count,
                                   const std::uint32_t* fillValue); // @ 0x8222CC50 | size: 0xA8

// Existing descriptive entry points share the implementations above.
std::uint8_t* fiAsciiTokenizer_AllocateByteArray(void* allocatorContext, std::uint32_t count);
std::uint16_t* fiAsciiTokenizer_AllocateUint16Array(void* allocatorContext, std::uint32_t count);
std::uint32_t* fiAsciiTokenizer_AllocateUint32Array(void* allocatorContext, std::uint32_t count);

} // extern "C"

// Preserve the descriptive names' previous namespace lookup as well as C linkage.
namespace rage {
using ::fiAsciiTokenizer_AllocateByteArray;
using ::fiAsciiTokenizer_AllocateUint16Array;
using ::fiAsciiTokenizer_AllocateUint32Array;
} // namespace rage
