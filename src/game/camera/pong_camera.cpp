/**
 * pong_camera.cpp — The camera manager, its view and the manager of camera shots
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "pong_camera.hpp"

#include <cstdint>

using pongnet::State;
using pongnet::StateMachine;

// The camera that the rest of the game sees.
struct ActiveCamera {
    const rage::cmMatrix34* m_pMatrix;       // +0x00
    bool                    m_isValid;       // +0x04
    bool                    m_unk05;         // +0x05
    bool                    m_cameraHasSides;  // +0x06
};

// The list of camera shots of the loaded data.
struct CameraShotList {
    uint8_t  m_unk00[0x28];
    uint16_t m_shotCount;                    // +0x28
};

extern "C" {
// Registers a field for the XML reader. @ 0x82177B60
void RegisterTuningField(void* pParser, int type, const char* pName, void* pField, int unk1, int unk0);
extern "C" void nop_8240E6D0(const char* pFormat, ...);  // debug text, compiled out
extern uint32_t g_phFrameIndex;              // @ 0x826065DC  the frame that is being filled
}

void PostGameMessage(uint32_t messageId, uint32_t flags, uint32_t param1, uint32_t param2);  // @ 0x8225E6E0

// Not decompiled.
void pongCameraMgr_22F8_wrh(camBaseCS* pMatchCamera, const rage::cmMatrix34* pMatrix);  // @ 0x821722F8
void game_7180(pongCineCamMgr* pCinematics);                                          // @ 0x82167180
void pongCameraMgr_7558(pongCineCamMgr* pCinematics);                                 // @ 0x82167558
void camShotMgr_6470_h(pongCameraMgr* pManager, const camShot* pShot);                  // @ 0x82166470

// These globals have names from other files. What they hold is given here.
extern void* g_pCameraMgr;                   // @ 0x8260641C  pongCameraMgr*
extern void* g_pCamShotMgr;                  // @ 0x8271A318  camShotMgr*
extern void* g_pMatchConfig;                 // @ 0x8271A32C  ActiveCamera*
extern void* g_pShell;                       // @ 0x825EAB30  its displaySettings part
extern void* g_pHudOverlay;                  // @ 0x825EBAA0  cameraViewport* that is being drawn
extern void* g_pShotDataMgr;                 // @ 0x8271A314  CameraShotList*
extern uint8_t  g_cameraSideFlag0;           // @ 0x826064CD
extern uint8_t  g_cameraSideFlag1;           // @ 0x826064CE
extern uint8_t  lbl_82606419;                // @ 0x82606419  set when a transition follows a finished shot
extern uint32_t lbl_82606420;                // @ 0x82606420  the last animation a transition started, 4 characters

static pongCameraMgr* GetCameraManager() {
    return static_cast<pongCameraMgr*>(g_pCameraMgr);
}

static ActiveCamera* GetActiveCamera() {
    return static_cast<ActiveCamera*>(g_pMatchConfig);
}

// ── Tuning values ───────────────────────────────────────────────────────────

static const void* FindTuningValue(const char* pName) {
    cameraTuningTable* pTable = GetCameraManager()->m_pCMCamera->m_pMachine->m_pTuning;
    return pTable->GetValue(pTable->Find(pName));
}

/** pongCameraMgr_GetTuningFloat @ 0x821734D0 (was pongCameraMgr_34D0_2hr) | size: 0x78 */
float pongCameraMgr_GetTuningFloat(const char* pName) {
    return *static_cast<const float*>(FindTuningValue(pName));
}

/** pongCameraMgr_GetTuningInt @ 0x82173548 (was pongCameraMgr_3548_2hr) | size: 0x78 */
uint32_t pongCameraMgr_GetTuningInt(const char* pName) {
    return *static_cast<const uint32_t*>(FindTuningValue(pName));
}

/** pongCameraMgr_GetTuningBool @ 0x821735C0 (was pongCameraMgr_35C0_2h) | size: 0x78 */
uint8_t pongCameraMgr_GetTuningBool(const char* pName) {
    return *static_cast<const uint8_t*>(FindTuningValue(pName));
}

/** pongCameraMgr_GetTuningVector @ 0x82173638 (was pongCameraMgr_3638_2h) | size: 0x8C */
rage::cmVec4 pongCameraMgr_GetTuningVector(const char* pName) {
    return *static_cast<const rage::cmVec4*>(FindTuningValue(pName));
}

