/**
 * pong_camera_graph.cpp — what chooses the shots of replays and of cinematics during play
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "match_camera.hpp"
#include "pong_camera_graph.hpp"

#include <cstdio>
#include <cstring>

#include "game/data/gd_clip_data.hpp"
#include "game/data/gd_shot_data.hpp"
#include "gd_pattern_set.hpp"
#include "pong_camera.hpp"
#include "replay_data.hpp"

extern "C" {
void nop_8240E6D0(const char* pFormat, ...);  // debug text, compiled out
void* xmlNodeStruct_GetChild(void* registry, uint32_t key);  // @ 0x821DC2A0  the level with this number
extern int32_t g_cameraState;            // @ 0x825C5EB8  the picked node of the state that is looked at
extern uint8_t g_cameraResetFlag;        // @ 0x8260641A  the envelope of the graph uses default values
extern int32_t g_cameraOnceTimerState;   // @ 0x826064C0
extern int32_t g_cameraHitCount;         // @ 0x826064C4
extern float g_cameraTransitionTime;     // @ 0x826064BC
extern float g_cameraBallSpeedScale;     // @ 0x826064C8
extern uint32_t g_cameraShotMasks;       // @ 0x826064D0
extern float g_cameraBallPosPrev[4];     // @ 0x82619AD0
extern float g_cameraBallPos[4];         // @ 0x82619AE0
extern uint8_t g_poiInFrustumPPBB;       // @ 0x825EDD3E
extern uint8_t g_poiInFrustumPPB;        // @ 0x825EDD3F
extern uint8_t g_poiInFrustumPPBA;       // @ 0x825EE294
extern uint32_t g_phFrameIndex;          // @ 0x826065DC
extern uint32_t g_grcDevicePtr;          // @ 0x8260637C  guest address
extern int32_t lbl_825C9A2C;             // @ 0x825C9A2C  network mode, -1 without a network
}

extern void* g_pReplayMgr;               // @ 0x8271A2EC  replayData
extern void* g_pCameraMgr;               // @ 0x8260641C  pongCameraMgr
extern void* g_pCamShotMgr;              // @ 0x8271A318  camShotMgr
extern void* g_pShotDataMgr;             // @ 0x8271A314  gdShotDataMgr
extern void* g_pLogicalClipDataMgr;      // @ 0x8271A380  gdLogicalClipDataMgr
extern void* g_pLevelDataManager;        // @ 0x8271A310  gdLevelDataManager
extern void* g_pGameData;                // @ 0x825EAB28
extern void* g_pShell;                   // @ 0x825EAB30  its displaySettings part
extern void* lbl_8260639C;               // @ 0x8260639C  network coordinator
extern float lbl_825CAEB8[];             // @ 0x825CAEB8  frame clock; [2] is the step, [5] the time
extern const char* g_optionNoReplayTimeWarp[4];  // @ 0x825CA9B4  "noreplaytimewarp"
extern uint8_t lbl_82606419;             // @ 0x82606419  set once the shot that is over has been left
extern const char* lbl_82606420;         // @ 0x82606420  the condition that was just used, or null

// Not decompiled.
void pongPlayer_5DF0_g(void* pNetworkCoordinator);  // @ 0x82105DF0

namespace {

constexpr float kMinTimeStep = 0.001f;
constexpr float kReplaySpeedFactor = 0.8f;
constexpr float kDegreesToRadians = 0.017453292f;
constexpr replaySpeedEnvelope kDefaultEnvelope = {0.5f, 0.0f, 20.0f, 1.0f, 1.0f, 2.0f, 1.0f};

/** One flag for each frame in flight, at +0x93 of the graphics device: the picture does not follow on the last. */
constexpr int kIsCutOffset = 0x93;

replayData* GetReplay() {
    return static_cast<replayData*>(g_pReplayMgr);
}

pongCameraMgr* GetCameraManager() {
    return static_cast<pongCameraMgr*>(g_pCameraMgr);
}

const gdLogicalClipDataMgr* GetClipData() {
    return static_cast<const gdLogicalClipDataMgr*>(g_pLogicalClipDataMgr);
}

