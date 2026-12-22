/**
 * motion_field.hpp - helpers of the motion field ("mf") locomotion code
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Pointers are native; offsets are those of the original 32-bit layout.
 */
#pragma once

#include <cstdint>

/** Where a root stands and which way it faces. */
struct RootSample {
    float   m_heading;        // +0x00  radians, 0 to 2 PI
    uint8_t m_pad04[0x0C];    // +0x04
    float   m_position[4];    // +0x10

    /** Reads both from a root matrix. @ 0x822347E8 */
    void Set(const float* matrix);
};

/** Growable array of root samples. */
struct RootSampleArray {
    RootSample* m_begin;      // +0x00
    RootSample* m_end;        // +0x04
    RootSample* m_capacity;   // +0x08

    /** Appends one sample, doubling the storage when it is full. @ 0x82234190 */
    void PushBack(const RootSample& sample);
};

/** Growable byte range, as far as removing from it goes. */
struct ByteRangeArray {
    uint8_t* m_begin;         // +0x00
    uint8_t* m_end;           // +0x04

    /** Removes [first, last) and returns first. @ 0x822331A8 */
    uint8_t* Erase(uint8_t* first, uint8_t* last);
};

/** Passes three consecutive words to slot 2 of a serializer, which is returned. @ 0x82237480 */
void* SerializeThreeWords(void* serializer, uint32_t* words);
