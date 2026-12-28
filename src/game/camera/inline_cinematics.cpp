/**
 * inline_cinematics.cpp — short scenes between two rallies
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "game/player/pong_blender.hpp"
#include "inline_cinematics.hpp"

#include <algorithm>

#include "../../anim/pcr_swing_blender.hpp"
#include "../creature/locomotion_controller.hpp"
#include "../creature/pong_creature.hpp"
#include "../creature/pong_creature_inst.hpp"
#include "../data/gd_options_data.hpp"
#include "../match/gm_logic.hpp"
#include "../match/pong_message_ids.hpp"
#include "../match/post_point_mgr.hpp"
#include "../network/pong_net_message_data.hpp"
#include "../screen_capture.hpp"
#include "game/ball/pong_ball.hpp"
#include "game/camera/pong_camera.hpp"
#include "game/data/gd_game_data.hpp"
#include "game/pong_lerp_queue.hpp"
#include "inline_camera_internal.hpp"
#include "physics/ph_archetype.hpp"
#include "replay_data.hpp"
#include "rage/math/random.hpp"
#include "rage/sys_param.hpp"
#include "rage/math/refined_estimate.hpp"
#include "rage/math/scaled_sum.hpp"
#include "game/match/pong_message.hpp"
#include "rage/time_manager.hpp"
#include "platform/host_vector.hpp"

pongInlineCinematics* g_pInlineCinematics = nullptr;  // @ 0x82606424

extern sysParam PARAM_forcespectator;  // @ 0x825D1768

sysParam PARAM_frequentinline("frequentinline");     // @ 0x825CA9C8  scenes also when they do not matter
sysParam PARAM_noinline("noinline");                 // @ 0x825CA9DC
sysParam PARAM_alwaysminiemote("alwaysminiemote");   // @ 0x825CAA38
sysParam PARAM_nominiemote("nominiemote");           // @ 0x825CAA4C

using namespace inlineCinematicParts;

/** 1 for a place on the right side of the picture, else -1, also for the middle. @ 0x8216BB88 | size: 0x5C */
int GetPictureSide(const float& x) {
    const bool isPosZ = IsCameraPosZ();
    return ((x > 0.0f && isPosZ) || (x < 0.0f && !isPosZ)) ? 1 : -1;
}

/** The same, but 0 within 0.4 of the width of the table. @ 0x8216BAF0 | size: 0x98 */
int GetPictureSideWithMargin(const float& x) {
    const float limit = GetTable().m_extentX * 0.4f;    // @ 0x825C9A40
    const bool isPosZ = IsCameraPosZ();
    if ((x > limit && isPosZ) || (x < -limit && !isPosZ)) {
        return 1;
    }
    if ((x < -limit && isPosZ) || (x > limit && !isPosZ)) {
        return -1;
    }
    return 0;
}

namespace {

/** The types of scenes, in the order of kInlineNames. */
enum SceneType : int32_t {
    kFocusShot,
    kLunge,
    kMiniEmote,
    kMissFar,
    kMissNear,
    kNetGlance,
    kNetStopCenter,
    kNetStopSide,
    kOutCenter,
    kOutSide,
    kServe,
    kServeReady,
    kTableEdgeCenter,
    kTableEdgeSide,
};

constexpr int kVariationCount = 3;           // of most scenes, see inlineCinematicRequest::m_speed

rage::mthRandom s_random;  // @ 0x825CAA04
rage::mthRandom s_miniEmoteRandom;  // @ 0x825CAA60
int32_t  s_pairVariation = -1;               // @ 0x825D51B4  of scenes that have two
int32_t  s_variation = -1;                   // @ 0x825D51B8
int32_t  s_farLungeVariation = 0;            // @ 0x8271A384

/** The variations take turns. */
int32_t NextVariation(int32_t* pVariation, int32_t count) {
    if (++*pVariation == count) {
        *pVariation = 0;
    }
    return *pVariation;
}

int GetPlayerOf(const pongMessage* pMessage) {
    return pMessage->GetPlayerID();
}

bool IsNearPlayer(int player) {
    return player == GetPlayerByDistance(true);
}

bool IsSpectator() {
    return g_gameLogicType == GAME_LOGIC_SPECTATOR || PARAM_forcespectator.IsSet();
}

bool IsReplay() {
    return g_pReplayMgr->m_state == gdReplayMgr::kPlaying;
}

void EndSideShift() {
    CMtoCSAdapter* const pMatchCamera = GetMatchCamera();
    pMatchCamera->m_sideShift.m_isEnabled = false;
    pMatchCamera->m_sideShift.m_state = g_gameLogicType == GAME_LOGIC_TRAINING;
    pMatchCamera->m_sideShift.m_isServe = false;
}

/** Whether the player stands for a stroke on the right. */
bool IsOnRightSide(int player) {
    const pongLocomotionController* const pLocomotion = GetPlayer(player)->m_creature->m_blender->m_locomotion;
    return pLocomotion && pLocomotion->m_side == kLocomotionRight;
}

/** Whether the swing of the player will reach the ball. */
bool IsSwingHitting(int player) {
    pcrSwingSolver* const pSwing = GetPlayer(player)->m_creature->m_blender->m_selectedSolver;
    return pSwing && SwingPlan_CanHitBall(&pSwing->m_plan);
}

const pongBallHitData& GetLastHit(int player) {
    return g_playerShots[player].m_hit;
}

/** Low balls and those over or beside the table are played with special animations. */
bool IsAwkwardHitZone(int32_t hitZone) {
    return hitZone == HIT_ZONE_BH_JIT || hitZone == HIT_ZONE_FH_JIT ||
           hitZone == HIT_ZONE_BH_OTT || hitZone == HIT_ZONE_FH_OTT ||
           hitZone == HIT_ZONE_BH_SCOOP || hitZone == HIT_ZONE_FH_SCOOP;
}
bool IsForehand(int32_t hitZone) {
    return hitZone >= HIT_ZONE_FH && hitZone <= HIT_ZONE_FH_JIT;
}
bool IsBackhand(int32_t hitZone) {
    return hitZone >= HIT_ZONE_BH && hitZone <= HIT_ZONE_BH_JIT;
}

gdBallPredictData* GetBallPath() {
    return g_pBallPredictManager->GetCorrectedPath();
}

cmVec4 ToVector(const vec3& v) {
    return hostVector_As<cmVec4>(v);
}

}  // namespace

