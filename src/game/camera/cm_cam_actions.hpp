/**
 * cm_cam_actions.hpp — Camera actions of the connection machine
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A camera state is sixteen numbered slots. An action reads its input ports and
 * writes some of the slots. The first letter of an action's name in the camera
 * files says which: F (film), H (heading), C (camera on its platform),
 * P (platform), D (depth of field) or All.
 */

#pragma once

#include <cstdint>

#include "rage/misc/rage_cm.hpp"

// ── Camera state ─────────────────────────────────────────────────────────────

enum cmCamSlot {
    CAM_SLOT_DISTANCE         = 0,   // film distance
    CAM_SLOT_EDGE             = 1,   // size of the view at that distance
    CAM_SLOT_VERTIGO          = 2,
    CAM_SLOT_YAW              = 3,   // relative to the platform bearing
    CAM_SLOT_PITCH            = 4,
    CAM_SLOT_ROLL             = 5,
    CAM_SLOT_OFFSET_X         = 6,   // camera position on the platform
    CAM_SLOT_OFFSET_Y         = 7,
    CAM_SLOT_OFFSET_Z         = 8,
    CAM_SLOT_9                = 9,   // fourth value of C_Set
    CAM_SLOT_PLATFORM_X       = 10,
    CAM_SLOT_PLATFORM_Y       = 11,
    CAM_SLOT_PLATFORM_Z       = 12,
    CAM_SLOT_PLATFORM_BEARING = 13,  // rotation of the platform about y
    CAM_SLOT_DEPTH_A          = 14,  // vectors set by D_Set
    CAM_SLOT_DEPTH_B          = 15,
};

constexpr uint32_t CamSlotBit(int slot) { return 1u << slot; }

// Every slot is a float except the last two, which are vectors.
class cmCamParams {
public:
    virtual ~cmCamParams() {}
    virtual void* GetSlot(int slot) = 0;  // [1]
};

struct cmCamState {
    cmCamParams* m_pParams;       // +0x00
    uint32_t     m_writtenSlots;  // +0x04  one bit per slot

    void MarkWritten(uint32_t slots) { m_writtenSlots |= slots; }
};

class cmAction;

struct cmCamTunables;  // values that a camera file sets, found by name

struct cmCamTunable {
    uint8_t m_unk00[0x20];
    union {               // +0x20
        float m_value;
        bool  m_isSet;
    };
};

// Null if there is no such value. @ 0x82274870, not decompiled.
extern "C" const cmCamTunable* pongCSActionCamAnim_4870_g(const cmCamTunables* pTunables, const char* pName);

// What an action works on while the machine evaluates one frame.
struct cmCamSample {
    cmCamState*          m_pInput;       // +0x00  state before the action
    cmCamState*          m_pOutput;      // +0x04
    uint32_t             m_unk08[3];
    const cmCamTunables* m_pTunables;    // +0x14
    uint32_t             m_unk18;        // +0x18
    void*                m_pUnk1C;       // +0x1C  a matrix or null; moves the platform at 0x82183430
    uint32_t             m_flags;        // +0x20  bits set by All_StartBehindPlayer (0) and
                                         //        All_TransBearingToHead_MovePlatform (1)
};

// ── Actions ──────────────────────────────────────────────────────────────────

struct cmPortArray {
    const rage::cmNodePort* m_pPorts;  // +0x00
    uint16_t                m_count;   // +0x04
};

/**
 * cmAction — vtable @ 0x82052224. Its base, rage::cmBlock (vtable @ 0x8205678C),
 * is not decompiled; the members and methods marked "block" belong to it.
 *
 * The destructor (0x821793D0) only runs the base destructor, 0x822771E0.
 */
class cmAction {
public:
    virtual ~cmAction();
    virtual void vfn_1() {}                                // [1]
    virtual void Begin();                                  // [2]  @ 0x82260F90
    virtual void End();                                    // [3]  @ 0x82260F40
    virtual void SetPorts(const cmPortArray* pPorts);      // [4]  @ 0x82261030
    virtual void BeginSample(cmCamSample* pSample);        // [5]  @ 0x82261058
    virtual void Sample(cmCamSample* pSample);             // [6]  @ 0x82261088
    virtual void vfn_7(void* pArg);                        // [7]  @ 0x82277360 (block)
    virtual void vfn_8() {}                                // [8]
    virtual void vfn_9();                                  // [9]  @ 0x82277348 (block)
    virtual void ShiftOrigin(const rage::cmVec4& shift);   // [10] @ 0x822774B8 (block)
    virtual void OnBegin() {}                              // [11]
    virtual void OnEnd() {}                                // [12]
    virtual void OnBeginSample(cmCamSample* /*pSample*/) {}  // [13]
    virtual void OnSample(cmCamSample* pSample) = 0;       // [14]
    virtual bool CanRun() = 0;                             // [15]

    const rage::cmNodePort& GetPort(int index) const { return m_pPorts->m_pPorts[index]; }
    float        ReadPortFloat(int index) const;   // @ 0x822610B8
    rage::cmVec4 ReadPortVector(int index) const;  // @ 0x82261148

