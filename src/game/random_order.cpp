/**
 * random_order.cpp — the numbers up to a limit in random order
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "game/random_order.hpp"

#include <utility>

uint32_t g_prngState[2] = {1u, 0x00010001u};  // @ 0x825CA2C8

/** NextRandomRanged @ 0x820C0BF0 | size: 0x58 */
float NextRandomRanged(uint32_t* pState, float minimum, float maximum) {
    const uint64_t product = static_cast<uint64_t>(pState[0]) * 0x5CDCFAA7u + pState[1];
    pState[0] = static_cast<uint32_t>(product);
    pState[1] = static_cast<uint32_t>(product >> 32);
    return __builtin_fmaf((maximum - minimum) * static_cast<float>(pState[0] & 0x7FFFFF), 0x1p-23f, minimum);
}

/** aRandomizer::aRandomizer @ 0x821B2998 | size: 0x5C */
aRandomizer::aRandomizer(int32_t count, bool isOneBased) : m_isShuffledAgain(0), m_isOneBased(isOneBased) {
    Init(count, isOneBased, false);
}

/** aRandomizer::Init @ 0x821B2A58 | size: 0xD0 */
void aRandomizer::Init(int32_t count, bool isOneBased, bool isShuffledAgain) {
    m_count = count;
    m_capacity = count;
    m_isShuffledAgain = isShuffledAgain;
    m_isOneBased = isOneBased;
    m_pItems = new int32_t[count];
    for (int i = 0; i < m_capacity; ++i) {
        m_pItems[i] = i;
    }
    Shuffle();
}

/** aRandomizer::Shuffle @ 0x821B2B28 | size: 0xE0 */
void aRandomizer::Shuffle() {
    for (int i = 0; i < m_count - 1; ++i) {
        // Always another item: no number keeps its place.
        int other = m_count - 1;
        if (i < m_count - 2) {
            other = i + 1 + NextRandom() % (m_count - 1 - i);
        }
        std::swap(m_pItems[i], m_pItems[other]);
    }
    m_position = 0;
}

/** aRandomizer::Next @ 0x821B2C08 | size: 0x90 */
int32_t aRandomizer::Next() {
    const int32_t item = m_pItems[m_position];
    m_position = (m_position + 1) % m_count;
    if (m_position == 0 && m_isShuffledAgain) {
        Shuffle();
    }
    return m_isOneBased ? item + 1 : item;
}
