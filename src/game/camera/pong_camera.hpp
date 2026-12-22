/**
 * pong_camera.hpp — The camera manager, its view and the manager of camera shots
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#pragma once

#include <cstdint>

#include "camera_viewport.hpp"
#include "cm_cam_actions.hpp"
#include "game/data/xml_data_node.hpp"
#include "game/network/pong_net_state_machine.hpp"
#include "rage/parFileIO.hpp"

class camViewCS;
class pongCineCamMgr;
struct gdCamData;
struct gdShotData;
struct gdShotSet;

/**
 * camBaseCS — vtable @ 0x82036454, base of the cameras: charViewCS
 * (char_view/char_view_camera.hpp), CMtoCSAdapter and camBlendCamera.
 */
class camBaseCS : public rage::parFileIO {
public:
    camBaseCS();                                     //      @ 0x8216D9B8
    ~camBaseCS() override = default;                 // [0]  @ 0x8216DAA0
    void RegisterFields(void* pParser) override;     // [3]  @ 0x8216DBB8
    void PostLoad() override;                        // [4]  @ 0x8216DCB0 (was ApplyFields)
    const char* GetDirectory() const override;       // [6]  @ 0x8216DB00
    virtual void Reset() = 0;                        // [8]
    virtual void Update() = 0;                       // [9]
    virtual void ApplyToViewport() {}                // [10] empty
    virtual void Translate(const rage::cmVec4* pOffset);    // [11] @ 0x8216DB88
    virtual void vfn_12() {}                         // [12] empty in all classes

    /** Gives the angle and the clip distances to the viewport, if there is one. @ 0x8216DB10 */
    void UpdateViewport();

    /** Attaches the camera to a view and to its viewport. Inlined in the original. */
    void SetView(camViewCS* pView);

    uint32_t         m_unk08 = 0;                    // +0x08
    rage::cmMatrix34 m_matrix;                       // +0x10
    rage::cmMatrix34 m_matrix50;                     // +0x50
    const rage::cmMatrix34* m_pTarget = nullptr;     // +0x90  charViewCS adds its translation to the position
    camViewCS*       m_pView = nullptr;              // +0x94
    cameraViewport*  m_pViewport = nullptr;          // +0x98
    float            m_blendTime = 1.2f;             // +0x9C
    float            m_blendGoal = 1.0f;             // +0xA0  the speed at the end of a blend
    float            m_fieldOfView = 65.0f;          // +0xA4  degrees
    float            m_nearClip = 0.25f;             // +0xA8
    float            m_farClip = 150.0f;             // +0xAC
    float            m_unkB0 = 0.0f;                 // +0xB0
    bool             m_isTimeWarpIgnored = false;    // +0xB4  "IgnoreTimeWarp"
    uint8_t          m_padB5[0x0B] = {};             // +0xB5  derived classes start at +0xC0
};

/** A camera that moves from one camera to another. Its original class name is not known. */
class camBlendCamera : public camBaseCS {
public:
    /** Starts the move, or shows one of the two cameras if none is to be made. @ 0x821750D0 */
    void Start();

    camBaseCS* m_pFrom;                // +0xC0
    camBaseCS* m_pTo;                  // +0xC4
    camBaseCS* m_pNext;                // +0xC8  where to go once m_pTo is reached
    float      m_progress;             // +0xCC
    float      m_startGoal;            // +0xD0  m_blendGoal of the camera it comes from
    float      m_duration;             // +0xD4
};

/** camViewCS — vtable @ 0x82036330. Shows the picture of one camera in a viewport. */
class camViewCS : public rage::parFileIO {
public:
    // Values of m_transition. What sets 0 to 2 has not been found, except that Reset
    // and Update set 0.
    enum Transition : uint16_t {
        kNone = 0,
        kRequested = 3,
        kCut = 4,
    };

    struct Callback {
        uint32_t m_words[4];           // a callback object, copied but not called here
    };

    ~camViewCS() override = default;                      // [0]  @ 0x8216CAF8
    void RegisterFields(void* pParser) override;          // [3]  @ 0x8216CEB0
    const char* GetFileType() const override;             // [7]  @ 0x8216CAE8 (was GetName)
    virtual void Reset();                                 // [8]  @ 0x8216CE40
    virtual void Update();                                // [9]  @ 0x8216CD30
    virtual void ApplyToViewport();                       // [10] @ 0x8216CD88

