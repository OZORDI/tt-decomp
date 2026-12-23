/**
 * pong_camera.cpp — The camera manager, its view and the manager of camera shots
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "match_camera.hpp"
#include "pong_camera.hpp"
#include "rage/data/dat_parser.hpp"

#include <cmath>
#include <cstdint>

#include "game/char_view/char_view_camera.hpp"
#include "game/creature/creature_slots.hpp"
#include "game/data/gd_clip_data.hpp"
#include "game/data/gd_shot_data.hpp"
#include "game/pong_motion_blur.hpp"
#include "graphics/grc_device.hpp"
#include "pong_camera_graph.hpp"
#include "rage/fiAssetManager.hpp"

using pongnet::State;
using pongnet::StateMachine;

extern "C" {
extern "C" void nop_8240E6D0(const char* pFormat, ...);  // debug text, compiled out
extern uint32_t g_phFrameIndex;              // @ 0x826065DC  the frame that is being filled
extern uint32_t g_phFrameCounter;            // @ 0x825C4898  the frame that is being drawn
char* rage_strDuplicate(const char* pText);  // @ 0x820C29E0
void rage_free(void* pMemory);               // @ 0x820C00C0
}

void game_2E80(void* pViewport);             // @ 0x82152E80  sends its matrices to the device
void PostGameMessage(int messageId, int targets, int count, void* arguments);  // @ 0x8225E6E0

// These globals have names from other files. What they hold is given here.
extern void* g_pCameraMgr;                   // @ 0x8260641C  pongCameraMgr*
extern void* g_pCamShotMgr;                  // @ 0x8271A318  camShotMgr*
extern void* gdShotMultiSet_Cast(void* shotSet);    // @ 0x82101700  null for a set of another type
extern void* g_pMatchConfig;                 // @ 0x8271A32C  ActiveCamera*
extern void* g_pShell;                       // @ 0x825EAB30  its displaySettings part
extern void* g_pHudOverlay;                  // @ 0x825EBAA0  cameraViewport* that is being drawn
extern void* g_pShotDataMgr;                 // @ 0x8271A314  gdShotDataMgr*
extern void* g_pLogicalClipDataMgr;          // @ 0x8271A380  gdLogicalClipDataMgr*
extern void* g_renderContext;                // @ 0x826063D4
extern uint32_t g_gameBallStatePtr;          // @ 0x8271A2F4  guest address of a pointer to the ball
extern const char* g_optionNoDof[4];         // @ 0x825CA360  "nodof"
extern const char* g_optionCamPrintDebug[4]; // @ 0x825CA98C  "camprintdebug"
extern uint8_t  g_cameraSideFlag0;           // @ 0x826064CD
extern uint8_t  g_cameraSideFlag1;           // @ 0x826064CE
extern uint8_t  lbl_82606419;                // @ 0x82606419  set when a transition follows a finished shot
extern const char* lbl_82606420;             // @ 0x82606420  the condition that was just used, see pong_camera_graph.cpp

/** Part of the object at *0x825EAB28. */
struct MatchControllersView {
    uint8_t m_unk00[0x38];
    int32_t m_controllers[2];                // +0x38  1: someone plays here
};

/** Part of the object at *0x826063D4. */
struct RenderFocusView {
    uint8_t m_unk00[0xFC];
    bool    m_isDepthOfFieldOn;              // +0xFC
    float   m_focusDistance;                 // +0x100
    float   m_unk104;                        // +0x104
    float   m_focusFalloff;                  // +0x108
    float   m_focusBlurMax;                  // +0x10C
};

static const rage::cmMatrix34 kIdentity = {
    {{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 0.0f}, {}}};    // @ 0x825CB800

static pongCameraMgr* GetCameraManager() {
    return static_cast<pongCameraMgr*>(g_pCameraMgr);
}

static const gdShotDataMgr* GetShotData() {
    return static_cast<const gdShotDataMgr*>(g_pShotDataMgr);
}

static ActiveCamera* GetActiveCamera() {
    return static_cast<ActiveCamera*>(g_pMatchConfig);
}

// ── Tuning values ───────────────────────────────────────────────────────────

static const rage::cmValue* FindTuningValue(const char* pName) {
    const rage::cmTuningSet* const pTuning = GetCameraManager()->m_pCMCamera->m_pMachine->m_data.m_pTuning;
    return pTuning->GetValue(pTuning->FindIndex(pName));
}