// ── inlineMiniEmote ─────────────────────────────────────────────────────────

void inlineMiniEmote::Reset() {
    rage_DebugLog("[inlineMiniEmote] Reset()");
    m_pointEndTime = 0.0f;
    m_beginTimes[1] = 0.0f;
    m_beginTimes[0] = 0.0f;
    m_player = -1;
    postPointDecision& decision = g_pPostPointMgr->m_miniEmote;
    if (decision.IsPending()) {
        decision.m_isTooLate = true;
    }
}

/** inlineMiniEmote::Update @ 0x82174988 | size: 0x118 */
void inlineMiniEmote::Update() {
    postPointDecision& decision = g_pPostPointMgr->m_miniEmote;
    if (!decision.IsPending()) {
        return;
    }
    if (m_pointEndTime == 0.0f) {
        rage_DebugLog("[inlineMiniEmote] no end-of-point timestamp despite active mini-emote?");
        return;
    }

    pongInlineCinematics* const pCinematics = GetInlineCinematics();
    const float elapsed = NotNegative(pCinematics->m_time - m_pointEndTime);
    if (elapsed < m_minDelay) {
        return;
    }
    if (elapsed > m_maxDelay) {
        decision.m_isTooLate = true;
        rage_DebugLog("[inlineMiniEmote] player %d is too late to activate their mini-emote", decision.m_player);
        return;
    }
    const int32_t player = decision.m_player;
    if (m_beginTimes[player] == 0.0f) {
        return;
    }
    if (pCinematics->RequestMiniEmote(player)) {
        m_player = player;
        decision.m_hasStarted = true;
    } else {
        decision.m_isTooLate = true;
    }
}

/** inlineMiniEmote::RecordPointEnd @ 0x82174F70 | size: 0x98 */
void inlineMiniEmote::RecordPointEnd() {
    rage_DebugLog("[inlineMiniEmote] Recording end-of-point");
    const float now = GetInlineCinematics()->m_time;
    if (m_pointEndTime != 0.0f) {
        rage_DebugLog("[inlineMiniEmote] More than one end-of-point?");
    }
    if (m_beginTimes[0] != 0.0f || m_beginTimes[1] != 0.0f) {
        rage_DebugLog("[inlineMiniEmote] Post-point animation happened before end of point?");
    }
    m_pointEndTime = now;
}

