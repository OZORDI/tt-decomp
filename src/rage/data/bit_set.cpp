/**
 * bit_set.cpp — a set of bits in 32-bit words
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage/data/bit_set.hpp"

#include "physics/ph_heap.hpp"

namespace rage {

/** BitSet::Resize @ 0x821268E0 | size: 0xB4 */
void BitSet::Resize(int bitCount) {
    delete[] m_pWords;
    m_bitCount = static_cast<uint16_t>(bitCount);
    m_wordCount = static_cast<uint16_t>((bitCount + 31) / 32);
    m_pWords = new uint32_t[m_wordCount]();
}

/** BitSet::BitSet @ 0x82126998 | size: 0x94 */
BitSet::BitSet(const BitSet& other) : m_wordCount(other.m_wordCount) {
    m_pWords = new uint32_t[other.m_wordCount];
    m_bitCount = other.m_bitCount;
    for (int i = 0; i < m_wordCount; ++i) {
        m_pWords[i] = other.m_pWords[i];
    }
}

/** BitSet::operator= @ 0x82126A30 | size: 0x5C */
BitSet& BitSet::operator=(const BitSet& other) {
    if (this != &other) {
        delete[] m_pWords;
        m_wordCount = other.m_wordCount;
        m_pWords = new uint32_t[other.m_wordCount];
        m_bitCount = other.m_bitCount;
        for (int i = 0; i < m_wordCount; ++i) {
            m_pWords[i] = other.m_pWords[i];
        }
    }
    return *this;
}

/** BitSet_Copy @ 0x82126998 | size: 0x94. The copy constructor of BitSet for the other layout. */
void BitSet_Copy(BitSetLayout* set, const BitSetLayout* from) {
    set->m_wordCount = from->m_wordCount;
    set->m_pWords = phHeap_Allocate(from->m_wordCount * sizeof(uint32_t));
    set->m_bitCount = from->m_bitCount;
    for (int i = 0; i < set->m_wordCount; i++) {
        phGuestPtr<uint32_t>(set->m_pWords)[i] = phGuestPtr<const uint32_t>(from->m_pWords)[i];
    }
}

/** BitSet_Assign @ 0x82126A30 | size: 0x5C. BitSet::operator= for the other layout. */
BitSetLayout* BitSet_Assign(BitSetLayout* set, const BitSetLayout* from) {
    if (set != from) {
        rage_free(phGuestPtr(set->m_pWords));
        set->m_pWords = 0;
        BitSet_Copy(set, from);
    }
    return set;
}

}  // namespace rage