/** pongCameraMgr_GetTuningFloat @ 0x821734D0 (was pongCameraMgr_34D0_2hr) | size: 0x78 */
float pongCameraMgr_GetTuningFloat(const char* pName) {
    return FindTuningValue(pName)->m_float;
}

/** pongCameraMgr_GetTuningInt @ 0x82173548 (was pongCameraMgr_3548_2hr) | size: 0x78 */
uint32_t pongCameraMgr_GetTuningInt(const char* pName) {
    return static_cast<uint32_t>(FindTuningValue(pName)->m_int);
}

/** pongCameraMgr_GetTuningBool @ 0x821735C0 (was pongCameraMgr_35C0_2h) | size: 0x78 */
uint8_t pongCameraMgr_GetTuningBool(const char* pName) {
    return FindTuningValue(pName)->m_bool;
}

/** pongCameraMgr_GetTuningVector @ 0x82173638 (was pongCameraMgr_3638_2h) | size: 0x8C */
rage::cmVec4 pongCameraMgr_GetTuningVector(const char* pName) {
    return FindTuningValue(pName)->m_vector;
}

// ── pongCameraMgr ───────────────────────────────────────────────────────────

/** Names in the messages of SetCamera. @ 0x825C8A38 */
static const char* const kCameraNames[pongCameraMgr::kCameraCount] = {"CamMach", "CharView"};

/** pongCameraMgr::CreateObject @ 0x82165840 | size: 0xA0, with the constructor */
xmlNode* pongCameraMgr::CreateObject() {
    pongCameraMgr* const pManager = new pongCameraMgr;
    g_pCameraMgr = pManager;
    return pManager;
}

/** pongCameraMgr::~pongCameraMgr @ 0x821658E0 | size: 0x80 */
pongCameraMgr::~pongCameraMgr() {
    g_pCameraMgr = nullptr;
}

/** pongCameraMgr::IsType @ 0x821657F8 | size: 0x38 */
bool pongCameraMgr::IsType(uint32_t typeId) const {
    return typeId == 0x825C8A40 || typeId == 0x825C93D0;
}

/** pongCameraMgr::GetTypeName @ 0x82165830 | size: 0xC */
const char* pongCameraMgr::GetTypeName() const {
    return "pongCameraMgr";
}

/** pongCameraMgr::Create @ 0x82165960 | size: 0x5D0 */
void pongCameraMgr::Create() {
    constexpr uint32_t kMessageGroups = 0x207;

    m_pViewport = new cameraViewport;
    m_pFrameViewports = new cameraViewport[kFrameCount];
    if (const cameraViewport* const pScreen = static_cast<const cameraViewport*>(g_pHudOverlay)) {
        constexpr float kNearClip = 0.01f;           // @ 0x825C8078
        const float farClip = pScreen->m_farClip;
        const float aspectRatio = pScreen->GetAspectRatio();
        const float fieldOfView = pScreen->m_fieldOfView;
        m_pViewport->SetPerspective(fieldOfView, aspectRatio, kNearClip, farClip);
        m_pFrameViewports[0].SetPerspective(fieldOfView, aspectRatio, kNearClip, farClip);
        m_pFrameViewports[1].SetPerspective(fieldOfView, aspectRatio, kNearClip, farClip);
    }

    m_pView = new camViewCS;
    rage_free(m_pView->m_pFileName);
    m_pView->m_pFileName = rage_strDuplicate("pongcam");
    m_pView->m_useGlobalClip = true;
    m_pView->m_nearClip = 0.25f;
    m_pView->m_farClip = 150.0f;
    m_pView->m_pViewport = m_pViewport;

    pongCineCamMgr* const pCinematics = new pongCineCamMgr;
    m_pCinematics = pCinematics;
    const gdLogicalClipDataMgr* const pClips = static_cast<const gdLogicalClipDataMgr*>(g_pLogicalClipDataMgr);
    if (pClips->FindDef("ReplayTestRoot") == nullptr) {
        nop_8240E6D0("replay system failed to load a description.  please check 'assets/tune/camera/clips.xml' "
                     "for errors");
    }
    if (pClips->FindDef("InlineTestRoot") == nullptr) {
        pCinematics->m_isInlineMissing = true;
    }
    pCinematics->m_pGovernors[pongCineCamMgr::kReplayGovernor]->CreateStates();
    pCinematics->m_pGovernors[pongCineCamMgr::kReplayGovernor]->m_keepsShotInfo = true;
    pCinematics->m_pGovernors[pongCineCamMgr::kInlineGovernor]->CreateStates();

    m_pCMCamera = new pongCMCamera;
    m_pCMCamera->Init();
    m_pMatchCamera = new CMtoCSAdapter(m_pCMCamera);
    m_pCameras[kMatchCamera] = m_pMatchCamera;
    m_pMatchCamera->SetView(m_pView);
    m_pMatchCamera->Reset();
    m_pCameras[kCharacterCamera] = new charViewCS;

    m_currentCamera = kMatchCamera;
    m_pView->SetCamera(m_pCameras[kMatchCamera], camViewCS::Callback{});
    m_pCameras[kMatchCamera]->m_matrix = kIdentity;
    m_pCameras[kCharacterCamera]->m_matrix = kIdentity;
    GetActiveCamera()->m_pMatrix = &m_pView->m_pCamera->m_matrix;
    RegisterMessageSink(this, kMessageGroups);

    nop_8240E6D0("loading shot tuning files...");
    camShotMgr* const pShots = new camShotMgr;
    g_pCamShotMgr = pShots;
    pShots->Start(nullptr);
    pShots->LoadTuning();
    nop_8240E6D0("shot tuning files loaded");
}

