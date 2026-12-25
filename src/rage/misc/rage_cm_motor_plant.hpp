/**
 * rage_cm_motor_plant.hpp — what a machine moves
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "rage_cm_block.hpp"

namespace rage {

/** cmConfigurationState — the result of a machine in the form that the game uses. */
class cmConfigurationState {
public:
    virtual void Reset() = 0;                               // [0]
    virtual void CopyFrom(const cmConfigurationState& other) = 0;  // [1]
};

/**
 * cmMotorPlant — turns the output values of a machine into a state, and back. vtable @ 0x82056AB4, 0x10 bytes
 *
 * The base class owns nothing; the derived classes delete the values and the state.
 */
class cmMotorPlant {
public:
    explicit cmMotorPlant(uint32_t allSlots) : m_allSlots(allSlots) {}
    virtual ~cmMotorPlant() {                               // [0] @ 0x82279D40
        m_pState = nullptr;
        m_pValues = nullptr;
    }

    virtual void SetState(const cmConfigurationState& state);  // [1] @ 0x82279DB0
    virtual void Init() {}                                  // [2]
    virtual void Reset();                                   // [3] @ 0x82279D98
    /** Before a frame: changes what is to follow the movement in cmBlockUpdateData::m_pMatrix. */
    virtual void Move(cmBlockUpdateData* /*pData*/, const cmBlock* /*pRoot*/) {}  // [4]
    /** After a frame: makes the state from the values. */
    virtual void Apply(cmBlockUpdateData* /*pData*/) {}     // [5]
    /** Moves the origin of the world to the given position. */
    virtual void ShiftOrigin(const cmVec4& /*position*/, cmValueSet* /*pValues*/) {}  // [6]

    uint32_t              m_allSlots;                       // +0x04  one bit per value
    cmValueSet*           m_pValues = nullptr;              // +0x08
    cmConfigurationState* m_pState = nullptr;               // +0x0C
};

}  // namespace rage