/** inlineMiniEmote::Decide @ 0x82174AA0 | size: 0x2A8 */
void inlineMiniEmote::Decide() {
    const plyrIntensityMgr& intensity = GetIntensity();
    const bool isWanted = PARAM_alwaysminiemote.IsSet() ||
                          (intensity.m_isMiniEmoteDue && !intensity.m_isServeLet && !AreBothPlayersOnFire());
    const pongInlineCinematics* const pCinematics = GetInlineCinematics();
    const bool isAfterScene =
        pCinematics->m_camera.m_clock.m_isFinished && pCinematics->m_camera.m_isAfterPoint;
    const bool hasScene = pCinematics->IsRunning() || pCinematics->IsWaiting();
    const bool isPrevented = g_gameLogicType == GAME_LOGIC_TRAINING || IsSpectator() || PARAM_nominiemote.IsSet() ||
                             isAfterScene || hasScene || intensity.m_isPointRunning || IsReplay();

    // The player who does not show a longer emotion later.
    postPointMgr* const pManager = g_pPostPointMgr;
    const postPointDecision& emote = pManager->m_emote;
    int32_t player;
    if (emote.m_isChosen && emote.m_player != -1) {
        player = emote.m_player == 0;
    } else {
        player = s_miniEmoteRandom.GetFloat() < 0.5f ? 0 : 1;
    }
    pManager->m_miniEmote.Set(isWanted && !isPrevented, player);
}

// ── pongInlineCinematics ────────────────────────────────────────────────────

/** pongInlineCinematics::pongInlineCinematics @ 0x82169560 | size: 0xF8 */
pongInlineCinematics::pongInlineCinematics() {
    g_pInlineCinematics = this;
}

/** pongInlineCinematics::~pongInlineCinematics @ 0x82169658 | size: 0x80. The entry of the message sink is 0x8216BBE8. */
pongInlineCinematics::~pongInlineCinematics() {
    g_pInlineCinematics = nullptr;
}

/** pongInlineCinematics::IsType @ 0x82169528 | size: 0x38 */
bool pongInlineCinematics::IsType(uint32_t typeId) const {
    return typeId == 0x825C89F0 || typeId == 0x825C93D0;
}

/** pongInlineCinematics::GetTypeName @ 0x821694B0 | size: 0x10 */
const char* pongInlineCinematics::GetTypeName() const {
    return "pongInlineCinematics";
}

/** pongInlineCinematics::Initialize @ 0x821696D8 | size: 0x140 */
void pongInlineCinematics::Initialize() {
    RegisterMessageSink(this, 0x307);
    postPointMgr* const pManager = g_pPostPointMgr;
    RegisterMessageSink(pManager, 0x82);
    pManager->ResetAll();
    std::fill(std::begin(m_lastTimes), std::end(m_lastTimes), 0.0f);
}

/** pongInlineCinematics::Reset @ 0x821699A0 | size: 0xF8 */
void pongInlineCinematics::Reset() {
    m_camera.Stop();
    m_resetCountdown = 0;
    m_camera.Reset();
    m_nextCamera.Reset();
    m_isPlayerNear[1] = false;
    m_isPlayerNear[0] = false;
    m_lastPlayer = 0;
    m_isRallyThresholdReached = false;
    m_time = 0.0f;
    m_pointEndTime = 0.0f;
    EndSideShift();
    m_miniEmote.Reset();
}

/** pongInlineCinematics::Update @ 0x82169818 | size: 0xB8 */
void pongInlineCinematics::Update() {
    const bool isPaused = GetShell().m_bPaused || g_pScreenCaptureMgr->m_captures[0].m_bActive;
    if (!isPaused) {
        m_time += g_timeManager.m_frameTime;
    }
    if (m_resetCountdown > 0) {
        m_resetCountdown--;
        if (m_resetCountdown == 0) {
            Reset();
        }
    }
    UpdateCameras();
    m_miniEmote.Update();
}

/** pongInlineCinematics::UpdateCameras @ 0x821698D0 | size: 0xD0 */
void pongInlineCinematics::UpdateCameras() {
    const float pointEndTime = m_pointEndTime;
    const float nextBeginTime = m_nextCamera.CheckBegin(pointEndTime);
    if (nextBeginTime > 0.0f) {
        m_camera.Stop();
        m_camera = m_nextCamera;
        m_camera.SendStartMessage();
        m_nextCamera.Reset();
        m_camera.Update(nextBeginTime);
        return;
    }
    if (nextBeginTime < 0.0f) {
        m_nextCamera.Reset();
    } else {
        m_nextCamera.Update(nextBeginTime);
    }
    m_camera.Update(m_camera.CheckBegin(pointEndTime));
}

/** pongInlineCinematics::IsRunning @ 0x8216EA00 | size: 0x78 */
bool pongInlineCinematics::IsRunning() const {
    const cameraTimewarp& timewarp = m_camera.m_clock.m_timewarp;
    return m_camera.m_clock.m_isActive && m_camera.m_clock.m_time > timewarp.GetEndTime(0) && m_camera.m_clock.m_time <= timewarp.GetEndTime(4);
}

/** pongInlineCinematics::IsWaiting @ 0x82169408 | size: 0xA8 */
bool pongInlineCinematics::IsWaiting() const {
    return m_camera.IsWaiting() || m_nextCamera.IsWaiting();
}