/**
 * pongCameraMgr::Terminate @ 0x82165F30 | size: 0x134
 *
 * The view and the cinematics are not deleted.
 */
void pongCameraMgr::Terminate() {
    delete static_cast<camShotMgr*>(g_pCamShotMgr);
    g_pCamShotMgr = nullptr;
    delete m_pCameras[0];
    delete m_pCameras[1];
    delete m_pCMCamera;
    delete[] m_pFrameViewports;
    delete m_pViewport;
}

/** pongCameraMgr::Reset @ 0x82166068 | size: 0xAC */
void pongCameraMgr::Reset() {
    m_focusTarget = 0;
    m_pView->Reset();

    m_pCinematics->m_request = pongCineCamMgr::kNoRequest;
    m_pCinematics->m_state = pongCineCamMgr::kIdle;
    for (pongCamGovernor* pGovernor : m_pCinematics->m_pGovernors) {
        pGovernor->m_query = {0.0f, 0.0f};
    }

    GetActiveCamera()->m_pMatrix = &m_pView->m_pCamera->m_matrix;
    static_cast<camShotMgr*>(g_pCamShotMgr)->StateMachine::Reset();
}

/** pongCameraMgr::Update @ 0x82166118 | size: 0x168 */
void pongCameraMgr::Update() {
    camShotMgr* const pShots = static_cast<camShotMgr*>(g_pCamShotMgr);
    ActiveCamera* const pActive = GetActiveCamera();

    m_pCameras[m_currentCamera]->ApplyToViewport();
    pShots->Update();
    if (m_currentCamera != 0) {
        m_pMatchCamera->SetMatrix(&m_pCameras[m_currentCamera]->m_matrix);
    }
    m_pView->Update();

    lbl_82606419 = 0;
    lbl_82606420 = nullptr;
    m_pCinematics->UpdateState();
    m_pCinematics->UpdateShot();

    g_cameraSideFlag1 = 0;
    g_cameraSideFlag0 = 0;
    if (pShots->HasShotChanged()) {
        const rage::cmReporter* const pHasSides = m_pCMCamera->m_pMachine->m_data.m_pReporters->Find("CameraHasSides");
        pActive->m_cameraHasSides = pHasSides != nullptr && pHasSides->m_value.m_bool;
        PostGameMessage(0x81C, 0x40, 0, nullptr);
    }

    camBaseCS* const pCamera = m_pView->m_pCamera;
    pActive->m_isValid = true;
    pActive->m_pMatrix = &pCamera->m_matrix;
    pCamera->m_pViewport->SetCameraMatrix(&pCamera->m_matrix);
    CaptureFrameViewport();
}

/**
 * pongCameraMgr::CaptureFrameViewport @ 0x82166280 | size: 0x90
 *
 * Copies the view of the current camera to the viewport of the frame being filled.
 */