    /** Changes the camera. Returns true if the view moves to it instead of cutting. @ 0x8216CB58 */
    bool SetCamera(camBaseCS* pCamera, const Callback& callback);

    /** Shows a camera at once. Expanded inline in the original. */
    void CutTo(camBaseCS* pCamera);

    int32_t         m_unk08 = 0;                          // +0x08
    int32_t         m_unk0C = 0;                          // +0x0C
    uint16_t        m_transition = kNone;                 // +0x10
    float           m_transitionTime = 0.0f;              // +0x14
    Callback        m_callback = {};                      // +0x18
    cameraViewport* m_pViewport = nullptr;                // +0x28
    camBaseCS*      m_pCamera = nullptr;                  // +0x2C
    camBaseCS*      m_pTargetCamera = nullptr;            // +0x30  the camera the view is moving to
    camBlendCamera* m_pBlendCamera = nullptr;             // +0x34
    bool            m_useGlobalClip = false;              // +0x38
    float           m_farClip = 0.0f;                     // +0x3C
    float           m_nearClip = 0.0f;                    // +0x40
    bool            m_unk44 = false;                      // +0x44
};

/**
 * CMtoCSAdapter — vtable @ 0x82036844, 0x11B0 bytes. The match camera: it shows what the
 * camera machine of the shot computes. Only what is used elsewhere is declared.
 */
class CMtoCSAdapter : public camBaseCS {
public:
    // Not decompiled.
    void SetShot(const class camShot* pShot);             // @ 0x82172580
    void SetMatrix(const rage::cmMatrix34* pMatrix);      // @ 0x821722F8

    /** Finds out which of the players and the ball an animated camera has in its picture. @ 0x82170430 */
    void CheckViewOfAnimation(const gdCamData* pCamera);
    /** The same for a given view. The angle is in radians. @ 0x8216FAF0 */
    void CheckView(float fieldOfView, float aspectRatio, const rage::cmMatrix34& matrix);

    bool         m_unkC0;                                 // +0xC0  copied to ActiveCamera at each new shot
    uint8_t      m_unkC1[4];
    bool         m_isOneshot;                             // +0xC5  the shot runs once, as its graph says
    uint8_t      m_unkC6[0xA];
    rage::cmVec4 m_unkD0;                                 // +0xD0  cleared for each new shot, except within a sequence
    float        m_startTime;                             // +0xE0  how far into its movement the shot starts
    uint8_t      m_unkE4[0x5D];
    bool         m_unk141;                                // +0x141  cleared at the end of a replay
};

/** camShot — vtable @ 0x82035CFC, a state of camShotMgr that does nothing itself. */
class camShot final : public pongnet::State {
public:
    const char* GetName() const override { return GetShotName(); }   // [13] @ 0x82165448
    bool CanTransitionTo(int /*nextState*/) const override { return true; }   // [14] not in the original

    const gdShotData* m_pDefinition = nullptr;            // +0x08
    void*             m_pTuning = nullptr;                // +0x0C  what 0x82178DD8 made of the tuning file, if there is one

private:
    const char* GetShotName() const;
};

/**
 * camShotMgr — vtables @ 0x82035EB8 and 0x82035ECC.
 *
 * State 0 is "no shot"; shot i is state i + 1. The original has an empty base class in
 * front of the state machine, so offsets there are 4 higher than those given here.
 */
class camShotMgr final : public pongnet::StateMachine {
public:
    void Update() override;                               // [4]  @ 0x82165458
    void CreateStates() override;                         // [8]  @ 0x82165468
    void DestroyStates() override;                        // [9]  @ 0x82165558
    void onReset() override;                              // [10] @ 0x821655D8 (was OnReset)
    bool onIsStateChangeOK(int state) override;           // [13] @ 0x821655F0 (was CanTransition)
    void OnTransition() override;                         // [14] @ 0x82165608

    /** Reads the tuning files of the shots. @ 0x821656A0 */
    void LoadTuning();

    /** Changes to the current shot of the set. @ 0x82165768 */
    void SetShot(const gdShotSet* pSet);

    /** True during the update in which the shot changed. */
    bool HasShotChanged() const { return m_lastState != m_currentState; }

    int32_t m_lastState = kNoState;                       // +0x14  the state before the last update
    int32_t m_shotIndex = -1;                             // +0x18
    int32_t m_shotSetIndex = -1;                          // +0x1C  set by those who call SetShot
};