/** pongInlineCinematics::RequestMiniEmote @ 0x82174D48 | size: 0x228 */
bool pongInlineCinematics::RequestMiniEmote(int player) {
    inlineCinematicRequest request;
    request.m_time = request.m_eventTime = GetInlineCinematics()->m_time;
    request.m_type = kMiniEmote;
    request.m_isNear = IsNearPlayer(player);
    request.m_isImmediate = true;
    request.m_speed = NextVariation(&s_pairVariation, 2);
    request.m_isFlipped = s_random.GetFloat() < 0.5f;
    request.m_isBack = s_random.GetFloat() < 0.5f;

    const int32_t index = GetPlayer(player)->m_inputSlotIdx;
    const float* const pMatrix = g_pGameData->GetPlayerMatrix(index);
    cmVec4 position = *reinterpret_cast<const cmVec4*>(pMatrix + 12);
    position.y = 0.0f;
    if (!m_nextCamera.Request(&request)) {
        return false;
    }
    m_nextCamera.ShowPosition(position, player);
    return true;
}

/** pongInlineCinematics::Process @ 0x82169A98 | size: 0x368 */
void pongInlineCinematics::Process(const pongMessage* pMessage) {
    if (!pMessage) {
        return;
    }
    if (pMessage->m_id == msgGame::kEnterGameState || pMessage->m_id == msgGame::kExitGameState) {
        Reset();
        return;
    }
    if (!GetShell().m_bInMatch) {
        return;
    }

    if (pMessage->m_id == msgPlyr::kServeChargeStart) {
        m_time = 0.0f;
        m_pointEndTime = 0.0f;
    }
    const pongInlineCinematics* const pCinematics = GetInlineCinematics();
    switch (pMessage->m_id) {
        case msgInline::kEnvelopeCutIn:
        case msgInline::kEnvelopeCutOut:
        case msgInline::kEnvelopeTransitionInStart: m_pointEndTime = pCinematics->m_time; break;
        default: break;
    }

    switch (pMessage->m_id) {
        case msgIntensity::kRallyThreshold: m_isRallyThresholdReached = true; break;
        case msgPlyr::kStartingPostPoint: {
            const int player = GetPlayerOf(pMessage);
            const float now = pCinematics->m_time;
            if (m_miniEmote.m_pointEndTime == 0.0f) {
                rage_DebugLog("[inlineMiniEmote] post-point animation before end-of-point?");
                m_miniEmote.RecordPointEnd();
            }
            if (m_miniEmote.m_beginTimes[player] != 0.0f) {
                rage_DebugLog("[inlineMiniEmote] Player %d started more than one post-point animation?", player);
            }
            m_miniEmote.m_beginTimes[player] = now;
            break;
        }
        case msgGame::kPointScoredA:
        case msgGame::kPointScoredB:
        case msgGame::kServeLet:
            m_miniEmote.RecordPointEnd();
            postPointMgr::FinishDecisions();
            break;
        case msgGame::kMatchWinnerA:
        case msgGame::kMatchWinnerB: postPointMgr::FinishDecisions(); break;
        case msgGame::kExitPostPoint:
        case msgGame::kEnterSwPAim:
        case msgGame::kEnterSwPInit: m_resetCountdown = 2; break;
        default:
            if (!HandleServe(pMessage) && !CancelTableEdge(pMessage) && !HandleBallPath(pMessage)) {
                HandleSwing(pMessage);
            }
            break;
    }
}

