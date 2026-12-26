/**
 * random.hpp — the random number generator of the engine
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

namespace rage {

/**
 * Multiply-with-carry generator. The name is ours. The members are expanded inline in the original, except for GetRanged.
 */
class mthRandom {
public:
    void SetSeed(uint32_t seed) {
        m_value = seed != 0 ? seed : 1;
        m_carry = (seed >> 16 | seed << 16) ^ seed;
        m_hasSpareNormal = false;
        m_spareNormal = 0.0f;
    }

    /** 31 bits. */
    int32_t GetInt() { return static_cast<int32_t>(Next() & 0x7FFFFFFF); }

    /** A whole number from 0 to 2^23 - 1. */
    float GetSteps() { return static_cast<float>(Next() & 0x7FFFFF); }

    /** From 0 up to 1, without 1. */
    float GetFloat() { return GetSteps() * kStep; }

    float GetRanged(float minimum, float maximum);      // @ 0x820C0BF0

    static constexpr float kStep = 1.1920929e-07f;      // @ 0x82079E68  2^-23

private:
    uint32_t Next() {
        const uint64_t product = static_cast<uint64_t>(m_value) * 0x5CDCFAA7u + m_carry;
        m_value = static_cast<uint32_t>(product);
        m_carry = static_cast<uint32_t>(product >> 32);
        return m_value;
    }

public:
    uint32_t m_value = 1;               // +0x00
    uint32_t m_carry = 0x10001;         // +0x04
    bool     m_hasSpareNormal = false;  // +0x08  normally distributed numbers are made in pairs
    float    m_spareNormal = 0.0f;      // +0x0C
};
static_assert(sizeof(mthRandom) == 0x10, "mthRandom");

} // namespace rage

extern rage::mthRandom g_motionRandom;  // @ 0x825CA2B8  locomotion, glances and physics
extern rage::mthRandom g_random;        // @ 0x825CA2C8  everything else