/** cameraShake::LoadTuning @ 0x8216D0C0 | size: 0x128 (was pongCameraMgr_D0C0) */
void cameraShake::LoadTuning() {
    m_stompTime = pongCameraMgr_GetTuningFloat("SH_StompTime");
    m_magnitude = pongCameraMgr_GetTuningFloat("SH_Magnitude");
    m_rotationAmplitude = pongCameraMgr_GetTuningVector("SH_RotAmp");
    m_rotationFrequency = pongCameraMgr_GetTuningVector("SH_RotFreq");
    m_rotationRandom = pongCameraMgr_GetTuningVector("SH_RotRandom");
    m_translationAmplitude = pongCameraMgr_GetTuningVector("SH_TranAmp");
    m_translationFrequency = pongCameraMgr_GetTuningVector("SH_TranFreq");
    m_translationRandom = pongCameraMgr_GetTuningVector("SH_TranRandom");
    m_isEnabled = pongCameraMgr_GetTuningBool("SH_Enable") != 0;
    m_isContinuous = pongCameraMgr_GetTuningBool("SH_Continuous") != 0;
}

/** The time at +0x08 is negative and counts up through the durations. */
struct DelayedCameraSteps {
    static constexpr int kStepCount = 18;
    uint8_t m_unk00[8];
    float   m_time;                          // +0x08
    uint8_t m_unk0C[0x30];
    float   m_durations[kStepCount];         // +0x3C
    float   m_unk84[kStepCount];             // +0x84
};

/**
 * pongCameraMgr_3430_2h @ 0x82173430 | size: 0xA0
 *
 * Takes one step out: the part of it that has already passed no longer counts in the
 * time. Called by 0x82172F00, on an object that is not a pongCameraMgr.
 */
void pongCameraMgr_3430_2h(void* pObject, int step) {
    DelayedCameraSteps* const pSteps = static_cast<DelayedCameraSteps*>(pObject);
    float elapsed = -pSteps->m_time;

    float end = 0.0f;
    for (int i = 0; i <= step; ++i) {
        const float start = end;
        end = start + pSteps->m_durations[i];
        if (end >= elapsed) {
            break;
        }
        if (i == step) {
            elapsed -= end <= elapsed ? end - start : elapsed - start;
        }
    }
    pSteps->m_time = -elapsed;
    pSteps->m_durations[step] = 0.0f;
    pSteps->m_unk84[step] = 0.0f;
}

