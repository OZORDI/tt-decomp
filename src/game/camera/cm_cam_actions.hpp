/**
 * cm_cam_actions.hpp — Camera actions of the connection machine
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A camera state is sixteen numbered slots. An action reads its input ports and
 * writes some of the slots. The first letter of an action's name in the camera
 * files says which: F (film), H (heading), C (camera on its platform),
 * P (platform), D (debug) or All.
 */

#pragma once

#include <cstdint>

#include "rage/misc/rage_cm_action.hpp"

// ── Camera state ─────────────────────────────────────────────────────────────

// The names are those that the camera files use, for example "CranePositionX" and "DebugHeadPosition".
enum cmCamSlot {
    CAM_SLOT_FOCUS_DISTANCE         = 0,
    CAM_SLOT_FOCUS_EDGE             = 1,   // size of the view at that distance
    CAM_SLOT_FOCUS_VERTIGO_SHIFT    = 2,   // -1 to 1; moves the camera along its axis and keeps the size at the focus
    CAM_SLOT_HEAD_BEARING           = 3,   // relative to the bearings of the crane and the platform
    CAM_SLOT_HEAD_TILT              = 4,
    CAM_SLOT_HEAD_ROLL              = 5,
    CAM_SLOT_CRANE_X                = 6,   // camera position on the platform
    CAM_SLOT_CRANE_Y                = 7,
    CAM_SLOT_CRANE_Z                = 8,
    CAM_SLOT_CRANE_BEARING          = 9,
    CAM_SLOT_PLATFORM_X             = 10,
    CAM_SLOT_PLATFORM_Y             = 11,
    CAM_SLOT_PLATFORM_Z             = 12,
    CAM_SLOT_PLATFORM_BEARING       = 13,  // rotation of the platform about y
    CAM_SLOT_DEBUG_HEAD_POSITION    = 14,  // vectors
    CAM_SLOT_DEBUG_HEAD_ORIENTATION = 15,

    CAM_SLOT_COUNT
};

constexpr uint32_t CamSlotBit(int slot) { return 1u << slot; }

// Every slot is a float except the last two, which are vectors.

namespace rage {
namespace cmSampleCamActions {

void WriteSlot(cmDofState* pState, int slot, float value);              // @ 0x82275CC8
/** From the input state. @ 0x82183378 */
cmVec4 GetPlatformPosition(const cmBlockUpdateData* pSample);

// ── Actions with a class ─────────────────────────────────────────────────────

// "P_VelocityFollow". vtable @ 0x8203786C. Keeps the platform between two
// distances from a moving target and gives way when the target approaches.
// Ports: least distance, greatest distance, correction rate, target position.
class P_VelocityFollow : public cmAction {
public:
    using cmAction::cmAction;
    void ShiftOrigin(const cmVec4& shift) override;  // @ 0x8217B188
    void OnBeginSample(cmBlockUpdateData* pSample) override;     // @ 0x8217ACD0
    void OnSample(cmBlockUpdateData* pSample) override;          // @ 0x8217ADE0
    bool CanRun() override { return true; }                // @ 0x8210CBD0

    float        m_bearingOffset;  // +0x60  bearing still to be corrected
    float        m_height;         // +0x64
    cmVec4 m_lastTarget;     // +0x70
};

// "H_SmoothLookAt_LimitedTilt". vtable @ 0x820378B4.
// Ports: blend factor, target position, wanted tilt speed, factor for the tilt
// speed, least tilt, greatest tilt.
class H_SmoothLookAt_LimitedTilt : public cmAction {
public:
    using cmAction::cmAction;
    void OnBeginSample(cmBlockUpdateData* pSample) override;  // @ 0x8217B550
    void OnSample(cmBlockUpdateData* pSample) override;       // @ 0x8217B1D8
    bool CanRun() override { return true; }             // @ 0x8210CBD0

    float m_tilt;       // +0x60
    float m_tiltSpeed;  // +0x64
};

// ── Actions that are one function ────────────────────────────────────────────
//
// The names are those of the functions in the original. Some serve several actions.

void Safe_DoNothing(cmBlockUpdateData* pSample, cmSimpleAction* pAction);  // @ 0x82179728
void D_Set(cmBlockUpdateData* pSample, cmSimpleAction* pAction);  // @ 0x82179740
void F_Set(cmBlockUpdateData* pSample, cmSimpleAction* pAction);  // @ 0x821797F8
void F_SetVertigo(cmBlockUpdateData* pSample, cmSimpleAction* pAction);  // @ 0x821798A8
void F_SetAll(cmBlockUpdateData* pSample, cmSimpleAction* pAction);  // @ 0x82179918
void H_Set(cmBlockUpdateData* pSample, cmSimpleAction* pAction);  // @ 0x821799D0
void C_Set(cmBlockUpdateData* pSample, cmSimpleAction* pAction);  // @ 0x82179A88
void P_Set(cmBlockUpdateData* pSample, cmSimpleAction* pAction);  // @ 0x82179B30
void H_LookAt(cmBlockUpdateData* pSample, cmSimpleAction* pAction);  // @ 0x82179BD8
void H_SmoothLookAt(cmBlockUpdateData* pSample, cmSimpleAction* pAction);  // @ 0x82179D80
void All_SetDofs(cmBlockUpdateData* pSample, cmSimpleAction* pAction);  // @ 0x8217A060
void All_StartBehindPlayer(cmBlockUpdateData* pSample, cmSimpleAction* pAction);  // @ 0x8217A238
void All_TwoPointAlignment(cmBlockUpdateData* pSample, cmSimpleAction* pAction);  // @ 0x8217A488
void P_FollowSimple(cmBlockUpdateData* pSample, cmSimpleAction* pAction);  // @ 0x8217A7B8
void P_Drive(cmBlockUpdateData* pSample, cmSimpleAction* pAction);  // @ 0x8217A968
void P_Pivot(cmBlockUpdateData* pSample, cmSimpleAction* pAction);  // @ 0x8217AB50
void All_TransToPlatAttach(cmBlockUpdateData* pSample, cmSimpleAction* pAction);  // @ 0x8217B568
void All_TransToZeroBearingPlatAttach(cmBlockUpdateData* pSample, cmSimpleAction* pAction);  // @ 0x8217B718
void All_TransFromPlatAttach(cmBlockUpdateData* pSample, cmSimpleAction* pAction);  // @ 0x8217B890
void All_TransBearingToPlatform(cmBlockUpdateData* pSample, cmSimpleAction* pAction);  // @ 0x8217BA00
void All_TransBearingToHead(cmBlockUpdateData* pSample, cmSimpleAction* pAction);  // @ 0x8217BB20
void All_TransBearingToHead_MovePlatform(cmBlockUpdateData* pSample, cmSimpleAction* pAction);  // @ 0x8217BC40
void C_SwingCut(cmBlockUpdateData* pSample, cmSimpleAction* pAction);  // @ 0x8217BDE0
void P_SwingCut(cmBlockUpdateData* pSample, cmSimpleAction* pAction);  // @ 0x8217BE70

/** Registers all actions of this file. @ 0x8217BEF8 */
void RegisterAll(cmActionFactory* pFactory);

}  // namespace cmSampleCamActions
}  // namespace rage

/** Moves a value by whole ranges into the limits. */
extern "C" float WrapValueInRange(float value, float minimum, float maximum);   // @ 0x821129D0