void ResetTransitionGlobals() {
    g_cameraOnceTimerState = 0;
    g_cameraHitCount       = 0;
    g_cameraTransitionTime = GetReplay()->m_time;
    g_cameraShotMasks      = 0;
}

gdPatternSet* FindPattern(const char* pName) {
    gdPatternSet* const pPattern = GetReplay()->m_pPatterns->Find(pName);
    if (pPattern == nullptr) {
        nop_8240E6D0("replay patternset '%s' does not exist.\n", pName);
    }
    return pPattern;
}

/** The pattern with the values that the way out gives. */
gdPatternSet* FindPattern(const char* pName, const gdCameraDest& dest) {
    gdPatternSet* const pPattern = FindPattern(pName);
    pPattern->m_offset = dest.m_conditionTimeBias;
    pPattern->m_param = dest.m_conditionParamU;
    pPattern->m_tolerance = dest.m_conditionParamV;
    return pPattern;
}

/** Whether a node may be shown in the level of the match. @ 0x821678A0 | size: 0xAC */
bool IsAllowedNow(const gdCameraInst* pNode) {
    const uint32_t level = *reinterpret_cast<const uint32_t*>(static_cast<const char*>(g_pGameData) + 0x28);
    const bool isUnlockable = static_cast<const uint8_t*>(xmlNodeStruct_GetChild(g_pLevelDataManager, level))[0x20] != 0;

    const int32_t playType =
        pNode->m_isShot ? pNode->m_pShot->m_pCam->m_unlockablePlayType : pNode->m_pDef->m_unlockablePlayType;
    switch (playType) {
        case UL_PLAY_ALWAYS:           return true;
        case UL_PLAY_UNLOCKABLE_LEVEL: return isUnlockable;
        case UL_PLAY_STANDARD_LEVEL:   return !isUnlockable;
        default:                       return false;
    }
}

/**
 * PickNode @ 0x82167CE0 | size: 0x10C
 *
 * If the graph, or the first one below it that says so, picks one of its nodes: draws the next number of its
 * random order, and moves on from nodes that are not allowed now. The number is that of a way out of its first node.
 */
void PickNode(const pongCamGovernor* pGovernor, const gdCameraDef* pDef) {
    while (pDef->m_pickOneOf <= 0) {
        const gdCameraInst* const pFirst = pDef->m_insts[0];
        if (pFirst->m_isShot) return;
        pDef = pFirst->m_pDef;
    }

    pongCameraState* const pState = pGovernor->m_ppStates[pDef->m_index];
    int32_t picked = pState->m_pRandomizer->m_order.Next();
    const xmlArray<gdCameraDest*>& dests = pDef->m_insts[0]->m_dests;
    if (!IsAllowedNow(dests[picked]->m_pTarget)) {
        const int choices = pDef->m_insts.m_count - 1;
        for (int tries = 0; tries < choices - 1; ++tries) {
            picked = (picked + 1) % choices;
            if (IsAllowedNow(dests[picked]->m_pTarget)) break;
        }
    }
    pState->m_pickedNode = picked;
}

/** The first camera that a way out leads to, or null. */
const gdCamData* GetTargetCamera(const gdCameraDest& dest, const pongCamGovernor* pGovernor) {
    const gdCameraInst* const pTarget = dest.m_pTarget;
    if (pTarget->m_isShot) return GetReplayCamera(pTarget);

    const gdCameraDef* const pDef = pTarget->m_pDef;
    if (pDef->m_insts.m_count == 0) return nullptr;

    // The node "Cam0" of a graph has no picture of its own.
    const gdCameraInst* const pFirst = pDef->m_insts[0];
    if (std::strcmp("Cam0", pFirst->m_pName) == 0 && pFirst->m_dests.m_count != 0) {
        const int way = pDef->m_pickOneOf > 0 ? pGovernor->m_ppStates[pDef->m_index]->m_pickedNode : 0;
        return GetReplayCamera(pFirst->m_dests[way]->m_pTarget);
    }
    return pFirst->m_isShot ? GetReplayCamera(pFirst) : nullptr;
}

