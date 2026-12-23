/**
 * character_speeds.hpp - how fast the creature of each character moves
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A speed is the product of a value that is the same for all characters and
 * the character's own factor.
 */
#pragma once

#include <cstdint>

/** Values for all characters. */
struct MoverSpeeds {
    uint8_t m_pad00[0x58];         // +0x00
    float   m_inputSpeed;          // +0x58  speed of a full input
    uint8_t m_pad5C[8];            // +0x5C
    float   m_unk64;               // +0x64  used in place of m_inputSpeed for pongMover flag 1 << 2
    float   m_rallySpeed;          // +0x68
    float   m_rallyAcceleration;   // +0x6C  while pongMover::m_unk84 is set
    float   m_rallyAccelerationB;  // +0x70  otherwise
    float   m_serveSpeed;          // +0x74
    float   m_serveAcceleration;   // +0x78
};

/** A character's factors for them. */
struct CharacterSpeedFactors {
    uint8_t m_pad00[0x64];         // +0x00
    float   m_inputSpeed;          // +0x64
    uint8_t m_pad68[0x0C];         // +0x68
    float   m_rallySpeed;          // +0x74
    float   m_rallyAcceleration;   // +0x78
    float   m_rallyAccelerationB;  // +0x7C
    float   m_serveSpeed;          // +0x80
    float   m_serveAcceleration;   // +0x84
};

struct CharacterSpeedRecord {
    uint8_t                      m_pad00[0x28];  // +0x00
    const CharacterSpeedFactors* m_factors;      // +0x28
};

/** The list of characters. @ *0x8271A2E4 */
struct CharacterSpeedTable {
    uint8_t            m_pad00[0x14];  // +0x00
    const MoverSpeeds* m_speeds;       // +0x14
};

extern void* g_pCharDataMgr;                                               // @ 0x8271A2E4  CharacterSpeedTable
extern void* plrPlayerMgr_GetCharData(void* slots, uint32_t playerIndex);  // @ 0x821C9C00
