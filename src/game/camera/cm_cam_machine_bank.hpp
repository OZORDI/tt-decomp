/**
 * cm_cam_machine_bank.hpp — a camera machine that is built in
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "rage/misc/rage_cm_runner.hpp"

namespace rage {

/**
 * cmSampleCamMachineBank — vtable @ 0x82036514, 0x1C bytes. The game uses it if the file with the machines is missing.
 */
class cmSampleCamMachineBank : public cmMachineBank {
public:
    ~cmSampleCamMachineBank() override = default;           // [0] @ 0x8216DCB8
    void Begin(cmMachineRunner* pRunner) override;          // [1] @ 0x82184A50

private:
    /** The machine for everything but the debug values. @ 0x821845E8 */
    cmBlock* CreateRoamCamera(cmActionFactory& actions, cmOperatorSet& operators, const cmValueSet& parameters,
                              cmConstValueSet& constants, cmTuningSet& tuning, cmValueSet& values);
    /** For a subject that moves. @ 0x82183C08 */
    cmBlock* CreateMoveRoam(cmActionFactory& actions, cmOperatorSet& operators, const cmValueSet& parameters,
                            cmConstValueSet& constants, cmTuningSet& tuning, cmValueSet& values);
    /** For a subject that stands still. @ 0x821840F8 */
    cmBlock* CreateStandRoam(cmActionFactory& actions, cmOperatorSet& operators, const cmValueSet& parameters,
                             cmConstValueSet& constants, cmTuningSet& tuning, cmValueSet& values);
};

}  // namespace rage