/**
 * CheckView @ 0x82167A00 | size: 0x218
 *
 * For patterns about who enters or leaves the picture: finds out who is in it. For the first kind that is the
 * picture of the camera the way out leads to, for the second kind the present one.
 */
void CheckView(const gdPatternSet* pPattern, const gdCameraDest& dest, const pongCamGovernor* pGovernor) {
    g_poiInFrustumPPBA = 0;
    g_poiInFrustumPPBB = 0;
    g_poiInFrustumPPB = 0;

    CMtoCSAdapter* const pMatchCamera = GetCameraManager()->m_pMatchCamera;
    if (pPattern->m_viewEvent == gdPatternSet::kEnteringView) {
        if (const gdCamData* const pCamera = GetTargetCamera(dest, pGovernor)) {
            pMatchCamera->CheckViewOfAnimation(pCamera);
        }
    } else if (pPattern->m_viewEvent == gdPatternSet::kExitingView) {
        const float aspectRatio = GetDisplayAspectRatio(static_cast<const displaySettings*>(g_pShell));
        pMatchCamera->CheckView(pMatchCamera->m_fieldOfView * kDegreesToRadians, aspectRatio, pMatchCamera->m_matrix);
    }
}

/** Whether the shot has an end and is there, and has not been left in this frame. */
bool CanLeaveFinishedShot() {
    const pongCMCamera* const pCamera = GetCameraManager()->m_pCMCamera;
    return lbl_82606419 == 0 && pCamera != nullptr && pCamera->HasFinish() && pCamera->IsFinished();
}

void DoAction(const gdCameraDest& dest) {
    if (dest.m_pAction != nullptr && std::strcmp("Trim", dest.m_pAction) == 0) {
        GetReplay()->m_isTrimRequested = true;
    }
}

}  // namespace

/** GetReplayCamera @ 0x82167950 | size: 0xB0 */
const gdCamData* GetReplayCamera(const gdCameraInst* pNode) {
    if (!pNode->m_isShot) return nullptr;

    const gdShotDataMgr* const pShots = static_cast<const gdShotDataMgr*>(g_pShotDataMgr);
    const int32_t setIndex = pShots->FindShotSet("Replay");
    if (setIndex == 0) return nullptr;  // as in the original; a set that is missing gives -1

    const gdShotSet* const pSet = pShots->m_shotSets[setIndex];
    const int32_t position = pSet->FindPosition(pNode->m_pDefinitionName);
    if (position < 0) {
        // The name is not passed in the original; that is so for several of these messages.
        nop_8240E6D0("clips.xml refers to shot '%s' missing in shots.xml\n", pNode->m_pDefinitionName);
        return nullptr;
    }
    return pSet->GetShot(position)->m_pCam;
}

// ── pongCameraState ─────────────────────────────────────────────────────────

pongCameraState::pongCameraState(gdCameraDef* pDef) : m_pDef(pDef) {
    if (pDef->m_pickOneOf > 0) {
        m_pRandomizer = new pongRandomizer(pDef->m_pickOneOf);
    }
}

/** pongCameraState::~pongCameraState @ 0x82167770 | size: 0x78 */
pongCameraState::~pongCameraState() {
    delete m_pRandomizer;
}

const gdCameraInst* pongCameraState::GetCurrentNode() const {
    return m_pDef->m_insts[m_currentNode];
}

/** pongCameraState::IsAtFinalShot @ 0x821677E8 | size: 0xB8 */
bool pongCameraState::IsAtFinalShot(const pongCamGovernor* pGovernor) const {
    const gdCameraInst* pNode = GetCurrentNode();
    while (pNode->IsOneshot() && pNode->m_dests.m_count == 0) {
        if (pNode->m_isShot) return true;
        pNode = pGovernor->GetLinkedState(pNode)->GetCurrentNode();
    }
    return false;
}