// ── pongCameraMgr ───────────────────────────────────────────────────────────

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
    m_unk38 = 0;
    m_pView->Reset();

    m_pCinematics->m_unk04 = 0;
    m_pCinematics->m_unk08 = 0;
    for (pongCamGovernor* pGovernor : m_pCinematics->m_pGovernors) {
        pGovernor->m_time = 0.0f;
        pGovernor->m_window = 0.0f;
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
        pongCameraMgr_22F8_wrh(m_pCameras[0], &m_pCameras[m_currentCamera]->m_matrix);
    }
    m_pView->Update();

    lbl_82606419 = 0;
    lbl_82606420 = 0;
    game_7180(m_pCinematics);
    pongCameraMgr_7558(m_pCinematics);

    g_cameraSideFlag1 = 0;
    g_cameraSideFlag0 = 0;
    if (pShots->HasShotChanged()) {
        const cmCamTunable* pHasSides =
            cmCamTunables_Find(m_pCMCamera->m_pMachine->m_pTunables, "CameraHasSides");
        pActive->m_cameraHasSides = pHasSides != nullptr && pHasSides->m_isSet;
        PostGameMessage(0x81C, 0x40, 0, 0);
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

/** Entry point for the callers that do not have the class. */
extern "C" void pongCameraMgr_6280_g(void* pManager) {
    static_cast<pongCameraMgr*>(pManager)->CaptureFrameViewport();
}

// ── pongCineCamMgr and what it owns ─────────────────────────────────────────

/** pongCameraState::~pongCameraState @ 0x82167770 | size: 0x78 */
pongCameraState::~pongCameraState() {
    delete m_pShuffle;
}

/** pongCamGovernor::~pongCamGovernor @ 0x821688E0 | size: 0x10C */
pongCamGovernor::~pongCamGovernor() {
    for (int i = 0; i < m_stateCount; ++i) {
        delete m_ppStates[i];
    }
    delete[] m_ppStates;
}

/** pongCineCamMgr::pongCineCamMgr @ 0x82166EA0 | size: 0x134 */
pongCineCamMgr::pongCineCamMgr() {
    for (pongCamGovernor*& pGovernor : m_pGovernors) {
        pGovernor = new pongCamGovernor;
    }
}

/** pongCineCamMgr::~pongCineCamMgr @ 0x82167028 | size: 0x88 */
pongCineCamMgr::~pongCineCamMgr() {
    delete m_pGovernors[0];
    delete m_pGovernors[1];
}

// ── camViewCS ───────────────────────────────────────────────────────────────

/** camBaseCS::camBaseCS @ 0x8216D9B8 | size: 0xE8 */
camBaseCS::camBaseCS() : m_matrix{}, m_matrix50{} {
    m_matrix.m_aRows[0].x = m_matrix.m_aRows[1].y = m_matrix.m_aRows[2].z = 1.0f;
    m_matrix50.m_aRows[0].x = m_matrix50.m_aRows[1].y = m_matrix50.m_aRows[2].z = 1.0f;
}

void camBaseCS::SetView(camViewCS* pView) {
    m_pView = pView;
    if (pView != nullptr) {
        m_pViewport = pView->m_pViewport;
    }
}

/** camViewCS::RegisterFields @ 0x8216CEB0 | size: 0x8C */
void camViewCS::RegisterFields(void* pParser) {
    RegisterTuningField(pParser, 1, "UseGlobalClip", &m_useGlobalClip, 1, 0);
    RegisterTuningField(pParser, 6, "Clip Near", &m_nearClip, 1, 0);
    RegisterTuningField(pParser, 6, "Clip Far", &m_farClip, 1, 0);
}

/** camViewCS::GetDirectory @ 0x82177830 | size: 0xC */
const char* camViewCS::GetDirectory() const {
    return "tune";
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
        if (pCamera != pBlend && m_pCamera != pBlend) {
            m_transition = kCut;
        }
        m_pCamera = pCamera;
        pCamera->SetView(this);
        m_pTargetCamera = nullptr;
        return false;
    }

    if (m_pCamera == pBlend) {
        if (pBlend->m_pNext == pBlend->m_pTo) {
            m_pTargetCamera = pCamera;
        } else if (pBlend->m_pNext == pBlend->m_pFrom) {
            camBaseCS* const pFrom = pBlend->m_pFrom;
            pBlend->m_unkD0 = pFrom->m_blendGoal;
            pBlend->m_unkD4 = pBlend->m_pView->m_transitionTime * pBlend->m_progress;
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

    camViewCS* const pView = pBlend->m_pView;
    if (pBlend != pView->m_pBlendCamera && pView->m_pCamera != pView->m_pBlendCamera) {
        pView->m_transition = kCut;
    }
    pView->m_pCamera = pBlend;
    pBlend->SetView(pView);
    pView->m_pTargetCamera = nullptr;
    pBlend->Start();

    m_pTargetCamera = pCamera;
    m_pCamera = m_pBlendCamera;
    return true;
}

// ── camShotMgr ──────────────────────────────────────────────────────────────

/** camShotMgr::Update @ 0x82165458 | size: 0xC */
void camShotMgr::Update() {
    m_lastState = m_currentState;
    StateMachine::Update();
}

/** camShotMgr::CreateStates @ 0x82165468 | size: 0xF0 */
void camShotMgr::CreateStates() {
    m_stateCount = static_cast<const CameraShotList*>(g_pShotDataMgr)->m_shotCount + 1;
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
    m_unk1C = -1;
}

/** camShotMgr::onIsStateChangeOK @ 0x821655F0 | size: 0x18 */
bool camShotMgr::onIsStateChangeOK(int state) {
    return state != 0;
}

/** camShotMgr::OnTransition @ 0x82165608 | size: 0x98 */
void camShotMgr::OnTransition() {
    camShotMgr_6470_h(GetCameraManager(), static_cast<const camShot*>(m_pStates[m_shotIndex + 1]));
}

/** camShotMgr::SetShot @ 0x82165768 | size: 0x8C */
void camShotMgr::SetShot(cameraShotSet* pSet) {
    const int shot = pSet->GetShotIndex();
    if (shot == -1) {
        nop_8240E6D0("shot not found in set: %s", pSet->GetName());
        return;
    }
    m_shotIndex = shot;
    SetNextState(shot + 1);
}
