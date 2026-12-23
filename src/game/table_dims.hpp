/**
 * table_dims.hpp — the size of the table and its net
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "game/player/pong_player.hpp"

struct gdNetData;       // game/data/gd_net_data.hpp

/** Object at *0x8271A304. */
struct pongTableDims {
    const gdNetData* m_pNet;       // +0x00  the net of the current level
    float   m_friction;            // +0x04  of the top of the table
    uint8_t _pad08[8];             // +0x08
    float   m_extentX;             // +0x10  scaled by the factors below to give corner X
    float   m_surfaceY;            // +0x14  corner Y
    float   m_extentZ;             // +0x18  Z ranges are fractions of half of this
    uint8_t _pad1C[4];             // +0x1C
    float   m_defaultZone[3];      // +0x20  {x scale, z scale, z scale}
    float   m_zoneA[3];            // +0x2C
    float   m_zoneB[3];            // +0x38

    void GetZoneCorners(uint8_t side, vec3* outCornerA, vec3* outCornerB,
                        uint8_t zone, uint8_t useZone) const;     // @ 0x821EFD20
};
