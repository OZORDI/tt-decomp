/**
 * creature_slots.hpp - where each player stands in the match
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

/** Court side of each player and where each player's creature stands. @ *0x825EAB28 */
struct CreatureSlots {
    uint8_t      m_pad00[0x40];     // +0x00
    uint8_t      m_courtSide[4];    // +0x40
    const float* m_creatureMatrix[2];  // +0x44
};

extern void* g_input_obj_ptr;  // @ 0x825EAB28  CreatureSlots
