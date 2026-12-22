/**
 * table_targets.hpp — targets drawn on the table, or on the floor, in training
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The object at *0x826063A8. Its real class name is not known.
 */
#pragma once

#include <cstdint>

struct tableTargets {
    // The areas of the current target set. The three with an index divisible by
    // three are one column of the grid, see pongDrillSmash::ChooseRobotTarget.
    static constexpr int kAreaCount = 9;

    uint8_t m_pad00[0x14];      // +0x00
    bool    m_isVisible;        // +0x14  set when the drill has targets
    uint8_t m_pad15;            // +0x15
    bool    m_unk16;            // +0x16  set when a drill begins
    bool    m_isOnTable;        // +0x17  keeps the position inside the table
    uint8_t m_pad18[0x10];      // +0x18
    float   m_baseHeight;       // +0x28  added to the height of a new position
    uint8_t m_pad2C[0x18];      // +0x2C
    int32_t m_setId;            // +0x44  target set in use
    uint8_t m_pad48[8];         // +0x48
    float   m_position[3];      // +0x50
    float   m_radius;           // +0x5C
    uint8_t m_pad60[4];         // +0x60
    bool    m_wasHit;           // +0x64
    uint8_t m_pad65[3];         // +0x65

    // Selects a target set. The drills pass their set, -1 and 1. Not decompiled.
    void SelectSet(int32_t setId, int32_t unk1, int32_t unk2);      // @ 0x821137B0

    // Moves the single target; `target` is the position and the radius.
    void SetPosition(const float target[4]);                        // @ 0x82113BA8

    // Tests a position against the active areas and marks the target as hit
    // when it is inside one. The original ignores the radius it is given.
    bool Contains(float radius, const float position[3]);           // @ 0x82113C38
};

/** Area of the table that counts as a target, 0x20 bytes. */
struct tableTargetArea {
    float   m_minX;             // +0x00
    float   m_minZ;             // +0x04
    uint8_t m_pad08[0x10];      // +0x08
    float   m_maxX;             // +0x18
    float   m_maxZ;             // +0x1C
};

extern tableTargets*   g_pTableTargets;                             // @ 0x826063A8
extern tableTargetArea g_tableTargetAreas[tableTargets::kAreaCount];    // @ 0x82617C90
extern int32_t         g_tableTargetActive[tableTargets::kAreaCount];   // @ 0x825EB280  1 = in use