/** Values of the camera tuning file, by name. Slots are those of the original vtable. */
class cameraTuningTable {
public:
    virtual void* GetValue(void* pEntry) = 0;             // [2]
    virtual void* Find(const char* pName) = 0;            // [3]
};

/** The camera machine that pongCMCamera (vtable @ 0x82036508) runs. */
struct cameraMachine {
    uint8_t              m_unk00[0x34];
    cameraTuningTable*   m_pTuning;                       // +0x34
    uint8_t              m_unk38[4];
    const cmCamTunables* m_pTunables;                     // +0x3C
};

struct pongCMCamera {
    virtual ~pongCMCamera() = default;                    // [0] @ 0x8216DD08

    /** Whether the movement of the camera has an end. @ 0x8216E6C0 */
    bool HasFinish() const;
    /** Whether it is there. @ 0x8216E710 */
    bool IsFinished() const;

    cameraMachine* m_pMachine;                            // +0x04
    uint8_t        m_unk08[0xC];
    void*          m_pTuningFactory;                      // +0x14  first argument of 0x82178DD8
};

/**
 * pongCameraMgr — vtables @ 0x82035E24 and 0x82035EA8, 0x3C bytes.
 *
 * Create (0x82165960) and the handler of game events (0x82166678) are not decompiled.
 */
class pongCameraMgr : public xmlDataNode {
public:
    static constexpr int kFrameCount = 2;
    static constexpr int kCameraCount = 2;

    ~pongCameraMgr() override;                            // [0]  @ 0x821658E0
    bool IsType(uint32_t typeId) const override;          // [20] @ 0x821657F8
    void RegisterFields() override {}                     // [21]
    const char* GetTypeName() const override;             // [22] @ 0x82165830 (was GetKey)
    virtual void Terminate();                             // [24] @ 0x82165F30 (was Destroy)
    virtual void Reset();                                 // [25] @ 0x82166068
    virtual void Update();                                // [27] @ 0x82166118

    void CaptureFrameViewport();                          // @ 0x82166280

    /** Makes the camera and the depth of field follow a new shot. @ 0x82166470 */
    void ApplyShot(const camShot* pShot);

    /** How far what m_focusTarget tells is from the camera. @ 0x82166370 */
    float GetFocusDistance() const;

    uint32_t          m_unk10 = 0;                        // +0x10  the vtable of the event listener base
    cameraViewport*   m_pViewport = nullptr;              // +0x14
    cameraViewport*   m_pFrameViewports = nullptr;        // +0x18  one for each buffered frame
    int32_t           m_currentCamera = 0;                // +0x1C
    camBaseCS*        m_pCameras[kCameraCount] = {};      // +0x20  the match camera, then the character view
    camViewCS*        m_pView = nullptr;                  // +0x28
    pongCineCamMgr*   m_pCinematics = nullptr;            // +0x2C
    CMtoCSAdapter*    m_pMatchCamera = nullptr;           // +0x30  same as m_pCameras[0]
    pongCMCamera*     m_pCMCamera = nullptr;              // +0x34
    int32_t           m_focusTarget = 0;                  // +0x38  a dofTrackingType
};

/** What the rest of the game knows about the camera. The object is at *0x8271A32C. */
struct ActiveCamera {
    const rage::cmMatrix34* m_pMatrix;                    // +0x00
    bool                    m_isValid;                    // +0x04
    bool                    m_unk05;                      // +0x05
    bool                    m_cameraHasSides;             // +0x06
    int32_t                 m_onePlayerShotSet;           // +0x08  the sets of shots used in play
    int32_t                 m_twoPlayerShotSet;           // +0x0C

    /** Changes to a shot of the set for this match. @ 0x821E7BD0 */
    void SelectShot(int32_t position) const;
};

/** Settings of the camera shake. */
struct cameraShake {
    rage::cmVec4 m_rotationAmplitude;                     // +0x00
    rage::cmVec4 m_rotationFrequency;                     // +0x10
    rage::cmVec4 m_rotationRandom;                        // +0x20
    rage::cmVec4 m_translationAmplitude;                  // +0x30
    rage::cmVec4 m_translationFrequency;                  // +0x40
    rage::cmVec4 m_translationRandom;                     // +0x50
    float        m_stompTime;                             // +0x60
    float        m_magnitude;                             // +0x64
    bool         m_isEnabled;                             // +0x68
    bool         m_isContinuous;                          // +0x69

    void LoadTuning();                                    // @ 0x8216D0C0
};
