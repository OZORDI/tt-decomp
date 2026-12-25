/**
 * pong_camera.hpp — The camera manager, its view and the manager of camera shots
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#pragma once

#include <cstdint>

#include "camera_viewport.hpp"
#include "cm_cam_actions.hpp"
#include "scene/sg_node.hpp"
#include "game/match/pong_context.hpp"
#include "game/network/pong_net_state_machine.hpp"
#include "pong_cm_camera.hpp"
#include "rage/parFileIO.hpp"

class CMtoCSAdapter;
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
    void PostLoad() override;                        // [4]  @ 0x8216DCB0
    const char* GetDirectory() const override;       // [6]  @ 0x8216DB00
    virtual void Reset() = 0;                        // [8]
    virtual void Update() = 0;                       // [9]
    virtual void ApplyToViewport() {}                // [10] empty
    virtual void Translate(const rage::cmVec4* pOffset);    // [11] @ 0x8216DB88
    virtual void OnReservedAfterTranslate() {}       // [12] empty in all classes; no caller found, purpose unknown

    /** Gives the angle and the clip distances to the viewport, if there is one. @ 0x8216DB10 */
    void UpdateViewport();

    /** Attaches the camera to a view and to its viewport. Inlined in the original. */
    void SetView(camViewCS* pView);

    uint32_t         m_reservedAtStart = 0;          // +0x08  only cleared, purpose unknown
    rage::Matrix34 m_matrix;                       // +0x10
    rage::Matrix34 m_reservedMatrix;               // +0x50  moved together with m_matrix, nothing reads it
    const rage::Matrix34* m_pTarget = nullptr;     // +0x90  charViewCS adds its translation to the position
    camViewCS*       m_pView = nullptr;              // +0x94
    cameraViewport*  m_pViewport = nullptr;          // +0x98
    float            m_blendTime = 1.2f;             // +0x9C
    float            m_blendGoal = 1.0f;             // +0xA0  the speed at the end of a blend
    float            m_fieldOfView = 65.0f;          // +0xA4  degrees
    float            m_nearClip = 0.25f;             // +0xA8
    float            m_farClip = 150.0f;             // +0xAC
    float            m_aspectRatio = 0.0f;           // +0xB0
    bool             m_isTimeWarpIgnored = false;    // +0xB4  "IgnoreTimeWarp"
    uint8_t          m_paddingAtEnd[0x0B];           // +0xB5  derived classes start at +0xC0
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
    const char* GetFileType() const override;             // [7]  @ 0x8216CAE8
    virtual void Reset();                                 // [8]  @ 0x8216CE40
    virtual void Update();                                // [9]  @ 0x8216CD30
    virtual void ApplyToViewport();                       // [10] @ 0x8216CD88

    /** Changes the camera. Returns true if the view moves to it instead of cutting. @ 0x8216CB58 */
    bool SetCamera(camBaseCS* pCamera, Transition transition, float transitionTime, Callback callback);

    /** Shows a camera at once. Expanded inline in the original. */
    void CutTo(camBaseCS* pCamera);

    int32_t         m_reservedAtStart[2] = {};            // +0x08  only cleared, purpose unknown
    uint16_t        m_transition = kNone;                 // +0x10
    float           m_transitionTime = 0.0f;              // +0x14
    Callback        m_callback = {};                      // +0x18
    cameraViewport* m_pViewport = nullptr;                // +0x28
    camBaseCS*      m_pCamera = nullptr;                  // +0x2C
    camBaseCS*      m_pTargetCamera = nullptr;            // +0x30  the camera the view is moving to
    camBlendCamera* m_pBlendCamera = nullptr;             // +0x34
    bool            m_useGlobalClip = false;              // +0x38
    float           m_farClip = 300.0f;                   // +0x3C
    float           m_nearClip = 0.25f;                   // +0x40
    bool            m_reservedFlag = false;               // +0x44  only cleared, purpose unknown
};

/** camShot — vtable @ 0x82035CFC, a state of camShotMgr that does nothing itself. */
class camShot final : public fsmState {
public:
    const char* GetName() const override { return GetShotName(); }   // [13] @ 0x82165448

    const gdShotData* m_pDefinition = nullptr;            // +0x08
    rage::cmTuningDiff* m_pTuning = nullptr;              // +0x0C  the tunables of this shot, if it has a file

private:
    const char* GetShotName() const;
};

/**
 * camShotMgr — vtables @ 0x82035EB8 and 0x82035ECC.
 *
 * State 0 is "no shot"; shot i is state i + 1. The slots given are those of the state
 * machine, which is the second base and begins at +0x04. Nothing registers the manager as
 * a receiver of messages.
 */