void pongCameraMgr::CaptureFrameViewport() {
    const cameraViewport* const pSource = m_pView->m_pCamera->m_pViewport;
    cameraViewport* const pFrame = &m_pFrameViewports[g_phFrameIndex];
    pFrame->SetPerspective(pSource->m_fieldOfView, pSource->GetAspectRatio(), pSource->m_nearClip, pSource->m_farClip);
    pFrame->SetCameraMatrix(&pSource->m_camera);
}

/** pongCameraMgr::UseFrameViewport @ 0x82166310 | size: 0x60 */
void pongCameraMgr::UseFrameViewport() const {
    cameraViewport* const pFrame = &m_pFrameViewports[g_phFrameCounter];
    g_pHudOverlay = pFrame;
    if (pFrame != nullptr) {
        pFrame->UpdateScreenMatrix();
        game_2E80(pFrame);
        grcDevice_SetViewport(pFrame->m_window);
    }
}

/** pongCameraMgr::SetCamera @ 0x821665B8 | size: 0xC0 (was CameraMachine_SetActive) */
void pongCameraMgr::SetCamera(Camera camera) {
    m_currentCamera = camera;
    m_pView->CutTo(m_pCameras[camera]);
    m_pCameras[m_currentCamera]->UpdateViewport();
    GetActiveCamera()->m_pMatrix = &m_pView->m_pCamera->m_matrix;
    nop_8240E6D0("camera change: %s", kCameraNames[m_currentCamera]);
}

/** Entry point for the callers that do not have the class. */
extern "C" void pongCameraMgr_6280_g(void* pManager) {
    static_cast<pongCameraMgr*>(pManager)->CaptureFrameViewport();
}

/** The point that the depth of field follows. */
static const float* GetFocusPoint(int32_t target) {
    const CreatureSlots* const pSlots = reinterpret_cast<const CreatureSlots*>(g_pGameData);
    switch (target) {
        case DOF_TRACK_BALL: {
            const uint32_t ball = *reinterpret_cast<const uint32_t*>(static_cast<uintptr_t>(g_gameBallStatePtr));
            return reinterpret_cast<const float*>(static_cast<uintptr_t>(ball) + 0x40);
        }
        case DOF_TRACK_PLAYER_B: return pSlots->m_creatureMatrix[pSlots->m_courtSide[1]] + 12;
        case DOF_TRACK_PLAYER_A: return pSlots->m_creatureMatrix[pSlots->m_courtSide[0]] + 12;
        default:                 return nullptr;
    }
}

/** pongCameraMgr::GetFocusDistance @ 0x82166370 | size: 0x100 */
float pongCameraMgr::GetFocusDistance() const {
    const float* const pPoint = GetFocusPoint(m_focusTarget);
    // The original asks the manager in g_pCameraMgr for its view, not this one.
    const rage::cmVec4& camera = GetCameraManager()->m_pView->m_pCamera->m_matrix.m_aRows[3];
    const float x = camera.x - pPoint[0];
    const float y = camera.y - pPoint[1];
    const float z = camera.z - pPoint[2];
    return std::sqrt(x * x + y * y + z * z);
}

/** pongCameraMgr::ApplyShot @ 0x82166470 | size: 0x148 */
void pongCameraMgr::ApplyShot(const camShot* pShot) {
    m_pMatchCamera->SetShot(pShot);
    GetActiveCamera()->m_unk05 = m_pMatchCamera->m_isCameraPosZ;

    RenderFocusView* const pRender = static_cast<RenderFocusView*>(g_renderContext);
    const bool isAllowed = g_optionNoDof[1] == nullptr;
    const gdCamData* const pCamera = pShot->m_pDefinition->m_pCam;
    if (!(pCamera->m_dofFalloffRange >= 0.0f)) {
        if (isAllowed) {
            pRender->m_isDepthOfFieldOn = false;
        }
        return;
    }
    if (isAllowed) {
        pRender->m_isDepthOfFieldOn = true;
    }
    m_focusTarget = pCamera->m_dofTrackingType;
    pRender->m_focusDistance =
        m_focusTarget != DOF_TRACK_NONE ? GetFocusDistance() : pCamera->m_dofFocalPlaneDistance;
    pRender->m_unk104 = 1000.0f;             // @ 0x8202D16C
    pRender->m_focusFalloff = pCamera->m_dofFalloffRange;
    pRender->m_focusBlurMax = pCamera->m_dofBlurMax;
}

