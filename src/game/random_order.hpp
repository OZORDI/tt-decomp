/**
 * random_order.hpp — the numbers up to a limit in random order
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "rage/math/random.hpp"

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
