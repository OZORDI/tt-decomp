/**
 * array_alloc.cpp — Element allocation separated from tokenizer/parser code.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Original allocator, diagnostic and termination dependencies remain external.
 * These wrappers do not substitute malloc, exceptions or an assumed allocator.
 */

#include "rage/array_alloc.hpp"

extern "C" {
void* xe_EC88(std::uint32_t byteCount);                       // @ 0x820DEC88
std::int32_t fiAsciiTokenizer_1F08_g(const char* diagnostic); // @ 0x82431F08; result discarded here
[[noreturn]] void fiAsciiTokenizer_FB40_g(std::int32_t code); // @ 0x8242FB40
}

namespace {
// Original NUL-terminated bytes at 0x8202E2B8, including the embedded newline.
constexpr char ALLOCATION_OVERFLOW_MESSAGE[] = "out of memory\n";
}

/** fiAsciiTokenizer_D588_g @ 0x8222D588 | size: 0x60 — allocate count raw bytes. */
extern "C" void* fiAsciiTokenizer_D588_g(void* allocatorContext, std::uint32_t count) {
    (void)allocatorContext;
    // Its unsigned comparison against UINT32_MAX cannot reject a uint32_t count.
    return count == 0 ? nullptr : xe_EC88(count);
}

/** fiAsciiTokenizer_F168_g @ 0x822DF168 | size: 0x64 — allocate two-byte elements. */
extern "C" void* fiAsciiTokenizer_F168_g(void* allocatorContext, std::uint32_t count) {
    (void)allocatorContext;
    if (count > 0x7FFFFFFFu) {
        fiAsciiTokenizer_1F08_g(ALLOCATION_OVERFLOW_MESSAGE);
        fiAsciiTokenizer_FB40_g(1);
    }
    return count == 0 ? nullptr : xe_EC88(count * 2u);
}

/** fiAsciiTokenizer_76D8_g @ 0x820E76D8 | size: 0x64 — allocate four-byte elements. */
extern "C" void* fiAsciiTokenizer_76D8_g(void* allocatorContext, std::uint32_t count) {
    (void)allocatorContext;
    if (count > 0x3FFFFFFFu) {
        fiAsciiTokenizer_1F08_g(ALLOCATION_OVERFLOW_MESSAGE);
        fiAsciiTokenizer_FB40_g(1);
    }
    return count == 0 ? nullptr : xe_EC88(count * 4u);
}

/** fiAsciiTokenizer_8598_g @ 0x82238598 | size: 0x64 — allocate sixteen-byte elements. */
extern "C" void* fiAsciiTokenizer_8598_g(void* allocatorContext, std::uint32_t count) {
    (void)allocatorContext;
    if (count > 0x0FFFFFFFu) {
        fiAsciiTokenizer_1F08_g(ALLOCATION_OVERFLOW_MESSAGE);
        fiAsciiTokenizer_FB40_g(1);
    }
    return count == 0 ? nullptr : xe_EC88(count * 16u);
}

/**
 * fiAsciiTokenizer_CC50_g @ 0x8222CC50 | size: 0xA8
 *
 * Clear the array header, allocate and fill its storage, then return the header.
 * Clearing precedes even the overflow diagnostic and allocation call. A zero
 * count neither reads fillValue nor performs arithmetic on a null pointer.
 */
extern "C" DynArrayU32* fiAsciiTokenizer_CC50_g(DynArrayU32* array, std::uint32_t count,
                                               const std::uint32_t* fillValue) {
    array->m_pBegin = nullptr;
    array->m_pEnd = nullptr;
    array->m_pCapacityEnd = nullptr;
    if (count > 0x3FFFFFFFu) {
        fiAsciiTokenizer_1F08_g(ALLOCATION_OVERFLOW_MESSAGE);
        fiAsciiTokenizer_FB40_g(1);
    }
    if (count == 0) {
        return array;
    }

    auto* data = static_cast<std::uint32_t*>(xe_EC88(count * 4u));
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

// Compatibility aliases: no second copy of the allocation/overflow policy.
extern "C" std::uint8_t* fiAsciiTokenizer_AllocateByteArray(void* allocatorContext, std::uint32_t count) {
    return static_cast<std::uint8_t*>(fiAsciiTokenizer_D588_g(allocatorContext, count));
}

extern "C" std::uint16_t* fiAsciiTokenizer_AllocateUint16Array(void* allocatorContext, std::uint32_t count) {
    return static_cast<std::uint16_t*>(fiAsciiTokenizer_F168_g(allocatorContext, count));
}

extern "C" std::uint32_t* fiAsciiTokenizer_AllocateUint32Array(void* allocatorContext, std::uint32_t count) {
    return static_cast<std::uint32_t*>(fiAsciiTokenizer_76D8_g(allocatorContext, count));
}