// ── ActiveCamera ────────────────────────────────────────────────────────────

/**
 * ActiveCamera::SelectShot @ 0x821E7BD0 | size: 0xF0
 *
 * Both sets have to be gdShotMultiSet nodes: other sets are left alone.
 */
void ActiveCamera::SelectShot(int32_t position) const {
    const MatchControllersView* const pMatch = reinterpret_cast<const MatchControllersView*>(g_pGameData);
    const bool isTwoPlayer = pMatch->m_controllers[0] == 1 && pMatch->m_controllers[1] == 1;
    const int32_t setIndex = isTwoPlayer ? m_twoPlayerShotSet : m_onePlayerShotSet;
    if (setIndex == -1) return;

    gdShotSet* const pSet = GetShotData()->m_shotSets[setIndex];
    if (pSet == nullptr || !pSet->IsType(gdShotMultiSet::kTypeId)) return;
    pSet->SetCurrent(position);

    // One flag for each frame in flight: the picture does not follow on the last.
    g_pMotionBlur->m_isCutNext[g_phFrameIndex] = true;

    camShotMgr* const pShotMgr = static_cast<camShotMgr*>(g_pCamShotMgr);
    pShotMgr->m_shotSetIndex = setIndex;
    pShotMgr->SetShot(pSet);
}

/** ActiveCamera::SwitchShotSet @ 0x821E7E50 | size: 0xF8 (was game_7E50) */
void ActiveCamera::SwitchShotSet() const {
    const MatchControllersView* const pMatch = reinterpret_cast<const MatchControllersView*>(g_pGameData);
    const bool isTwoPlayer = pMatch->m_controllers[0] == 1 && pMatch->m_controllers[1] == 1;
    const int32_t setIndex = isTwoPlayer ? m_twoPlayerShotSet : m_onePlayerShotSet;
    if (setIndex == -1) return;

    gdShotSet* const pSet = GetShotData()->m_shotSets[setIndex];
    if (pSet == nullptr) return;
    gdShotMultiSet* const pSets = static_cast<gdShotMultiSet*>(gdShotMultiSet_Cast(pSet));
    if (pSets == nullptr) return;
    if (pSets->m_currentSet != 0 && pSets->m_currentSet != 1) return;
    pSets->m_currentSet ^= 1;

    g_pMotionBlur->m_isCutNext[g_phFrameIndex] = true;

    camShotMgr* const pShotMgr = static_cast<camShotMgr*>(g_pCamShotMgr);
    pShotMgr->m_shotSetIndex = setIndex;
    pShotMgr->SetShot(GetShotData()->m_shotSets[setIndex]);
}

// ── camViewCS ───────────────────────────────────────────────────────────────

/** camBaseCS::camBaseCS @ 0x8216D9B8 | size: 0xE8 */
camBaseCS::camBaseCS() : m_matrix{}, m_matrix50{} {
    m_matrix.m_aRows[0].x = m_matrix.m_aRows[1].y = m_matrix.m_aRows[2].z = 1.0f;
    m_matrix50.m_aRows[0].x = m_matrix50.m_aRows[1].y = m_matrix50.m_aRows[2].z = 1.0f;
}

/** camBaseCS::RegisterFields @ 0x8216DBB8 | size: 0xF4 */
void camBaseCS::RegisterFields(void* pParser) {
    RegisterTuningField(pParser, 6, "BlendTime", &m_blendTime, 1, 0);
    RegisterTuningField(pParser, 6, "BlendGoal", &m_blendGoal, 1, 0);
    RegisterTuningField(pParser, 6, "CameraFOV", &m_fieldOfView, 1, 0);
    RegisterTuningField(pParser, 6, "CameraNear", &m_nearClip, 1, 0);
    RegisterTuningField(pParser, 6, "CameraFar", &m_farClip, 1, 0);
    RegisterTuningField(pParser, 1, "IgnoreTimeWarp", &m_isTimeWarpIgnored, 1, 0);
}

/** camBaseCS::PostLoad @ 0x8216DCB0, a jump to UpdateViewport */
void camBaseCS::PostLoad() {
    UpdateViewport();
}

/** camBaseCS::UpdateViewport @ 0x8216DB10 | size: 0x74 */
void camBaseCS::UpdateViewport() {
    if (m_pViewport != nullptr) {
        m_pViewport->SetPerspective(m_fieldOfView, GetDisplayAspectRatio(static_cast<const displaySettings*>(g_pShell)),
                                    m_nearClip, m_farClip);
    }
}

