/**
 * pong_network_helpers.hpp — the set of bits with a time
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * What is predicted for a ball (pong_lerp_queue.hpp) and sent with a swing.
 */
#pragma once

#include <cstdint>

#include "rage/data/bit_set.hpp"

/** A set of bits followed by a time. */
struct TimedBitSet : rage::BitSet {
    static constexpr int kBitCount = 5;

    float     m_time;               // +0x08

    TimedBitSet();                  // @ 0x821D6D08

    /** Clears the bits and the time; inlined in the original. */
    void Reset() {
        for (int word = 0; word < m_wordCount; ++word) {
            m_pWords[word] = 0;
        }
        m_time = -1.0f;
    }

    uint8_t ToByte() const;         // @ 0x821D6E18  bit 0 first; more than 8 bits are lost
    void SetFromByte(uint8_t bits); // @ 0x821D6E90
};
