/**
 * pong_network_helpers.cpp — the set of bits with a time
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_network_helpers.hpp"

/** @ 0x821D6D08 | size: 0x84 — called by 0x821D75B0 and the SwingStartedMessage constructor */
TimedBitSet::TimedBitSet() {
    Resize(kBitCount);
    Reset();
}

/** TimedBitSet::ToByte @ 0x821D6E18 | size: 0x74 */
uint8_t TimedBitSet::ToByte() const {
    uint8_t bits = 0;
    for (int bit = 0; bit < m_bitCount; ++bit) {
        if ((m_pWords[bit >> 5] & (1u << (bit & 31))) != 0) {
            bits |= 1u << bit;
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
        const bool isSet = (bits & (1u << bit)) != 0;
        m_pWords[bit >> 5] = (m_pWords[bit >> 5] & ~mask) | (isSet ? mask : 0u);
    }
}
