/**
 * bit_set.hpp — a set of bits in 32-bit words
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The layout is that of the original, with a 32-bit pointer. TimedBitSet in
 * game/network/pong_network_helpers.hpp starts with the same class.
 */
#pragma once

#include "physics/ph_bound_layout.hpp"

namespace rage {

struct BitSetLayout {
    uint32_t m_pWords;     // +0x00
    uint16_t m_wordCount;  // +0x04
    uint16_t m_bitCount;   // +0x06

    bool Test(int bit) const { return (phGuestPtr<const uint32_t>(m_pWords)[bit >> 5] & (1u << (bit & 31))) != 0; }
};
static_assert(sizeof(BitSetLayout) == 0x08, "BitSetLayout");

/** Copy constructor. @ 0x82126998 */
void BitSet_Copy(BitSetLayout* set, const BitSetLayout* from);

/** Assignment; frees the old words. Returns `set`. @ 0x82126A30 */
BitSetLayout* BitSet_Assign(BitSetLayout* set, const BitSetLayout* from);

}  // namespace rage