/** pongCameraState::SetCurrentNode @ 0x82167DF0 | size: 0xB4 */
void pongCameraState::SetCurrentNode(pongCamGovernor* pGovernor, int32_t node) {
    m_currentNode = node;
    const gdCameraInst* const pNode = GetCurrentNode();
    if (!pNode->m_isShot) {
        pGovernor->GetLinkedState(pNode)->SetCurrentNode(pGovernor, 0);
    }

    // The graphs that can come next choose their nodes now.
    for (int i = 0; i < pNode->m_dests.m_count; ++i) {
        const gdCameraInst* const pTarget = pNode->m_dests[i]->m_pTarget;
        if (!pTarget->m_isShot) {
            PickNode(pGovernor, pTarget->m_pDef);
        }
    }
}

/** pongCameraState::TakeTransition @ 0x82167C18 | size: 0xC4 */
void pongCameraState::TakeTransition(const gdCameraInst* pTarget, pongCamGovernor* pGovernor, bool isFirst) {
    ResetTransitionGlobals();
    SetCurrentNode(pGovernor, pTarget->m_index);

    if (isFirst) {
        FollowTransitions(pGovernor, false);
    } else if (!pTarget->m_isShot) {
        pGovernor->GetLinkedState(pTarget)->FollowTransitions(pGovernor, true);
    }
}

/** pongCameraState::FollowTransitions @ 0x82167EA8 | size: 0x744 */
bool pongCameraState::FollowTransitions(pongCamGovernor* pGovernor, bool isFirst) {
    const gdCameraInst* const pNode = GetCurrentNode();
    g_cameraState = m_pickedNode;

    for (int i = 0; i < pNode->m_dests.m_count; ++i) {
        const gdCameraDest& dest = *pNode->m_dests[i];

        if (dest.m_pCondition == nullptr) {
            // This way out is for the end of the shot.
            const bool isOver = pNode->IsOneshot() &&
                                (pNode->m_isShot || pGovernor->GetLinkedState(pNode)->IsAtFinalShot(pGovernor)) &&
                                CanLeaveFinishedShot();
            if (isOver) {
                lbl_82606419 = 1;
                DoAction(dest);
                lbl_82606420 = nullptr;
                TakeTransition(dest.m_pTarget, pGovernor, isFirst);
                return true;
            }
            continue;
        }

        char conditions[256];
        std::snprintf(conditions, sizeof(conditions), "%s", dest.m_pCondition);
        if (dest.m_pAndCondition != nullptr) std::strcat(conditions, dest.m_pAndCondition);
        if (dest.m_pOrCondition != nullptr) std::strcat(conditions, dest.m_pOrCondition);

        const gdPatternSet* const pPattern = FindPattern(dest.m_pCondition, dest);
        EventQuery query = pGovernor->m_query;

        const gdCameraInst* const pTarget = dest.m_pTarget;
        const bool isAllowed = IsAllowedNow(pTarget);
        const int32_t side = pTarget->m_isShot ? pTarget->m_pShot->m_pCam->m_isSideNegZ : pTarget->m_pDef->m_playerSide;
        const bool changesSide = pGovernor->m_side == -1 || side == -1 || pGovernor->m_side != side;
        const bool isNew = lbl_82606420 == nullptr || isFirst || std::strcmp(lbl_82606420, conditions) != 0;
        const bool isPossible = isAllowed && isNew &&
                                (dest.m_dontCare || std::strcmp("Wildcard", pPattern->m_pName) == 0 || changesSide);
        if (!isPossible) {
            continue;
        }

        CheckView(pPattern, dest, pGovernor);
        void* const pTimeline = GetReplay()->m_pTimeline;
        bool isMet = pPattern->Test(&query, pTimeline);
        if (dest.m_pAndCondition != nullptr) {
            isMet = isMet && FindPattern(dest.m_pAndCondition, dest)->Test(&query, pTimeline);
        } else if (dest.m_pOrCondition != nullptr) {
            isMet = isMet || FindPattern(dest.m_pOrCondition, dest)->Test(&query, pTimeline);
        }
        if (isMet) {
            DoAction(dest);
            lbl_82606420 = conditions;  // read only by the search that TakeTransition makes
            TakeTransition(pTarget, pGovernor, isFirst);
            return true;
        }
    }

    return !pNode->m_isShot && pGovernor->GetLinkedState(pNode)->FollowTransitions(pGovernor, true);
}