    const char*        m_pName;        // +0x04
    int32_t            m_unk08;        // +0x08
    int32_t            m_unk0C;        // +0x0C  2 or 0, given by the factory
    uint32_t           m_slotMask;     // +0x10  slots that the action writes
    uint32_t           m_unk14[2];     // +0x14
    rage::cmValue*     m_pUnk1C;       // +0x1C
    rage::cmValue*     m_pUnk20;       // +0x20  bool
    uint32_t           m_unk24[12];    // +0x24  arrays of the block
    const cmPortArray* m_pPorts;       // +0x54  null while the action is not running
    bool               m_useFallback;  // +0x58  the action could not run; m_pFallback takes the calls
    cmAction*          m_pFallback;    // +0x5C

private:
    void SetBlockPorts(const cmPortArray* pPorts);  // @ 0x822772A0 (block)
};

// "P_VelocityFollow". vtable @ 0x8203786C. Keeps the platform between two
// distances from a moving target and gives way when the target approaches.
// Ports: least distance, greatest distance, correction rate, target position.
class cmVelocityFollowAction : public cmAction {
public:
    ~cmVelocityFollowAction() override;
    void ShiftOrigin(const rage::cmVec4& shift) override;  // @ 0x8217B188
    void OnBeginSample(cmCamSample* pSample) override;     // @ 0x8217ACD0
    void OnSample(cmCamSample* pSample) override;          // @ 0x8217ADE0
    bool CanRun() override { return true; }                // @ 0x8210CBD0

    float        m_bearingOffset;  // +0x60  bearing still to be corrected
    float        m_height;         // +0x64
    rage::cmVec4 m_lastTarget;     // +0x70
};

// "H_SmoothLookAt_LimitedTilt". vtable @ 0x820378B4.
// Ports: blend factor, target position, wanted tilt speed, factor for the tilt
// speed, least tilt, greatest tilt.
class cmSmoothLookAtLimitedTiltAction : public cmAction {
public:
    ~cmSmoothLookAtLimitedTiltAction() override;
    void OnBeginSample(cmCamSample* pSample) override;  // @ 0x8217B550
    void OnSample(cmCamSample* pSample) override;       // @ 0x8217B1D8
    bool CanRun() override { return true; }             // @ 0x8210CBD0

    float m_tilt;       // +0x60
    float m_tiltSpeed;  // +0x64
};

// ── Sampler functions ────────────────────────────────────────────────────────
//
// Each implements one or more named actions. cm_camera_factories.cpp pairs them
// with the slots of each action.

typedef void (*cmCamSampler)(cmCamSample* pSample, const cmAction* pAction);

void CamSample_DoNothing(cmCamSample* pSample, const cmAction* pAction);             // @ 0x82179728
void CamSample_SetDepth(cmCamSample* pSample, const cmAction* pAction);              // @ 0x82179740
void CamSample_SetDistanceEdge(cmCamSample* pSample, const cmAction* pAction);       // @ 0x821797F8
void CamSample_SetVertigo(cmCamSample* pSample, const cmAction* pAction);            // @ 0x821798A8
void CamSample_SetFilm(cmCamSample* pSample, const cmAction* pAction);               // @ 0x82179918
void CamSample_SetHeading(cmCamSample* pSample, const cmAction* pAction);            // @ 0x821799D0
void CamSample_SetCamera(cmCamSample* pSample, const cmAction* pAction);             // @ 0x82179A88
void CamSample_SetPlatform(cmCamSample* pSample, const cmAction* pAction);           // @ 0x82179B30
void CamSample_LookAt(cmCamSample* pSample, const cmAction* pAction);                // @ 0x82179BD8
void CamSample_SmoothLookAt(cmCamSample* pSample, const cmAction* pAction);          // @ 0x82179D80
void CamSample_SetAll(cmCamSample* pSample, const cmAction* pAction);                // @ 0x8217A060
void CamSample_StartBehindPlayer(cmCamSample* pSample, const cmAction* pAction);     // @ 0x8217A238
void CamSample_TwoPointAlignment(cmCamSample* pSample, const cmAction* pAction);     // @ 0x8217A488
void CamSample_FollowSimple(cmCamSample* pSample, const cmAction* pAction);          // @ 0x8217A7B8
void CamSample_Drive(cmCamSample* pSample, const cmAction* pAction);                 // @ 0x8217A968
void CamSample_Pivot(cmCamSample* pSample, const cmAction* pAction);                 // @ 0x8217AB50
void CamSample_ToPlatform(cmCamSample* pSample, const cmAction* pAction);            // @ 0x8217B568
void CamSample_ToZeroBearingPlatform(cmCamSample* pSample, const cmAction* pAction); // @ 0x8217B718
void CamSample_FromPlatform(cmCamSample* pSample, const cmAction* pAction);          // @ 0x8217B890
void CamSample_BearingToPlatform(cmCamSample* pSample, const cmAction* pAction);     // @ 0x8217BA00
void CamSample_BearingToHead(cmCamSample* pSample, const cmAction* pAction);         // @ 0x8217BB20
void CamSample_BearingToHeadMovePlatform(cmCamSample* pSample, const cmAction* pAction);  // @ 0x8217BC40
void CamSample_CutCamera(cmCamSample* pSample, const cmAction* pAction);             // @ 0x8217BDE0
void CamSample_CutPlatform(cmCamSample* pSample, const cmAction* pAction);           // @ 0x8217BE70
