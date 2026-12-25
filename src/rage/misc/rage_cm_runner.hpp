/**
 * rage_cm_runner.hpp — runs the root block of a machine once per frame
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "rage_cm_action.hpp"
#include "rage_cm_machine.hpp"
#include "rage_cm_motor_plant.hpp"
#include "rage_cm_operator_set.hpp"
#include "rage_cm_tuning_set.hpp"

namespace rage {

/**
 * cmMachineRunner — 0x58 bytes, no vtable. Its original name is not known.
 *
 * The game creates the parts and gives them to the runner. pongCMCamera is the only user.
 */
class cmMachineRunner {
public:
    cmMachineRunner(const char* pName, const uint32_t& allSlots);  // @ 0x82261748
    /** Deletes only what the runner created itself. Expanded inline in ~pongCMCamera. */
    ~cmMachineRunner();

    /** Sets what the machine moves and makes values like those of the plant. @ 0x82261868 */
    void SetPlant(cmMotorPlant* pPlant);
    void SetParameters(cmValueSet* pParameters);            // expanded inline in pongCMCamera::Init

    /** Starts the machine afresh. @ 0x82261B10 */
    void Start();
    /** Runs the machine for one frame. @ 0x82261DB0 */
    void Update();

    const char*       m_pName;                              // +0x00
    uint32_t          m_allSlots;                           // +0x04  one bit per value of the plant
    cmConstValueSet*  m_pConstants;                         // +0x08  set by pongCMCamera, not by the constructor
    cmOperatorSet*    m_pOperators = nullptr;               // +0x0C
    cmValueSet*       m_pParameters = nullptr;              // +0x10  what the game tells the machine
    cmMachineBank*    m_pMachines = nullptr;                // +0x14
    cmActionFactory*  m_pActions = nullptr;                 // +0x18
    cmMotorPlant*     m_pPlant = nullptr;                   // +0x1C
    cmValueSet*       m_pValues = nullptr;                  // +0x20  owned; the values of the last frame
    cmBlock*          m_pRoot = nullptr;                    // +0x24
    cmBlockUpdateData m_data;                               // +0x28  its input, output and parameters are owned
    bool              m_isFirstFrame = true;                // +0x50
    float             m_timeScale = 1.0f;                   // +0x54

private:
    // Expanded inline in the original.
    void CopyValuesFromPlant();
    void ForgetLastFrame();
};

/** Makes the reporters of all machines. Created with the first runner. @ 0x8271A388 */
extern cmReporterFactory* g_pReporterFactory;

}  // namespace rage