/** pongCameraState::StartShot @ 0x821685F0 | size: 0x2A0 */
void pongCameraState::StartShot(pongCamGovernor* pGovernor) {
    const pongCameraState* pState = this;
    const gdCameraInst* pNode = pState->GetCurrentNode();
    replayData* const pReplay = GetReplay();
    while (!pNode->m_isShot) {
        const gdEnvelope* const pEnvelope = pNode->m_pDef->m_pEnvelope;
        if (g_optionNoReplayTimeWarp[1] == nullptr && pEnvelope != nullptr) {
            replaySpeedEnvelope& envelope = pReplay->m_envelope;
            pReplay->m_speed = pEnvelope->m_timeWarp;
            if (pEnvelope->m_attack < 0.0f) {
                envelope.m_attackRate = 20.0f;
                envelope.m_decayRate = 1.0f;
                envelope.m_holdTime = 60.0f;    // @ 0x825C4948
                envelope.m_releaseRate = 2.0f;
                envelope.m_overshoot = 1.0f;
                g_cameraResetFlag = 1;
            } else {
                envelope.m_attackRate = pEnvelope->m_attack;
                envelope.m_decayRate = pEnvelope->m_decay;
                envelope.m_holdTime = pEnvelope->m_sustain;
                envelope.m_releaseRate = pEnvelope->m_release;
                envelope.m_overshoot = pEnvelope->m_aps;
                g_cameraResetFlag = 0;
            }
            envelope.m_level = 0.5f;
            envelope.m_time = 0.0f;
        }
        pState = pGovernor->GetLinkedState(pNode);
        pNode = pState->GetCurrentNode();
    }

    CMtoCSAdapter* const pMatchCamera = GetCameraManager()->m_pMatchCamera;
    pMatchCamera->m_isOneshot = pState->m_pDef->m_isOneshot;
    pMatchCamera->m_animBaseVector = {};
    pMatchCamera->m_startTime = 0.0f;

    const gdCamData* const pCamera = GetReplayCamera(pNode);
    if (pCamera != nullptr && pGovernor->m_keepsShotInfo) {
        pGovernor->m_isTracking = pCamera->m_trackingType != 0;
        pGovernor->m_isAnimated = pCamera->m_animType != 0;
        pGovernor->m_side = pCamera->m_isSideNegZ;
    }

    const gdShotDataMgr* const pShots = static_cast<const gdShotDataMgr*>(g_pShotDataMgr);
    const int32_t setIndex = pShots->FindShotSet("Replay");
    gdShotSet* const pSet = pShots->m_shotSets[setIndex];
    pSet->SetCurrent(pSet->FindPosition(pNode->m_pDefinitionName));
    reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(g_grcDevicePtr))[kIsCutOffset + g_phFrameIndex] = 1;

    camShotMgr* const pShotMgr = static_cast<camShotMgr*>(g_pCamShotMgr);
    pShotMgr->m_shotSetIndex = setIndex;
    pShotMgr->SetShot(pSet);
}

// ── pongCamGovernor ─────────────────────────────────────────────────────────

/** pongCamGovernor::~pongCamGovernor @ 0x821688E0 | size: 0x10C (scalar deleting wrapper at 0x82168890) */
pongCamGovernor::~pongCamGovernor() {
    for (int i = 0; i < m_stateCount; ++i) {
        delete m_ppStates[i];
    }
    delete[] m_ppStates;
}

/** pongCamGovernor::CreateStates @ 0x821689F0 | size: 0x184 */
void pongCamGovernor::CreateStates() {
    const uint16_t count = GetClipData()->m_defs.m_count;
    m_ppStates = count != 0 ? new pongCameraState*[count] : nullptr;
    m_stateCapacity = count;
    for (int i = 0; i < count; ++i) {
        m_ppStates[m_stateCount++] = new pongCameraState(GetClipData()->m_defs[i]);
    }
}

