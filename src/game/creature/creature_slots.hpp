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
    uint8_t      m_pad4C[0x40];     // +0x4C
    float        m_unk8C;           // +0x8C  a creature within half of this from the middle stands on its right side
    uint8_t      m_pad90[0x34];     // +0x90
    struct {
        uint8_t m_unk00;            // +0x00  if set, the character's own speeds do not count
        uint8_t m_pad01[0x23];      // +0x01
    } m_players[2];                 // +0xC4
};

extern void* g_pGameData;      // @ 0x825EAB28  CreatureSlots
