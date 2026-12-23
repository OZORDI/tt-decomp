/**
 * pong_network_helpers.cpp — small functions of other classes
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_network_helpers.hpp"

#include <algorithm>
#include <cstring>

namespace pongnet_misc {

// ─────────────────────────────────────────────────────────────────────────────
// Arrays
// ─────────────────────────────────────────────────────────────────────────────

/** @ 0x82134350 | size: 0xB8 — called by 0x82134E90. Keeps the order of the others. */
void RemoveAndDelete(TwoBufferEntry** entries, uint32_t& count, TwoBufferEntry** position) {
    TwoBufferEntry** const end = entries + count;
    if (position < entries || position >= end) {
        return;
    }
    if (TwoBufferEntry* const entry = *position) {
        ::operator delete(entry->m_pUnk08);
        ::operator delete(entry->m_pUnk10);
        delete entry;
    }
    std::copy(position + 1, end, position);
    --count;
}

// ─────────────────────────────────────────────────────────────────────────────
// Bit set, byte arrays, surfaces
// ─────────────────────────────────────────────────────────────────────────────

/** @ 0x821D6D08 | size: 0x84 — called by 0x821D75B0 and the SwingStartedMessage constructor */
TimedBitSet::TimedBitSet() {
    Resize(kBitCount);
}

/** TimedBitSet::ToByte @ 0x821D6E18 | size: 0x74 */
uint8_t TimedBitSet::ToByte() const {
    uint8_t bits = 0;
    for (int bit = 0; bit < m_bitCount; ++bit) {
        if ((m_pWords[bit >> 5] & (1u << (bit & 31))) != 0) {
            bits = static_cast<uint8_t>(bits | (bit < 32 ? 1u << bit : 0u));
        }
    }
    return bits;
}

/** TimedBitSet::SetFromByte @ 0x821D6E90 | size: 0xB0 */
void TimedBitSet::SetFromByte(uint8_t bits) {
    for (int word = 0; word < m_wordCount; ++word) {
        m_pWords[word] = 0;
    }
    for (int bit = 0; bit < m_bitCount; ++bit) {
        const uint32_t mask = 1u << (bit & 31);
        const bool isSet = bit < 8 && (bits & (1u << bit)) != 0;
        m_pWords[bit >> 5] = (m_pWords[bit >> 5] & ~mask) | (isSet ? mask : 0u);
    }
}

/** SampleHistory::SampleHistory @ 0x821D7668 | size: 0xE4 — every value is in the declaration */
SampleHistory::SampleHistory() = default;

// ─────────────────────────────────────────────────────────────────────────────
// Menu and Flash code
// ─────────────────────────────────────────────────────────────────────────────

/** NamedEntryTable::Find @ 0x822F97B8 | size: 0x80 — called by 0x822F65D0 and 0x822F8750 */
NamedEntryTable::Entry* NamedEntryTable::Find(const char* name) {
    for (int i = 0; i < m_count; ++i) {
        if (std::strcmp(name, m_entries[i].m_name) == 0) {
            return &m_entries[i];
        }
    }
    return nullptr;
}

/** @ 0x82329E68 | size: 0x28 — no direct call; where it is used is not known */
int CompareNumbers(const NumberedEntry* a, const NumberedEntry* b) {
    if (a->m_number == b->m_number) {
        return 0;
    }
    return a->m_number < b->m_number ? -1 : 1;
}

} // namespace pongnet_misc