pongCameraState* pongCamGovernor::GetLinkedState(const gdCameraInst* pNode) const {
    return m_ppStates[pNode->m_pDef->m_index];
}

void pongCamGovernor::SetTime(float time) {
    const float step = time - m_query.time;
    if (step > kMinTimeStep) {
        m_query.time = time;
        m_query.window = step;
    } else {
        m_query.window = 0.0f;
    }
}

/** pongCamGovernor::CanStart @ 0x82168B78 | size: 0x94 */
bool pongCamGovernor::CanStart() const {
    const gdPatternSet* const pPattern = FindPattern(m_pRootState->m_pDef->m_pEntryCondition);
    EventQuery query = m_query;
    return pPattern->Test(&query, GetReplay()->m_pTimeline);
}

/** pongCamGovernor::Restart @ 0x82168C10 | size: 0xA0 */
void pongCamGovernor::Restart() {
    g_cameraResetFlag = 0;
    m_isTracking = -1;
    m_isAnimated = -1;
    m_side = -1;
    ResetTransitionGlobals();

    m_pRootState->SetCurrentNode(this, 0);
    m_pRootState->FollowTransitions(this, true);
    StartCurrentShot();
}

/** pongCamGovernor::StartCurrentShot @ 0x82168CB0 | size: 0x88 */
void pongCamGovernor::StartCurrentShot() {
    replayData* const pReplay = GetReplay();
    if (g_cameraResetFlag != 0) {
        pReplay->m_envelope = kDefaultEnvelope;
        pReplay->m_speed = 1.0f;
        g_cameraResetFlag = 0;
    }
    pReplay->m_speedFactor = kReplaySpeedFactor;
    m_pRootState->StartShot(this);
}

// ── pongCineCamMgr ──────────────────────────────────────────────────────────

/** pongCineCamMgr::pongCineCamMgr @ 0x82166EA0 | size: 0x134 */
pongCineCamMgr::pongCineCamMgr() {
    for (pongCamGovernor*& pGovernor : m_pGovernors) {
        pGovernor = new pongCamGovernor;
    }
}

/** pongCineCamMgr::~pongCineCamMgr @ 0x82167028 | size: 0x88 (scalar deleting wrapper at 0x82166FD8) */
pongCineCamMgr::~pongCineCamMgr() {
    delete m_pGovernors[kReplayGovernor];
    delete m_pGovernors[kInlineGovernor];
}

/** pongCineCamMgr::SetRequest @ 0x821670B0 | size: 0x60 */
void pongCineCamMgr::SetRequest(Request request) {
    if (m_request != kNoRequest) {
        UpdateState();
    }
    m_request = request;
}

/** The present time of a replay. */
static float GetReplayTime() {
    const float startTime = pongReplay_GetStartTime(GetReplay());
    const float time = GetReplay()->m_time;
    return time - startTime >= 0.0f ? time : startTime;
}

/** pongCineCamMgr::StartReplay @ 0x82167110 | size: 0x6C */
void pongCineCamMgr::StartReplay() {
    pongCamGovernor* const pGovernor = m_pGovernors[kReplayGovernor];
    pGovernor->m_query = {GetReplayTime(), 0.0f};
    pGovernor->Restart();
    GetReplay()->m_speedFactor = kReplaySpeedFactor;
}

/** Starts the cinematics during play, or waits until they can start. Expanded inline in the original. */
void pongCineCamMgr::StartInline() {
    if (m_pGovernors[kInlineGovernor]->CanStart()) {
        m_pGovernors[kInlineGovernor]->Restart();
        m_state = kInline;
    } else {
        m_state = kInlineWaiting;
    }
}

