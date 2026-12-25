/**
 * bit_set.hpp — a set of bits in 32-bit words
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * BitSetLayout is the same class with a 32-bit pointer, for objects that have the layout of the original.
 */
#pragma once

#include "physics/ph_bound_layout.hpp"

namespace rage {

/** The original is 8 bytes. */
class BitSet {
public:
    BitSet() = default;
    explicit BitSet(int bitCount) { Resize(bitCount); }
    BitSet(const BitSet& other);               // @ 0x82126998
    ~BitSet() {
        delete[] m_pWords;
        m_pWords = nullptr;
    }
    BitSet& operator=(const BitSet& other);    // @ 0x82126A30

    /** All bits are cleared. @ 0x821268E0 */
    void Resize(int bitCount);
    bool Test(int bit) const { return (m_pWords[bit >> 5] & (1u << (bit & 31))) != 0; }
    void Set(int bit) { m_pWords[bit >> 5] |= 1u << (bit & 31); }

    uint32_t* m_pWords = nullptr;    // +0x00
    uint16_t  m_wordCount = 0;       // +0x04
    uint16_t  m_bitCount;            // +0x06  not set before Resize
};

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
