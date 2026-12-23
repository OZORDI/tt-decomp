/**
 * asset_loading.cpp — loading and teardown of drawables and effects
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "../memory/memory_internal.hpp"

#include <cstdio>

extern "C" void nop_8240E6D0(const char* format, ...);                        // @ 0x8240E6D0 — debug print, empty in retail
extern "C" int _stricmp(const char* a, const char* b);                             // @ 0x82433A40


/**
 * phInst_SumWeights @ 0x82118438 | size: 0xA8
 *
 * Sums the float at +0x90 of every entry of the pointer array at +0xB4
 * (count in the byte at +0x1AB).
 */
float phInst_SumWeights(uint8_t* obj) {
    const int32_t count = Field<uint8_t>(obj, 0x1AB);
    float sum = 0.0f;
    if (count != 0) {
        const auto* entries = static_cast<uint32_t*>(GuestPointer(Field<uint32_t>(obj, 0xB4)));
        for (int32_t i = 0; i < count; ++i) {
            sum += Field<float>(GuestPointer(entries[i]), 0x90);
        }
    }
    return sum;
}