/** pongCineCamMgr::UpdateState @ 0x82167180 | size: 0x3D4 */
void pongCineCamMgr::UpdateState() {
    const float time = lbl_825CAEB8[5];
    pongCamGovernor* const pInline = m_pGovernors[kInlineGovernor];

    switch (m_state) {
        case kIdle:
            if (m_request == kPlayReplay) {
                m_request = kNoRequest;
                StartReplay();
                m_state = kReplay;
            } else if (m_request == kPlayInline && !m_isInlineMissing) {
                m_request = kNoRequest;
                pInline->m_pRootState = pInline->m_ppStates[GetClipData()->FindDef("InlineTestRoot")->m_index];
                pInline->m_query = {time, 0.0f};
                StartInline();
            }
            break;

        case kReplay: {
            replayData* const pReplay = GetReplay();
            m_pGovernors[kReplayGovernor]->SetTime(GetReplayTime());
            if (m_request == kStop) {
                m_request = kNoRequest;
                GetCameraManager()->m_pMatchCamera->m_isLineParityNegX = false;
                pReplay->m_speedFactor = -1.0f;
                pReplay->m_speed = 1.0f;
                pReplay->m_envelope = kDefaultEnvelope;
                m_state = kIdle;
            } else if (m_request == kRestartReplay) {
                m_request = kNoRequest;
                StartReplay();
            }
            break;
        }

        case kInline:
            pInline->SetTime(time);
            UpdatePaddleHitCount(&pInline->m_query);
            if (m_request == kStop) {
                m_request = kNoRequest;
                if (lbl_825C9A2C == 0) {
                    pongPlayer_5DF0_g(lbl_8260639C);
                }
                m_state = kIdle;
            } else if (pInline->m_pRootState->IsAtFinalShot(pInline)) {
                const pongCMCamera* const pCamera = GetCameraManager()->m_pCMCamera;
                if (pCamera != nullptr && pCamera->HasFinish() && pCamera->IsFinished()) {
                    lbl_82606419 = 1;
                    StartInline();
                }
            }
            break;

        case kInlineWaiting:
            pInline->SetTime(time);
            UpdatePaddleHitCount(&pInline->m_query);
            if (m_request == kStop) {
                m_request = kNoRequest;
                m_state = kIdle;
            } else {
                StartInline();
            }
            break;
    }
}

/** pongCineCamMgr::UpdateShot @ 0x82167558 | size: 0x14C */
void pongCineCamMgr::UpdateShot() {
    pongCamGovernor* pGovernor;
    if (m_state == kReplay) {
        pGovernor = m_pGovernors[kReplayGovernor];
        replayData* const pReplay = GetReplay();
        std::memcpy(g_cameraBallPosPrev, g_cameraBallPos, sizeof(g_cameraBallPos));
        std::memcpy(g_cameraBallPos, &pReplay->m_ballPosition, sizeof(g_cameraBallPos));
        g_cameraBallSpeedScale = pGovernor->m_query.window;
        UpdatePaddleHitCount(&pGovernor->m_query);
        UpdateShotMasks(&pGovernor->m_query);

        // An event can carry a speed for this part of the replay.
        EventQuery query = pGovernor->m_query;
        EventFloatProperty speed = {kEventFloatProperty, 1.0f};
        if (EventTimeline_FindSpeedEvent(pReplay->m_pTimeline, &query, &speed) && speed.value > 0.0f) {
            pReplay->m_speedFactor = kReplaySpeedFactor / speed.value;
        }
    } else if (m_state == kInlineWaiting || m_state == kInline) {
        pGovernor = m_pGovernors[kInlineGovernor];
        UpdatePaddleHitCount(&pGovernor->m_query);
    } else {
        return;
    }

    if (pGovernor->m_pRootState->FollowTransitions(pGovernor, true)) {
        pGovernor->StartCurrentShot();
    }
}

/** pongCineCamMgr::FindReplayStart @ 0x821676A8 | size: 0xC4 */
void pongCineCamMgr::FindReplayStart(float* pTime) {
    pongCamGovernor* const pGovernor = m_pGovernors[kReplayGovernor];
    const gdCameraDef* const pRoot = GetClipData()->FindDef("ReplayTestRoot");
    const gdPatternSet* const pPattern = FindPattern(pRoot->m_pEntryCondition);
    EventQuery query = {*pTime, lbl_825CAEB8[2]};
    if (pPattern->Test(&query, GetReplay()->m_pTimeline)) {
        *pTime = query.time;
        pGovernor->m_pRootState = pGovernor->m_ppStates[pRoot->m_index];
    }
}