/** pongInlineCinematics::HandleServe @ 0x82169E00 | size: 0x508 */
bool pongInlineCinematics::HandleServe(const pongMessage* pMessage) {
    const int32_t shot = ActiveCamera_GetShot(g_pActiveCamera);
    const bool hasServeScenes = shot == 0 || shot == 1 || shot == 2;
    if (!hasServeScenes || IsSpectator() || IsReplay()) {
        return true;
    }

    switch (pMessage->m_id) {
        case msgPlyr::kEnterServeReady: {
            m_time = 0.0f;
            m_pointEndTime = 0.0f;
            const float now = GetInlineCinematics()->m_time;
            CMtoCSAdapter* const pMatchCamera = GetMatchCamera();
            const bool isNear = IsNearPlayer(GetPlayerOf(pMessage));
            const bool isBack = IsOnRightSide(GetPlayerOf(pMessage));
            pMatchCamera->m_sideShift.m_isEnabled = isNear;
            pMatchCamera->m_sideShift.m_isServe = true;
            pMatchCamera->m_sideShift.m_state = isBack;
            m_isPlayerNear[GetPlayerOf(pMessage)] = isNear;
            m_lastPlayer = GetPlayerOf(pMessage);

            inlineCinematicRequest request;
            request.m_time = request.m_eventTime = now;
            request.m_type = kServeReady;
            request.m_isNear = isNear;
            request.m_isBack = isBack;
            request.m_isImmediate = true;
            request.m_isHeld = true;
            if (m_nextCamera.Request(&request)) {
                m_nextCamera.ShowPlayer(GetPlayerOf(pMessage), 0.0f);
            }
            return true;
        }
        case msgPlyr::kExitServeReady: {
            int32_t isAborted = 0;           // guessed from what it does
            pMessage->ReadArguments("i", &isAborted);
            if (isAborted != 0) {
                EndSideShift();
            }
            // The scene goes on where the transition out begins, half a hundredth of a frame earlier.
            if (m_camera.m_clock.m_isActive && m_camera.m_request.m_isHeld) {
                m_camera.m_request.m_isHeld = false;
                m_camera.m_clock.m_isActive = true;
                const float endTime = m_camera.m_clock.m_timewarp.GetEndTime(inlineCinematicClock::kTransitionOut - 1);
                m_camera.m_clock.m_time = NotNegative(endTime - 0.5f / (GetFrameRate() * 100.0f));
            }
            return true;
        }
        case msgPlyr::kServeAnimStart: {
            const float now = GetInlineCinematics()->m_time;
            inlineCinematicRequest request;
            request.m_time = request.m_eventTime = now;
            request.m_type = kServe;
            request.m_isNear = IsNearPlayer(GetPlayerOf(pMessage));
            request.m_isBack = IsOnRightSide(GetPlayerOf(pMessage));
            request.m_isImmediate = true;
            if (m_nextCamera.Request(&request)) {
                m_nextCamera.ShowPlayer(GetPlayerOf(pMessage), 0.0f);
            }
            return true;
        }
        default: return false;
    }
}