class camShotMgr final : public msgMsgSink, public fsmMachine {
public:
    void Process(const pongMessage* /*message*/) override {}
    ~camShotMgr() override = default;                     // [0]  @ 0x82166DC0, only the state machine has work to do; through fsmMachine 0x82166E38
    void Update() override;                               // [4]  @ 0x82165458
    void CreateStates(void* argument) override;                         // [8]  @ 0x82165468
    void DestroyStates() override;                        // [9]  @ 0x82165558
    void onReset() override;                              // [10] @ 0x821655D8
    bool onIsStateChangeOK(int state) override;           // [13] @ 0x821655F0
    void OnTransition() override;                         // [14] @ 0x82165608

    /** Reads the tuning files of the shots. @ 0x821656A0 */
    void LoadTuning();

    /** Changes to the current shot of the set. @ 0x82165768 */
    void SetShot(const gdShotSet* pSet);

    /** True during the update in which the shot changed. */
    bool HasShotChanged() const { return m_lastState != m_currentState; }

    int32_t m_lastState = kNoState;                       // +0x18  the state before the last update
    int32_t m_shotIndex = -1;                             // +0x1C
    int32_t m_shotSetIndex = -1;                          // +0x20  set by those who call SetShot
};

/**
 * pongCameraMgr — vtables @ 0x82035E24 and 0x82035EA8, 0x3C bytes.
 */
class pongCameraMgr : public sgNode, public msgMsgSink {
public:
    static constexpr int kFrameCount = 2;

    enum Camera : int32_t {
        kMatchCamera = 0,
        kCharacterCamera = 1,
        kCameraCount = 2,
    };

    /** Also becomes g_pCameraMgr. Expanded inline in the original. */
    pongCameraMgr();
    ~pongCameraMgr() override;                            // [0]  @ 0x821658E0; through msgMsgSink 0x82166DB8
    bool IsType(uint32_t typeId) const override;          // [20] @ 0x821657F8
    void AddValues() override {}                     // [21]
    const char* GetTypeName() const override;             // [22] @ 0x82165830
    void Initialize() override;                           // [23] @ 0x82165960
    void Terminate() override;                            // [24] @ 0x82165F30
    void Reset() override;                                // [25] @ 0x82166068
    void Update() override;                               // [27] @ 0x82166118

    /** Follows the ball, the rally and the scenes. [1] of the second vtable, @ 0x82166678 */
    void Process(const pongMessage* pMessage) override;

    /** Shows the picture of one of the cameras. @ 0x821665B8 */
    void SetCamera(Camera camera);

    void CaptureFrameViewport();                          // @ 0x82166280

    /** Makes the viewport of the frame that is being drawn the current one. @ 0x82166310 */
    void UseFrameViewport() const;

    /** Makes the camera and the depth of field follow a new shot. @ 0x82166470 */
    void ApplyShot(const camShot* pShot);

    /** How far what m_focusTarget tells is from the camera. @ 0x82166370 */
    float GetFocusDistance() const;

    // Set by Initialize; the constructor of the original leaves them as they are.
    cameraViewport*   m_pViewport;                        // +0x14
    cameraViewport*   m_pFrameViewports;                  // +0x18  one for each buffered frame
    int32_t           m_currentCamera;                    // +0x1C
    camBaseCS*        m_pCameras[kCameraCount];           // +0x20  see Camera
    camViewCS*        m_pView;                            // +0x28
    pongCineCamMgr*   m_pCinematics;                      // +0x2C
    CMtoCSAdapter*    m_pMatchCamera;                     // +0x30  same as m_pCameras[0]
    pongCMCamera*     m_pCMCamera;                        // +0x34
    int32_t           m_focusTarget = 0;                  // +0x38  a dofTrackingType

private:
    void ChangeShake(const pongMessage* pMessage);
    void StartSideShift(const pongMessage* pMessage);
    void SelectFirstShot() const;
};

/** What the rest of the game knows about the camera. The object is at *0x8271A32C. */
struct ActiveCamera {
    const rage::Matrix34* m_pMatrix = nullptr;          // +0x00
    bool                    m_isValid = true;             // +0x04
    bool                    m_isCameraPosZ = true;        // +0x05
    bool                    m_cameraHasSides = true;      // +0x06
    int32_t                 m_onePlayerShotSet = -1;      // +0x08  the sets of shots used in play
    int32_t                 m_twoPlayerShotSet = -1;      // +0x0C

    /** Changes to a shot of the set for this match. @ 0x821E7BD0 */
    void SelectShot(int32_t position) const;
    /** Changes to the other set of shots for this match, if there are two of them. @ 0x821E7E50 */
    void SwitchShotSet() const;
};

extern camShotMgr* g_pCamShotMgr;  // @ 0x8271A318  the camera shot manager
extern ActiveCamera* g_pActiveCamera;  // @ 0x8271A32C  the active camera record
extern pongCameraMgr* g_pCameraMgr;  // @ 0x8260641C  the camera machine