/** camBaseCS::GetDirectory @ 0x8216DB00 */
const char* camBaseCS::GetDirectory() const {
    return "tune/camera";
}

/** camBaseCS::Translate @ 0x8216DB88 | size: 0x2C */
void camBaseCS::Translate(const rage::cmVec4* pOffset) {
    m_matrix.m_aRows[3] = m_matrix.m_aRows[3] + *pOffset;
    m_matrix50.m_aRows[3] = m_matrix50.m_aRows[3] + *pOffset;
}

void camBaseCS::SetView(camViewCS* pView) {
    m_pView = pView;
    if (pView != nullptr) {
        m_pViewport = pView->m_pViewport;
    }
}

void camViewCS::CutTo(camBaseCS* pCamera) {
    if (pCamera != m_pBlendCamera && m_pCamera != m_pBlendCamera) {
        m_transition = kCut;
    }
    m_pCamera = pCamera;
    pCamera->SetView(this);
    m_pTargetCamera = nullptr;
}

/** camViewCS::RegisterFields @ 0x8216CEB0 | size: 0x8C */
void camViewCS::RegisterFields(void* pParser) {
    RegisterTuningField(pParser, 1, "UseGlobalClip", &m_useGlobalClip, 1, 0);
    RegisterTuningField(pParser, 6, "Clip Near", &m_nearClip, 1, 0);
    RegisterTuningField(pParser, 6, "Clip Far", &m_farClip, 1, 0);
}

/** camViewCS::GetFileType @ 0x8216CAE8 | size: 0xC */
const char* camViewCS::GetFileType() const {
    return "camViewCS";
}

/** camViewCS::Reset @ 0x8216CE40 | size: 0x70 */
void camViewCS::Reset() {
    if (m_pBlendCamera != nullptr) {
        m_pBlendCamera->Reset();
    }
    m_pCamera->Reset();
    m_transitionTime = 0.0f;
    m_pTargetCamera = nullptr;
    m_transition = kNone;
}

/** camViewCS::Update @ 0x8216CD30 | size: 0x54 */
void camViewCS::Update() {
    m_pCamera->Update();
    if (m_pCamera != m_pBlendCamera) {
        m_transition = kNone;
    }
}

/** camViewCS::ApplyToViewport @ 0x8216CD88 | size: 0xB4 */
void camViewCS::ApplyToViewport() {
    static_cast<cameraViewport*>(g_pHudOverlay)->SetCameraMatrix(&m_pCamera->m_matrix);

    const float aspectRatio = GetDisplayAspectRatio(static_cast<const displaySettings*>(g_pShell));
    m_pViewport->SetPerspective(m_pCamera->m_fieldOfView, aspectRatio,
                                m_useGlobalClip ? m_nearClip : m_pCamera->m_nearClip,
                                m_useGlobalClip ? m_farClip : m_pCamera->m_farClip);
}

/**
 * camViewCS::SetCamera @ 0x8216CB58 | size: 0x1D4 (was game_CB58)
 *
 * With a blend camera the view moves to the new camera, unless it shows none yet or
 * shows that camera already. During a move the new camera has to wait for the end of
 * it, or the move turns round if it goes back to where it came from.
 */
bool camViewCS::SetCamera(camBaseCS* pCamera, const Callback& callback) {
    m_callback = callback;
    m_transitionTime = 0.8f;
    m_transition = kRequested;

    camBlendCamera* const pBlend = m_pBlendCamera;
    if (pCamera == m_pCamera || pBlend == nullptr) {
        CutTo(pCamera);
        return false;
    }

    if (m_pCamera == pBlend) {
        if (pBlend->m_pNext == pBlend->m_pTo) {
            m_pTargetCamera = pCamera;
        } else if (pBlend->m_pNext == pBlend->m_pFrom) {
            camBaseCS* const pFrom = pBlend->m_pFrom;
            pBlend->m_startGoal = pFrom->m_blendGoal;
            pBlend->m_duration = pBlend->m_pView->m_transitionTime * pBlend->m_progress;
            pBlend->m_progress = 1.0f - pBlend->m_progress;
            pBlend->m_pFrom = pBlend->m_pTo;
            pBlend->m_pTo = pFrom;
            pBlend->m_pNext = nullptr;
            m_pTargetCamera = pCamera;
        } else {
            pBlend->m_pNext = pCamera;
            m_pTargetCamera = pCamera;
        }
        return true;
    }

    pBlend->m_pFrom = m_pCamera;
    pBlend->m_pNext = nullptr;
    pBlend->m_pFrom->SetView(pBlend->m_pView);
    pBlend->m_pTo = pCamera;
    pCamera->SetView(pBlend->m_pView);

    pBlend->m_pView->CutTo(pBlend);
    pBlend->Start();

    m_pTargetCamera = pCamera;
    m_pCamera = m_pBlendCamera;
    return true;
}