/** pongInlineCinematics::HandleBallPath @ 0x8216A308 | size: 0x828 */
bool pongInlineCinematics::HandleBallPath(const pongMessage* pMessage) {
    // Flags of the path.
    constexpr uint32_t kIsComplete = 1u << 0;                // guessed: nothing is shown without it
    constexpr uint32_t kGoesOut = 1u << 1;
    constexpr uint32_t kIsStoppedByNet = 1u << 3;
    constexpr float kMaxSpeedOverNet = 8.0f;                 // @ 0x8202C518
    constexpr float kMaxSpeedIntoNet = 12.0f;                // @ 0x82079CA8
    constexpr float kMinNetDistance = 0.45f;                 // @ 0x82079CD8

    const gdGameData* const pSlots = g_pGameData;
    const bool isEnabledByPlayer = g_pOptionsData->m_values.m_bInlineCamera;
    const bool isWaiting = GetInlineCinematics()->IsWaiting();
    if (g_gameLogicType == GAME_LOGIC_TRAINING || pSlots->m_bXboxLive || pSlots->m_systemLinkRole != 0 || !isEnabledByPlayer ||
        PARAM_noinline.IsSet() || isWaiting) {
        return true;
    }
    const float now = GetInlineCinematics()->m_time;
    if (pMessage->m_id != msgBall::kRecomputedPredictions) {
        return false;
    }
    gdBallPredictData* const pPath = GetBallPath();
    const uint32_t flags = pPath->Outcome();
    if (!(flags & kIsComplete)) {
        return false;
    }

    inlineCinematicRequest request;
    request.m_time = now;
    const int32_t netIndex = pPath->FindFirstNetHit(0);
    if (netIndex >= 0) {
        const gdBallPredictSample& sample = pPath->m_queue.m_ring.At(netIndex);
        const float netTime = sample.m_time;
        cmVec4 position = ToVector(sample.m_position);
        const auto isShotFromEnd = [] {
            const int32_t shot = ActiveCamera_GetShot(g_pActiveCamera);
            return shot == 2 || shot == 5;
        };

        if (!(flags & kIsStoppedByNet)) {
            request.m_type = kNetGlance;
            request.m_isFlipped = s_random.GetFloat() < 0.5f;
            request.m_speed = NextVariation(&s_variation, kVariationCount);
        } else if (!isShotFromEnd()) {
            request.m_isFlipped = s_random.GetFloat() < 0.5f;
            request.m_type = s_random.GetFloat() < 0.5f ? kNetStopCenter : kNetStopSide;
            request.m_speed = NextVariation(&s_variation, kVariationCount);
        } else {
            const float limit = GetTable().m_extentX * (1.0f / 6.0f);
            const bool isPosZ = IsCameraPosZ();
            const bool isRight = (position.x > limit && isPosZ) || (position.x < -limit && !isPosZ);
            const bool isLeft = !isRight && ((position.x < -limit && isPosZ) || (position.x > limit && !isPosZ));
            const bool isInMiddle = !isRight && !isLeft;
            request.m_type = kNetStopSide;
            request.m_isFlipped = isInMiddle ? GetPictureSide(position.x) == 1 : isRight;
            request.m_speed = NextVariation(&s_variation, kVariationCount);
            if (isInMiddle) {
                request.m_speed = 1;
            }
        }
        request.m_eventTime = netTime;
        request.m_isNear = true;
        request.m_maxBallSpeed = request.m_type == kNetGlance ? kMaxSpeedOverNet : kMaxSpeedIntoNet;
        if (m_nextCamera.Request(&request)) {
            if ((request.m_type == kNetStopCenter || request.m_type == kNetStopSide) && isShotFromEnd()) {
                position.x = 0.0f;
                position.y = GetTable().m_surfaceY;
                position.z = 0.0f;
            }
            m_nextCamera.ShowPosition(position, m_lastPlayer);
        }
        return true;
    }

    if (!(flags & kGoesOut)) {
        return false;
    }
    const int32_t outIndex = pPath->FindLeavingTable(0);
    if (outIndex < 0) {
        return false;
    }
    const gdBallPredictSample& sample = pPath->m_queue.m_ring.At(outIndex);
    const cmVec4 position = ToVector(sample.m_position);

    // How far the ball passes the edge of the table.
    const float halfWidth = GetTable().m_extentX * 0.5f;
    const float halfLength = GetTable().m_extentZ * 0.5f;
    const float x = std::fabs(position.x);
    const float z = std::fabs(position.z);
    const cmVec4 offset = {x - (x - halfWidth >= 0.0f ? halfWidth : x), position.y - GetTable().m_surfaceY,
                           z - (z - halfLength >= 0.0f ? halfLength : z), 0.0f};
    float radius = 0.0f;
    if (const pongBallInstance* const pBall = *g_gameBallStatePtr) {
        radius = rage::phInst_GetBound(pBall)->m_radiusAboutCentroid;
    }
    if (rage::RefinedLength(cmDot3(offset, offset)) - radius > m_outDistance) {
        return true;
    }

    const int side = GetPictureSideWithMargin(sample.m_position.x);
    if (side != 0 && std::fabs(position.z) < kMinNetDistance) {
        return true;
    }
    request.m_eventTime = sample.m_time;
    request.m_type = side == 0 ? kOutCenter : kOutSide;
    request.m_isNear = m_isPlayerNear[m_lastPlayer];
    request.m_isFlipped = side == 1;
    request.m_speed = NextVariation(&s_variation, kVariationCount);
    request.m_needsClearView = IsCameraPosZ() ? position.z > 0.0f : position.z < 0.0f;
    if (m_nextCamera.Request(&request)) {
        m_nextCamera.ShowPosition(position, m_lastPlayer);
    }
    return true;
}

/** Asks for the scene of a player who swings but does not reach the ball. */
bool pongInlineCinematics::RequestMiss(const pongMessage* pMessage, float time, bool isNear, bool isBack) {
    constexpr float kReach = 0.5f;                           // from the player towards the table
    constexpr float kMaxDepthError = 0.3f;                   // @ 0x825C4890
    constexpr float kMaxDistance = 1.2f;                     // @ 0x825C5834
    if (m_nextCamera.m_isAfterPoint || !GetIntensity().m_isPointRunning) {
        return true;
    }
    const auto matrixOfPlayer = [pMessage]() -> const rage::Matrix34& {
        const pongCreature* const pCreature = GetPlayer(GetPlayerOf(pMessage))->m_creature;
        return reinterpret_cast<const rage::Matrix34&>(pCreature->m_instance->m_matrix);
    };
    const cmVec4 standing = matrixOfPlayer().m_aRows[3];
    cmVec4 toTable = matrixOfPlayer().m_aRows[2];
    toTable.x = 0.0f;
    toTable.y = 0.0f;
    toTable.z = toTable.z < 0.0f ? 1.0f : -1.0f;
    cmVec4 position = rage::AddScaled(standing, toTable, kReach);

    int32_t index = -1;
    const gdBallPredictSample* const pSample = GetBallPath()->FindNearestToPlane(
        reinterpret_cast<const vec3*>(&position), reinterpret_cast<const vec3*>(&toTable), false, &index);
    if (!pSample || index == -1 || std::fabs(pSample->m_position.z - position.z) > kMaxDepthError) {
        return true;
    }
    const float offsetX = pSample->m_position.x - position.x;
    const float offsetZ = pSample->m_position.z - position.z;
    if (std::sqrt(std::fma(offsetZ, offsetZ, offsetX * offsetX)) > kMaxDistance) {
        return false;
    }

    inlineCinematicRequest request;
    request.m_time = time;
    request.m_eventTime = time - pSample->m_time >= 0.0f ? time : pSample->m_time;
    request.m_type = kMissNear;
    request.m_isNear = isNear;
    request.m_tolerance = 0.333f;                            // @ 0x825C89E8
    request.m_isFlipped = isBack;
    request.m_speed = NextVariation(&s_variation, kVariationCount);

    const float depth = position.z;
    position = ToVector(pSample->m_position);
    position.z = depth;
    const float lowest = GetTable().m_surfaceY + 0.1f;       // @ 0x8202CFE8
    const float highest = GetTable().m_surfaceY + 0.4f;      // @ 0x825C9A40
    const float height = position.y - lowest >= 0.0f ? position.y : lowest;
    position.y = height - highest >= 0.0f ? highest : height;
    if (m_nextCamera.Request(&request)) {
        m_nextCamera.ShowPosition(position, GetPlayerOf(pMessage));
    }
    return true;
}

