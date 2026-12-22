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

class camViewCS;

/**
 * camBaseCS — vtable @ 0x82036454, base of the cameras.
 *
 * Only the virtuals that are called here are declared; the numbers are those of the
 * original vtable. charViewCS (char_view/char_view.cpp) and CMtoCSAdapter (vtable
 * @ 0x82036844) derive from it.
 */
class camBaseCS {
public:
    camBaseCS();                                     //      @ 0x8216D9B8
    virtual ~camBaseCS() = default;                  // [0]  @ 0x8216DAA0
    virtual void Reset() = 0;                        // [8]
    virtual void Update() = 0;                       // [9]
    virtual void ApplyToViewport() = 0;              // [10]

    /** Attaches the camera to a view and to its viewport. Inlined in the original. */
    void SetView(camViewCS* pView);

    uint32_t         m_unk04 = 0;                    // +0x04
    uint32_t         m_unk08 = 0;                    // +0x08
    rage::cmMatrix34 m_matrix;                       // +0x10
    rage::cmMatrix34 m_matrix50;                     // +0x50
    const rage::cmMatrix34* m_pTarget = nullptr;     // +0x90  charViewCS adds its translation to the position
    camViewCS*       m_pView = nullptr;              // +0x94
    cameraViewport*  m_pViewport = nullptr;          // +0x98
    float            m_unk9C = 1.2f;                 // +0x9C  "BlendTime"
    float            m_blendGoal = 1.0f;             // +0xA0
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
    void Start();                      // @ 0x821750D0, not decompiled

    camBaseCS* m_pFrom;                // +0xC0
    camBaseCS* m_pTo;                  // +0xC4
    camBaseCS* m_pNext;                // +0xC8  where to go once m_pTo is reached
    float      m_progress;             // +0xCC
    float      m_unkD0;                // +0xD0
    float      m_unkD4;                // +0xD4
};

/** camViewCS — vtable @ 0x82036330. Shows the picture of one camera in a viewport. */
class camViewCS {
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

    virtual ~camViewCS() = default;                       // [0]  @ 0x8216CAF8
    virtual void RegisterFields(void* pParser);           // [3]  @ 0x8216CEB0
    virtual const char* GetDirectory() const;             // [6]  @ 0x82177830
    virtual const char* GetFileType() const;              // [7]  @ 0x8216CAE8 (was GetName)
    virtual void Reset();                                 // [8]  @ 0x8216CE40
    virtual void Update();                                // [9]  @ 0x8216CD30
    virtual void ApplyToViewport();                       // [10] @ 0x8216CD88

    /** Changes the camera. Returns true if the view moves to it instead of cutting. @ 0x8216CB58 */
    bool SetCamera(camBaseCS* pCamera, const Callback& callback);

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

/** A camera shot in the game data, as far as camShot uses it. */
struct cameraShotDefinition {
    uint8_t     m_unk00[0x10];
    const char* m_pName;                                  // +0x10
};

/** camShot — vtable @ 0x82035CFC, a state of camShotMgr that does nothing itself. */
class camShot final : public pongnet::State {
public:
    const char* GetName() const override { return m_pDefinition->m_pName; }   // [13] @ 0x82165448
    bool CanTransitionTo(int /*nextState*/) const override { return true; }   // [14] not in the original

    const cameraShotDefinition* m_pDefinition = nullptr;  // +0x08
    void*                       m_pMachine2 = nullptr;    // +0x0C  the camera machine of the shot
};

/** A list of shots to choose from. Slots are those of the original vtable. */
class cameraShotSet {
public:
    virtual int GetShotIndex() = 0;                       // [27] -1 if there is no shot
    virtual const char* GetName() = 0;                    // [28]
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

    void SetShot(cameraShotSet* pSet);                    // @ 0x82165768

    /** True during the update in which the shot changed. */
    bool HasShotChanged() const { return m_lastState != m_currentState; }

    int32_t m_lastState = kNoState;                       // +0x14  the state before the last update
    int32_t m_shotIndex = -1;                             // +0x18
    int32_t m_unk1C = -1;                                 // +0x1C
};

/** Something with a virtual destructor that a pongCameraState owns: the order of its random shots. */
struct cameraShuffle {
    virtual ~cameraShuffle() = default;
};

/**
 * pongCameraState — vtable @ 0x82036058, a graph of shots and its current node.
 *
 * pong_camera_graph.cpp has the code that walks the graphs. It works on objects in
 * guest memory, so it has its own declarations of this class and the next.
 */
class pongCameraState {
public:
    virtual ~pongCameraState();                           // [0]  @ 0x82167770

    void*          m_pNodes = nullptr;                    // +0x04
    int32_t        m_currentNode = 0;                     // +0x08
    int32_t        m_startNode = 0;                       // +0x0C
    cameraShuffle* m_pShuffle = nullptr;                  // +0x10
};

/** pongCamGovernor — vtable @ 0x82036064, a set of linked graphs and the time they are at. */
class pongCamGovernor {
public:
    virtual ~pongCamGovernor();                           // [0]  @ 0x82168890, body 0x821688E0

    pongCameraState*  m_pRootState = nullptr;             // +0x04
    float             m_time = 0.0f;                      // +0x08
    float             m_window = 0.0f;                    // +0x0C
    int32_t           m_unk10[3] = {-1, -1, -1};          // +0x10
    bool              m_unk1C = false;                    // +0x1C  set for the first governor of pongCineCamMgr
    pongCameraState** m_ppStates = nullptr;               // +0x20
    uint16_t          m_stateCount = 0;                   // +0x24
    uint16_t          m_stateCapacity = 0;                // +0x26
};

/** pongCineCamMgr — vtable @ 0x82036070, chooses the cameras of replays and cinematics. */
class pongCineCamMgr {
public:
    pongCineCamMgr();                                     //      @ 0x82166EA0
    virtual ~pongCineCamMgr();                            // [0]  @ 0x82166FD8, body 0x82167028

    int32_t          m_unk04 = 0;                         // +0x04
    int32_t          m_unk08 = 0;                         // +0x08
    bool             m_unk0C = false;                     // +0x0C
    pongCamGovernor* m_pGovernors[2];                     // +0x10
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
    cameraMachine* m_pMachine;                            // +0x04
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

    uint32_t          m_unk10 = 0;                        // +0x10  the vtable of the event listener base
    cameraViewport*   m_pViewport = nullptr;              // +0x14
    cameraViewport*   m_pFrameViewports = nullptr;        // +0x18  one for each buffered frame
    int32_t           m_currentCamera = 0;                // +0x1C
    camBaseCS*        m_pCameras[kCameraCount] = {};      // +0x20  the match camera, then the character view
    camViewCS*        m_pView = nullptr;                  // +0x28
    pongCineCamMgr*   m_pCinematics = nullptr;            // +0x2C
    camBaseCS*        m_pMatchCamera = nullptr;           // +0x30  same as m_pCameras[0]
    pongCMCamera*     m_pCMCamera = nullptr;              // +0x34
    int32_t           m_unk38 = 0;                        // +0x38  how the angle of a shot is chosen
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
