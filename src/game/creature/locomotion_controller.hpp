/**
 * locomotion_controller.hpp - picks locomotion states and keeps a creature in bounds
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Offsets in comments are those of the original 32-bit layout; pointers are
 * native. Methods are in vtable order. Slots that are pure here have not been
 * decompiled.
 */
#pragma once

#include "creature_internal.hpp"
#include "rage/misc/rage_cm_types.hpp"

/** Object at +0xC0 of a controller. Only slot 8 is known. */
struct LocomotionMatrixSource {
    virtual void vfn_0() = 0;
    virtual void vfn_1() = 0;
    virtual void vfn_2() = 0;
    virtual void vfn_3() = 0;
    virtual void vfn_4() = 0;
    virtual void vfn_5() = 0;
    virtual void vfn_6() = 0;
    virtual void vfn_7() = 0;
    virtual void GetMatrix(float* matrix) = 0;  // [8]
};

/** Settings of one movement speed; 0x44 bytes in the original. */
struct LocomotionSpeedSettings {
    uint8_t m_pad00[0x38];   // +0x00
    float   m_nearDistance;  // +0x38  closer than this to the edge the creature stops
    float   m_farDistance;   // +0x3C  farther than this it moves freely
    uint8_t m_pad40[4];      // +0x40
};

/** Vtable @ 0x8202E244. */
struct LocomotionController {
    virtual void  vfn_0() = 0;                       // [0]  @ 0x820E3B20
    virtual void  vfn_1() = 0;                       // [1]  @ 0x820E3E48
    virtual void  vfn_2() = 0;                       // [2]  @ 0x820D3468
    virtual void  vfn_3() = 0;                       // [3]  @ 0x820E3FF8
    virtual void  vfn_4() = 0;                       // [4]  @ 0x820E6978
    virtual void  vfn_5() = 0;                       // [5]  @ 0x820DF638
    virtual int   vfn_6() { return 0; }              // [6]
    virtual void  vfn_7() {}                         // [7]
    virtual int   vfn_8() { return 0; }              // [8]
    virtual void  vfn_9() = 0;                       // [9]  @ 0x820E4408
    virtual bool  vfn_10();                          // [10] @ 0x820DF5C8
    virtual float GetDistanceToEdge(float angle);    // [11] @ 0x820E6C48
    virtual bool  GetBounds(float* lower, float* upper);  // [12] @ 0x820DF618
    virtual rage::cmVec4 GetPosition() const = 0;   // [13] @ 0x820E6C38
    virtual bool  vfn_14() { return false; }         // [14] true when the angles are turned by half a circle
    virtual void  vfn_15() = 0;                      // [15] @ 0x820D3478
    virtual void  vfn_16() = 0;                      // [16] @ 0x822C94F0
    virtual void  vfn_17() {}                        // [17]

    /**
     * Turns a movement angle towards the edge of the bounds when the creature
     * is close to it, so that it slides along instead of stopping. @ 0x820E6E90
     */
    float SteerAlongEdge(float angle);

    /** Movement weight that fades out near the edge of the bounds. @ 0x820E6DD8 */
    float LimitWeightNearEdge(float maxWeight, float angle);

    uint8_t                  m_pad04[0x18];     // +0x04
    int32_t                  m_speedIndex;      // +0x1C  index into m_speedSettings
    uint8_t                  m_pad20[0xA0];     // +0x20
    LocomotionMatrixSource*  m_matrixSource;    // +0xC0
    uint8_t                  m_padC4[0x6C];     // +0xC4
    LocomotionSpeedSettings* m_speedSettings;   // +0x130
};

struct pongCreatureInst;

/** The part of pongCreature the controller reads. */
struct LocomotionControllerCreature {
    uint8_t           m_pad00[0xA4];   // +0x00
    pongCreatureInst* m_instance;      // +0xA4
    uint8_t           m_padA8[0x24];   // +0xA8
    int32_t           m_playerIndex;   // +0xCC
};

/** Controller of a player's creature; bounds are its half of the court. Vtable @ 0x8202863C. */
struct pongLocomotionController : LocomotionController {
    float GetDistanceToEdge(float angle) override;           // [11] @ 0x820D3F18
    bool  GetBounds(float* lower, float* upper) override;    // [12] @ 0x820D3F68
    rage::cmVec4 GetPosition() const override;               // [13] @ 0x820D3FA8
    bool  vfn_14() override;                                 // [14] @ 0x820D3EF0

    uint8_t                       m_pad134[0x1C];  // +0x134
    LocomotionControllerCreature* m_creature;      // +0x150
};

/** Table of times by pair of indices, with index 11 standing for "any". */
struct TransitionTimeTable {
    static constexpr int kAny = 11;

    struct Cell {
        uint8_t m_pad00[0x18];  // +0x00
        float   m_time;         // +0x18  negative when not set
    };
    struct Row {
        Cell*    m_cells;       // +0x00
        uint32_t m_unk04;       // +0x04
    };

    Row* m_rows;                // +0x00

    /** Looks for (row, column), then (row, any), then (any, any). @ 0x820DF220 */
    float Find(int row, int column) const;
};