/** Asks for the scene of a ball that touches the edge of the table. */
bool pongInlineCinematics::RequestTableEdge(float time) {
    constexpr float kMinNetDistance = 0.45f;                 // @ 0x82079CD8
    const gdGameData* const pSlots = g_pGameData;
    gdBallPredictData* const pPath = GetBallPath();
    cmVec4 position, velocity;
    int32_t index = 0;
    for (;; index++) {
        index = pPath->FindTableEdge(index, reinterpret_cast<vec3*>(&position), reinterpret_cast<vec3*>(&velocity));
        if (index < 0) {
            return false;
        }
        inlineCinematicRequest request;
        int side = GetPictureSideWithMargin(position.x);
        if (side == 0) {
            side = GetPictureSide(position.x);
            request.m_type = kTableEdgeCenter;
        } else {
            request.m_type = kTableEdgeSide;
            if (std::fabs(position.z) < kMinNetDistance) {
                return true;
            }
        }
        request.m_isFlipped = side == 1;
        if (!m_isPlayerNear[m_lastPlayer]) {
            return true;
        }

        // Only an edge that the ball comes to from the other side, and only if somebody plays there.
        const bool isPosZ = position.z > 0.0f;
        if (isPosZ != (velocity.z > 0.0f)) {
            continue;
        }
        const int slot = isPosZ ? pSlots->m_bFarSide[1] : pSlots->m_bFarSide[1] == 0;
        const pongPlayer* const pPlayer = GetPlayer(slot);
        if (!pPlayer) {
            continue;
        }
        const bool isUnattended = pSlots->m_controlModes[pPlayer->m_inputSlotIdx] == gdGameData::CONTROL_CPU;
        if (!isUnattended && !PARAM_frequentinline.IsSet()) {
            continue;
        }

        request.m_time = time;
        request.m_eventTime = pPath->m_queue.m_ring.At(index).m_time;
        request.m_isNear = true;
        request.m_speed = request.m_type == kTableEdgeCenter ? NextVariation(&s_pairVariation, 2)
                                                             : NextVariation(&s_variation, kVariationCount);
        if (request.m_speed == 0) {
            request.m_maxBallSpeed = 6.75f;                  // @ 0x8207A174
        } else if (request.m_speed == 1) {
            request.m_maxBallSpeed = 5.85f;                  // @ 0x8207A170
        }
        if (m_nextCamera.Request(&request)) {
            m_nextCamera.ShowPosition(position, m_lastPlayer);
        }
        return true;
    }
}