/** camBlendCamera::Start @ 0x821750D0 | size: 0x178 */
void camBlendCamera::Start() {
    if (m_pTo == nullptr) {
        m_pView->CutTo(m_pFrom);
        return;
    }
    if (m_pView->m_transition == camViewCS::kCut || m_pView->m_transitionTime == 0.0f) {
        m_pView->CutTo(m_pTo);
        return;
    }
    m_progress = 0.0f;
    m_startGoal = m_pFrom->m_blendGoal;
    m_duration = m_pView->m_transitionTime;
    m_pTo->Reset();
    m_pTo->Update();
    m_matrix = m_pFrom->m_matrix;
}

// ── camShotMgr ──────────────────────────────────────────────────────────────

const char* camShot::GetShotName() const {
    return m_pDefinition->m_pName;
}

/** camShotMgr::Update @ 0x82165458 | size: 0xC */
void camShotMgr::Update() {
    m_lastState = m_currentState;
    StateMachine::Update();
}

/** camShotMgr::CreateStates @ 0x82165468 | size: 0xF0 */
void camShotMgr::CreateStates(void* /*argument*/) {
    m_stateCount = GetShotData()->m_shots.m_count + 1;
    m_pStates = new State*[m_stateCount];
    for (int i = 0; i < m_stateCount; ++i) {
        m_pStates[i] = new camShot;
    }
}

/** camShotMgr::DestroyStates @ 0x82165558 | size: 0x80 */
void camShotMgr::DestroyStates() {
    for (int i = 0; i < m_stateCount; ++i) {
        delete m_pStates[i];
    }
    delete[] m_pStates;
}

/** camShotMgr::onReset @ 0x821655D8 | size: 0x14 */
void camShotMgr::onReset() {
    m_lastState = kNoState;
    m_shotIndex = -1;
    m_shotSetIndex = -1;
}

/** camShotMgr::onIsStateChangeOK @ 0x821655F0 | size: 0x18 */
bool camShotMgr::onIsStateChangeOK(int state) {
    return state != 0;
}

/** camShotMgr::OnTransition @ 0x82165608 | size: 0x98 */
void camShotMgr::OnTransition() {
    const camShot* const pShot = static_cast<const camShot*>(m_pStates[m_shotIndex + 1]);
    GetCameraManager()->ApplyShot(pShot);
    if (g_optionCamPrintDebug[1] != nullptr) {
        nop_8240E6D0("shot change: %s", pShot->m_pDefinition->m_pName);
    }
}

/** camShotMgr::LoadTuning @ 0x821656A0 | size: 0xC8 */
void camShotMgr::LoadTuning() {
    for (int i = 1; i < m_stateCount; ++i) {
        camShot* const pShot = static_cast<camShot*>(m_pStates[i]);
        pShot->m_pDefinition = GetShotData()->m_shots[i - 1];

        const char* const pFileName = pShot->m_pDefinition->m_pCam->m_pTuningFileName;
        if (pFileName != nullptr && *pFileName != '\0') {
            fiAssetManager_PushFolder(&g_assetManager, "$/tune/camera");
            pShot->m_pTuning = GetCameraManager()->m_pCMCamera->m_pTuning->LoadDiff(pFileName);
            --g_assetManager.m_folderDepth;
        }
    }
}

/** camShotMgr::SetShot @ 0x82165768 | size: 0x8C */
void camShotMgr::SetShot(const gdShotSet* pSet) {
    const int shot = pSet->GetCurrentShotIndex();
    if (shot == -1) {
        nop_8240E6D0("shot not found in set: %s", pSet->GetCurrentShotName());
        return;
    }
    m_shotIndex = shot;
    SetNextState(shot + 1);
}
