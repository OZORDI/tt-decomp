/**
 * pong_cm_camera.cpp — the camera machine of the game
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "pong_cm_camera.hpp"

#include <cstdarg>
#include <cstdio>

#include "cm_cam_actions.hpp"
#include "cm_cam_machine_bank.hpp"
#include "cm_cam_parameters.hpp"
#include "rage/fiAsciiTokenizer.hpp"
#include "rage/fiAssetManager.hpp"
#include "rage/misc/rage_cm_animation.hpp"
#include "rage/misc/rage_cm_compiled_bank.hpp"
#include "rage/sys_param.hpp"

using namespace rage;

extern "C" void nop_8240E6D0(const char* pFormat, ...);  // debug text, compiled out

sysParam PARAM_cammach("cammach");                       // @ 0x825CB9B4  file with the camera machines

namespace {

constexpr const char* kRootName = "cameraroot";
constexpr int kChosenDiffCount = 6;                      // what the game may put into cmDiffTuningSet::m_chosenDiffs

/** Prints a message about a machine file. @ 0x8217F1A8 | size: 0x5C */
void PrintMessage(const char* pFormat, ...) {
    char text[0x110];
    va_list arguments;
    va_start(arguments, pFormat);
    std::vsnprintf(text, sizeof(text), pFormat, arguments);
    va_end(arguments);
    nop_8240E6D0(text);
}

}  // namespace

/** pongCMCamera::~pongCMCamera @ 0x8216DD58 | size: 0x230 */
pongCMCamera::~pongCMCamera() {
    delete m_pMachine->m_data.m_pTuning;
    delete m_pMachine->m_pParameters;
    delete m_pMachine->m_pOperators;
    delete m_pMachine->m_pConstants;
    delete m_pMachine->m_data.m_pProbes;
    delete m_pMachine->m_data.m_pCachedOperators;
    delete m_pMachine->m_data.m_pReporters;
    delete m_pMachine->m_pActions;
    delete m_pMachine->m_pMachines;
    delete m_pMachine->m_pPlant;
    delete m_pMachine;
}

/** pongCMCamera::Init @ 0x8216DF88 | size: 0x650 */
void pongCMCamera::Init() {
    m_pFolder = "$/tune/camera";

    m_pMachine = new cmMachineRunner("PongCamera", cmSampleCamMotorPlant::kAllSlots);
    m_pParameters = cmCreateCamParameters();
    m_pMachine->SetParameters(m_pParameters);

    auto* const pTuning = new cmDiffTuningSet;
    fiAssetManager_PushFolder(&g_assetManager, m_pFolder);
    pTuning->Init("pongcamera_tunables", "pongcamera");
    --g_assetManager.m_folderDepth;
    m_pTuning = pTuning;
    m_pMachine->m_data.m_pTuning = pTuning;
    for (int i = 0; i < kChosenDiffCount; i++) {
        m_pTuning->m_chosenDiffs.Add(nullptr);
    }

    m_pOperators = new cmOperatorSet;
    m_pMachine->m_pOperators = m_pOperators;
    cmRegisterAnimationOperators(m_pOperators);
    m_pOperators->FinishRegistration();

    m_pConstants = new cmConstValueSet;
    m_pMachine->m_pConstants = m_pConstants;
    m_pProbes = new atArray<cmProbe>;
    m_pMachine->m_data.m_pProbes = m_pProbes;
    m_pMachine->m_data.m_pReporters = new cmReporterTable;
    m_pCachedOperators = new cmCachedOperatorList;
    m_pMachine->m_data.m_pCachedOperators = m_pCachedOperators;

    m_pPlant = new cmSampleCamMotorPlant(m_pParameters->GetValue(CAM_PARAM_DESIRED_CAMERA_POS));
    m_pPlant->Init();
    m_pMachine->SetPlant(m_pPlant);

    m_pActions = new cmActionFactory;
    m_pActions->vfn_2();
    cmSampleCamActions::RegisterAll(m_pActions);
    m_pActions->FinishRegistration();
    m_pMachine->m_pActions = m_pActions;

    LoadMachines(PARAM_cammach.IsSet() ? PARAM_cammach.GetValue() : "pongcam", 0);
    m_pMachine->m_pMachines = m_pMachines;
    m_pMachine->m_pRoot = m_pMachines->FindBlock(kRootName);
    if (m_pMachine->m_pRoot == nullptr) {
        m_pMachine->m_pRoot = m_pMachines->FindMachine(kRootName);
    }
}

/** pongCMCamera::LoadMachines @ 0x8216E760 | size: 0x208 */
void pongCMCamera::LoadMachines(const char* pFileName, int /*unused*/) {
    auto* const pMachines = new cmCompiledMachineBank;
    pMachines->Begin(m_pMachine);

    bool isLoaded = false;
    fiAssetManager_PushFolder(&g_assetManager, m_pFolder);
    fiStreamBuf* const pStream = fiStreamBuf_OpenAll(&g_assetManager, pFileName, "ccm", 0, true);
    if (pStream != nullptr) {
        fiAsciiTokenizer tokenizer;
        tokenizer.Start(pFileName, pStream);
        isLoaded = pMachines->Load(tokenizer, "pongcam.1");
        fiStreamBuf_Close(pStream);
    } else {
        PrintMessage("Can't find cammach file %s.ccm", pFileName);
    }
    --g_assetManager.m_folderDepth;

    if (isLoaded) {
        m_pMachines = pMachines;
        return;
    }
    delete pMachines;
    m_pMachines = new cmSampleCamMachineBank;
    m_pMachines->Begin(m_pMachine);
}

/** pongCMCamera::Start @ 0x8216E5D8 | size: 0xE4 */
void pongCMCamera::Start() {
    constexpr float kDistance = 1.0f;
    constexpr float kEdge = 0.785f;
    m_pMachine->Start();
    m_pMachine->m_pValues->GetValue(CAM_SLOT_FOCUS_DISTANCE)->m_float = kDistance;
    m_pMachine->m_pValues->GetValue(CAM_SLOT_FOCUS_EDGE)->m_float = kEdge;
    m_pMachine->m_pPlant->m_pValues->GetValue(CAM_SLOT_FOCUS_DISTANCE)->m_float = kDistance;
    m_pMachine->m_pPlant->m_pValues->GetValue(CAM_SLOT_FOCUS_EDGE)->m_float = kEdge;
}

// ── What the machine reports ────────────────────────────────────────────────

static bool IsMachineFlagSet(const pongCMCamera* pCamera, const char* pName) {
    const cmReporter* const pReporter = pCamera->m_pMachine->m_data.m_pReporters->Find(pName);
    return pReporter != nullptr && pReporter->m_value.m_bool;
}

/** pongCMCamera::HasFinish @ 0x8216E6C0 | size: 0x50 (was pongCSActionCamAnim_E6C0) */
bool pongCMCamera::HasFinish() const {
    return IsMachineFlagSet(this, "CameraHasFinish");
}

/** pongCMCamera::IsFinished @ 0x8216E710 | size: 0x50 (was pongCSActionCamAnim_E710) */
bool pongCMCamera::IsFinished() const {
    return IsMachineFlagSet(this, "CameraIsFinished");
}