/** pongInlineCinematics::HandleSwing @ 0x8216AB30 | size: 0xCC0 */
bool pongInlineCinematics::HandleSwing(const pongMessage* pMessage) {
    constexpr float kMinTimeBetweenLunges = 4.0f;            // @ 0x825C90BC
    enum { kFirstFocusSwing = 8, kLastFocusSwing = 11, kSoftSwing = 3 };    // pongBallHitData::m_swingType
    const float now = GetInlineCinematics()->m_time;

    if (pMessage->m_id == msgInline::kSwingMissAndFall) {
        const pcrPlayback* const pPlayback = PlaybackOf(GetPlayerOf(pMessage));
        const int32_t hitZone = GetLastHit(GetPlayerOf(pMessage)).m_hitZone;
        if (!IsBackhand(hitZone) && !IsForehand(hitZone)) {
            return true;
        }
        inlineCinematicRequest request;
        request.m_time = now;
        request.m_eventTime = pPlayback->m_contactTime;
        request.m_type = kMissFar;
        request.m_isNear = IsNearPlayer(GetPlayerOf(pMessage));
        request.m_isBack = IsBackhand(hitZone);
        request.m_tolerance = 1.0f;
        if (m_nextCamera.Request(&request)) {
            m_nextCamera.ShowPlayer(GetPlayerOf(pMessage), 0.0f);
        }
        return true;
    }

    if (pMessage->m_id == msgPlyr::kSwingAnimSwing) {
        const bool isMissing = !IsSwingHitting(GetPlayerOf(pMessage));
        const pongBallHitData& hit = GetLastHit(GetPlayerOf(pMessage));
        const int32_t swingType = hit.m_swingType;
        const int32_t hitZone = hit.m_hitZone;
        const bool isNear = IsNearPlayer(GetPlayerOf(pMessage));
        m_isPlayerNear[GetPlayerOf(pMessage)] = isNear;
        m_lastPlayer = GetPlayerOf(pMessage);
        rage_DebugLog("Hit zone is '%s', swing type is '%s', playerID is %d", kHitZoneNames[hitZone],
                      kSwingTypeNames[swingType], GetPlayerOf(pMessage));
        if (IsAwkwardHitZone(hitZone)) {
            return true;
        }

        const bool isLunge = hitZone == HIT_ZONE_FH_LUNGE_FAR || hitZone == HIT_ZONE_BH_LUNGE_FAR ||
                             hitZone == HIT_ZONE_FH_LUNGE || hitZone == HIT_ZONE_BH_LUNGE;
        const bool isBack = IsBackhand(hitZone);
        const pcrPlayback* const pPlayback = PlaybackOf(GetPlayerOf(pMessage));
        if (swingType == kSoftSwing || (!isBack && !IsForehand(hitZone))) {
            return true;
        }

        const bool isHigh = m_reachHeight + GetPlayerPosition(GetPlayerOf(pMessage)).y < pPlayback->m_contactPosition.y;
        inlineCinematicRequest request;
        request.m_time = now;
        request.m_eventTime = pPlayback->m_contactTime;
        request.m_isNear = isNear;
        request.m_isFlipped = isBack;
        if (isMissing) {
            return RequestMiss(pMessage, now, isNear, isBack);
        }
        if (swingType >= kFirstFocusSwing && swingType <= kLastFocusSwing) {
            if (!hit.m_isFocusShot && !PARAM_frequentinline.IsSet()) {
                return true;
            }
            // The slower the scene, the earlier it has to begin.
            request.m_type = kFocusShot;
            request.m_tolerance = 0.01f;                     // @ 0x825C8078
            bool isAccepted = m_nextCamera.Request(&request);
            if (!isAccepted) {
                request.m_speed = 1;
                isAccepted = m_nextCamera.Request(&request);
            }
            if (!isAccepted) {
                request.m_tolerance = 0.0f;
                request.m_speed = 2;
                isAccepted = m_nextCamera.Request(&request);
            }
            if (isAccepted) {
                m_nextCamera.ShowPlayer(GetPlayerOf(pMessage), isHigh ? m_missHeight : 0.0f);
            }
            return true;
        }
        if (isLunge) {
            if (now - m_lastTimes[kLunge] < kMinTimeBetweenLunges) {
                return true;
            }
            m_lastTimes[kLunge] = now;
            request.m_type = kLunge;
            if (isNear) {
                request.m_speed = 2;
            } else {
                // 1 and 2 in turn; 0 is left out.
                if (++s_farLungeVariation == kVariationCount) {
                    s_farLungeVariation = 1;
                }
                request.m_speed = s_farLungeVariation;
            }
            if (m_nextCamera.Request(&request)) {
                m_nextCamera.ShowPlayer(GetPlayerOf(pMessage), isHigh ? m_missHeight : 0.0f);
            }
            return true;
        }
    }

    return pMessage->m_id == msgBall::kRecomputedPredictions && RequestTableEdge(now);
}

/** pongInlineCinematics::CancelTableEdge @ 0x8216B7F0 | size: 0x118 */
bool pongInlineCinematics::CancelTableEdge(const pongMessage* pMessage) {
    if (pMessage->m_id == msgPlyr::kSwingAnimSwing &&
        IsAwkwardHitZone(GetLastHit(GetPlayerOf(pMessage)).m_hitZone) &&
        GetPlayerOf(pMessage) == GetPlayerByDistance(false)) {
        const int32_t type = m_nextCamera.m_request.m_type;
        if (type == kTableEdgeCenter || type == kTableEdgeSide) {
            m_nextCamera.Reset();
        }
    }
    return false;
}
