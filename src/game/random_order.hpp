/**
 * random_order.hpp — random numbers, and the numbers up to a limit in random order
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

extern uint32_t g_prngState[2];  // @ 0x825CA2C8  multiply-with-carry state: value, carry

/** The next number of the game's random number generator, 31 bits. Expanded inline in the original. */
inline int32_t NextRandom() {
    const uint64_t product = static_cast<uint64_t>(g_prngState[0]) * 0x5CDCFAA7u + g_prngState[1];
    g_prngState[0] = static_cast<uint32_t>(product);
    g_prngState[1] = static_cast<uint32_t>(product >> 32);
    return static_cast<int32_t>(g_prngState[0] & 0x7FFFFFFF);
}

/** A number from minimum to maximum, from a generator like g_prngState. @ 0x820C0BF0 */
float NextRandomRanged(uint32_t* pState, float minimum, float maximum);

/** Gives every number once before one comes again. The name is from the RTTI of pongRandomizer, whose base it is. */
class aRandomizer {
public:
    aRandomizer() : m_isShuffledAgain(0), m_isOneBased(0) {}
    aRandomizer(int32_t count, bool isOneBased);
    ~aRandomizer() {                                                    // @ 0x821B29F8
        delete[] m_pItems;
        m_pItems = nullptr;
    }

    void Init(int32_t count, bool isOneBased, bool isShuffledAgain);    // @ 0x821B2A58
    void Shuffle();                                                     // @ 0x821B2B28
    int32_t Next();                                                     // @ 0x821B2C08

    /** Starts again with the numbers below count, or with all for -1. Expanded inline in the original. */
    void SetCount(int32_t count) {
        m_count = count == -1 ? m_capacity : count;
        for (int32_t i = 0; i < m_capacity; ++i) {
            m_pItems[i] = i;
        }
        Shuffle();
    }

    int32_t* m_pItems = nullptr;        // +0x00
    int32_t  m_count = 0;               // +0x04
    int32_t  m_capacity = 0;            // +0x08
    int32_t  m_position = 0;            // +0x0C
    uint8_t  m_isShuffledAgain : 1;     // +0x10  bit 7: a new order after each round
    uint8_t  m_isOneBased : 1;          //        bit 6: counts from 1
};
