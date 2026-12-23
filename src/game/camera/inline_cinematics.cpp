/**
 * inline_cinematics.cpp — short scenes between two rallies
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "inline_cinematics.hpp"

#include <algorithm>

#include "../../anim/pcr_swing_blender.hpp"
#include "../match/pong_message_ids.hpp"
#include "../match/post_point_mgr.hpp"
#include "../network/pong_net_message_data.hpp"
#include "inline_camera_internal.hpp"
#include "replay_data.hpp"
#include "rage/sys_param.hpp"

extern void* g_pBallPredictManager;          // @ 0x8271A2F8  +0x14 is a gdBallPredictData
extern void* g_pOptionsData;                 // @ 0x8271A364
extern void* g_pPostPointMgr;                // @ 0x8271A2FC  postPointMgr
extern void* g_pScreenCaptureMgr;            // @ 0x8271A344
extern int32_t lbl_825C9A2C;                 // @ 0x825C9A2C  network mode, -1 without a network
extern uint32_t g_gameBallStatePtr;          // @ 0x8271A2F4  guest address of a pointer to the ball
extern const char* g_optionForceSpectator[4];    // @ 0x825D1768  "forcespectator", then its value
extern float g_cm_frameTime;                 // @ 0x825CAEC0

int  GetPlayerID(void* pMessage, uint32_t reportError);      // @ 0x8225E408
bool pongPlayer_IsLocoStateReady(void* pLocoState);          // @ 0x820D6AA0  here: whether the swing will hit the ball
int  Value_GetSide(const float* pX);                         // @ 0x8216BB88  1: right in the picture, else -1
int  Value_GetSideWithMargin(const float* pX);               // @ 0x8216BAF0  0: near the middle

sysParam PARAM_frequentinline("frequentinline");     // @ 0x825CA9C8  scenes also when they do not matter
sysParam PARAM_noinline("noinline");                 // @ 0x825CA9DC
sysParam PARAM_alwaysminiemote("alwaysminiemote");   // @ 0x825CAA38
sysParam PARAM_nominiemote("nominiemote");           // @ 0x825CAA4C

using namespace inlineCinematicParts;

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

uint32_t s_random[4] = {1, 0x10001, 0, 0};           // @ 0x825CAA04  value, carry
uint32_t s_miniEmoteRandom[4] = {1, 0x10001, 0, 0};  // @ 0x825CAA60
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
    return GetPlayerID(const_cast<pongMessage*>(pMessage), 1);
}

bool IsNearPlayer(int player) {
    return player == GetPlayerByDistance(true);
}

bool IsSpectator() {
    return lbl_825C9A2C == 2 || g_optionForceSpectator[1] != nullptr;
}

bool IsReplay() {
    return reinterpret_cast<const gdReplayMgr*>(static_cast<uintptr_t>(g_pReplayMgr))->m_state == gdReplayMgr::kPlaying;
}

void EndSideShift() {
    CMtoCSAdapter* const pMatchCamera = GetMatchCamera();
    pMatchCamera->m_sideShift.m_isEnabled = false;
    pMatchCamera->m_sideShift.m_state = lbl_825C9A2C == 1;
    pMatchCamera->m_sideShift.m_isServe = false;
}

/** The animation state of the player's character. */
const void* GetAnimState(int player) {
    return ReadGuestPtr<void>(GetPlayer(player)->m_pUnk1C4, 0xBC);
}

/** Whether the serve that the player prepares is a backhand. */
bool IsBackhandServe(int player) {
    const void* const pServe = ReadGuestPtr<void>(GetAnimState(player), 0x94);
    return pServe && FieldAt<int32_t>(pServe, 0x20) == 1;
}

/** Whether the swing of the player will reach the ball. */
bool IsSwingHitting(int player) {
    void* const pSwing = ReadGuestPtr<void>(GetAnimState(player), 0x78);
    return pSwing && pongPlayer_IsLocoStateReady(static_cast<uint8_t*>(pSwing) + 0x20);
}

const pongBallHitData& GetLastHit(int player) {
    return *reinterpret_cast<const pongBallHitData*>(g_ballSplashArray + player * kShotEntrySize + 0x30);
}

/** Low balls and those over or beside the table are played with special animations. */
bool IsAwkwardHitZone(int32_t hitZone) {
    return hitZone == HIT_ZONE_JUST_IN_TIME_BACKHAND || hitZone == HIT_ZONE_JUST_IN_TIME_FOREHAND ||
           hitZone == HIT_ZONE_OVER_TABLE_BACKHAND || hitZone == HIT_ZONE_OVER_TABLE_FOREHAND ||
           hitZone == HIT_ZONE_BACKHAND_LOW || hitZone == HIT_ZONE_FOREHAND_LOW;
}
bool IsForehand(int32_t hitZone) {
    return hitZone >= HIT_ZONE_FOREHAND && hitZone <= HIT_ZONE_JUST_IN_TIME_FOREHAND;
}
bool IsBackhand(int32_t hitZone) {
    return hitZone >= HIT_ZONE_BACKHAND && hitZone <= HIT_ZONE_JUST_IN_TIME_BACKHAND;
}

gdBallPredictData* GetBallPath() {
    return ReadGuestPtr<gdBallPredictData>(g_pBallPredictManager, 0x14);
}

cmVec4 ToVector(const vec3& v) {
    return reinterpret_cast<const cmVec4&>(v);
}

}  // namespace

// ── inlineMiniEmote ─────────────────────────────────────────────────────────

void inlineMiniEmote::Reset() {
    nop_8240E6D0("[inlineMiniEmote] Reset()");
    m_pointEndTime = 0.0f;
    m_beginTimes[1] = 0.0f;
    m_beginTimes[0] = 0.0f;
    m_player = -1;
    postPointDecision& decision = static_cast<postPointMgr*>(g_pPostPointMgr)->m_miniEmote;
    if (decision.IsPending()) {
        decision.m_isTooLate = true;
    }
}

/** inlineMiniEmote::Update @ 0x82174988 | size: 0x118 */
void inlineMiniEmote::Update() {
    postPointDecision& decision = static_cast<postPointMgr*>(g_pPostPointMgr)->m_miniEmote;
    if (!decision.IsPending()) {
        return;
    }
    if (m_pointEndTime == 0.0f) {
        nop_8240E6D0("[inlineMiniEmote] no end-of-point timestamp despite active mini-emote?");
        return;
    }

    pongInlineCinematics* const pCinematics = GetInlineCinematics();
    const float elapsed = NotNegative(pCinematics->m_time - m_pointEndTime);
    if (elapsed < m_minDelay) {
        return;
    }
    if (elapsed > m_maxDelay) {
        decision.m_isTooLate = true;
        nop_8240E6D0("[inlineMiniEmote] player %d is too late to activate their mini-emote", decision.m_player);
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
    nop_8240E6D0("[inlineMiniEmote] Recording end-of-point");
    const float now = GetInlineCinematics()->m_time;
    if (m_pointEndTime != 0.0f) {
        nop_8240E6D0("[inlineMiniEmote] More than one end-of-point?");
    }
    if (m_beginTimes[0] != 0.0f || m_beginTimes[1] != 0.0f) {
        nop_8240E6D0("[inlineMiniEmote] Post-point animation happened before end of point?");
    }
    m_pointEndTime = now;
}

/** inlineMiniEmote::Decide @ 0x82174AA0 | size: 0x2A8 */
void inlineMiniEmote::Decide() {
    const IntensityView& intensity = GetIntensity();
    const bool isWanted = PARAM_alwaysminiemote.IsSet() ||
                          (intensity.m_isMiniEmoteWanted && !intensity.m_unk67 && !AreBothPlayersOnFire());
    const pongInlineCinematics* const pCinematics = GetInlineCinematics();
    const bool isAfterScene =
        pCinematics->m_camera.m_clock.m_isFinished && pCinematics->m_camera.m_isAfterPoint;
    const bool hasScene = pCinematics->IsRunning() || pCinematics->IsWaiting();
    const bool isPrevented = lbl_825C9A2C == 1 || IsSpectator() || PARAM_nominiemote.IsSet() ||
                             isAfterScene || hasScene || intensity.m_isBallInPlay || IsReplay();

    // The player who does not show a longer emotion later.
    postPointMgr* const pManager = static_cast<postPointMgr*>(g_pPostPointMgr);
    const postPointDecision& emote = pManager->m_emote;
    int32_t player;
    if (emote.m_isChosen && emote.m_player != -1) {
        player = emote.m_player == 0;
    } else {
        player = NextRandomFraction(s_miniEmoteRandom) < 0.5f ? 0 : 1;
    }
    pManager->m_miniEmote.Set(isWanted && !isPrevented, player);
}

// ── pongInlineCinematics ────────────────────────────────────────────────────

/** pongInlineCinematics::pongInlineCinematics @ 0x82169560 | size: 0xF8 */
pongInlineCinematics::pongInlineCinematics() {
    g_pInlineCinematics = this;
}

/** pongInlineCinematics::~pongInlineCinematics @ 0x82169658 | size: 0x80 */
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

/** pongInlineCinematics::CreateObject @ 0x821694C0 | size: 0x64 */
xmlNode* pongInlineCinematics::CreateObject() {
    return new pongInlineCinematics;
}

/** pongInlineCinematics::Create @ 0x821696D8 | size: 0x140 */
void pongInlineCinematics::Create() {
    RegisterMessageSink(this, 0x307);
    postPointMgr* const pManager = static_cast<postPointMgr*>(g_pPostPointMgr);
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
    const bool isPaused = FieldAt<bool>(g_pShell, 0x1EF) || FieldAt<bool>(g_pScreenCaptureMgr, 0x18);
    if (!isPaused) {
        m_time += g_cm_frameTime;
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
    request.m_isFlipped = NextRandomFraction(s_random) < 0.5f;
    request.m_isBack = NextRandomFraction(s_random) < 0.5f;

    const int32_t index = FieldAt<int32_t>(GetPlayer(player), 0x1D0);
    const float* const pMatrix = static_cast<const CreatureSlots*>(g_pGameData)->m_creatureMatrix[index];
    cmVec4 position = *reinterpret_cast<const cmVec4*>(pMatrix + 12);
    position.y = 0.0f;
    if (!m_nextCamera.Request(&request)) {
        return false;
    }
    m_nextCamera.ShowPosition(position, player);
    return true;
}

/** pongInlineCinematics::OnMessage @ 0x82169A98 | size: 0x368 */
void pongInlineCinematics::OnMessage(const pongMessage* pMessage) {
    if (!pMessage) {
        return;
    }
    if (pMessage->m_id == msgGame::kEnterGameState || pMessage->m_id == msgGame::kExitGameState) {
        Reset();
        return;
    }
    if (!FieldAt<bool>(g_pShell, 0x242)) {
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
                nop_8240E6D0("[inlineMiniEmote] post-point animation before end-of-point?");
                m_miniEmote.RecordPointEnd();
            }
            if (m_miniEmote.m_beginTimes[player] != 0.0f) {
                nop_8240E6D0("[inlineMiniEmote] Player %d started more than one post-point animation?", player);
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
    const int32_t shot = phBoundCapsule_7D90_g(g_pMatchConfig);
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
            const int player = GetPlayerOf(pMessage);
            const bool isNear = IsNearPlayer(player);
            const bool isBack = IsBackhandServe(player);
            pMatchCamera->m_sideShift.m_isEnabled = isNear;
            pMatchCamera->m_sideShift.m_isServe = true;
            pMatchCamera->m_sideShift.m_state = isBack;
            m_isPlayerNear[player] = isNear;
            m_lastPlayer = player;

            inlineCinematicRequest request;
            request.m_time = request.m_eventTime = now;
            request.m_type = kServeReady;
            request.m_isNear = isNear;
            request.m_isBack = isBack;
            request.m_isImmediate = true;
            request.m_isHeld = true;
            if (m_nextCamera.Request(&request)) {
                m_nextCamera.ShowPlayer(player, 0.0f);
            }
            return true;
        }
        case msgPlyr::kExitServeReady: {
            int32_t isAborted = 0;           // guessed from what it does
            Message_ReadArguments(pMessage, "i", &isAborted);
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
            const int player = GetPlayerOf(pMessage);
            inlineCinematicRequest request;
            request.m_time = request.m_eventTime = now;
            request.m_type = kServe;
            request.m_isNear = IsNearPlayer(player);
            request.m_isBack = IsBackhandServe(player);
            request.m_isImmediate = true;
            if (m_nextCamera.Request(&request)) {
                m_nextCamera.ShowPlayer(player, 0.0f);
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

    const pongMatchSlots* const pSlots = static_cast<const pongMatchSlots*>(g_pGameData);
    const bool isEnabledByPlayer = FieldAt<bool>(g_pOptionsData, 0x3D);
    const bool isWaiting = GetInlineCinematics()->IsWaiting();
    if (lbl_825C9A2C == 1 || pSlots->m_unk14E || pSlots->m_unk154 != 0 || !isEnabledByPlayer ||
        PARAM_noinline.IsSet() || isWaiting) {
        return true;
    }
    const float now = GetInlineCinematics()->m_time;
    if (pMessage->m_id != msgBall::kRecomputedPredictions) {
        return false;
    }
    gdBallPredictData* const pPath = GetBallPath();
    const uint32_t flags = *ReadGuestPtr<uint32_t>(pPath, 0x2608);
    if (!(flags & kIsComplete)) {
        return false;
    }

    inlineCinematicRequest request;
    request.m_time = now;
    const int32_t netIndex = pPath->FindFirstUnk09(0);
    if (netIndex >= 0) {
        const pongLerpEntry& sample = pPath->m_queue.m_ring.At(netIndex);
        const float netTime = sample.m_time;
        cmVec4 position = ToVector(sample.m_position);
        const auto isShotFromEnd = [] {
            const int32_t shot = phBoundCapsule_7D90_g(g_pMatchConfig);
            return shot == 2 || shot == 5;
        };

        if (!(flags & kIsStoppedByNet)) {
            request.m_type = kNetGlance;
            request.m_isFlipped = NextRandomFraction(s_random) < 0.5f;
            request.m_speed = NextVariation(&s_variation, kVariationCount);
        } else if (!isShotFromEnd()) {
            request.m_isFlipped = NextRandomFraction(s_random) < 0.5f;
            request.m_type = NextRandomFraction(s_random) < 0.5f ? kNetStopCenter : kNetStopSide;
            request.m_speed = NextVariation(&s_variation, kVariationCount);
        } else {
            const float limit = GetTable().m_extentX * (1.0f / 6.0f);
            const bool isPosZ = IsCameraPosZ();
            const bool isRight = (position.x > limit && isPosZ) || (position.x < -limit && !isPosZ);
            const bool isLeft = !isRight && ((position.x < -limit && isPosZ) || (position.x > limit && !isPosZ));
            request.m_isFlipped = isRight;
            request.m_type = isRight ? kNetStopSide : kNetStopCenter;
            request.m_speed = NextVariation(&s_variation, kVariationCount);
            if (!isRight && !isLeft) {
                request.m_isFlipped = Value_GetSide(&position.x) == 1;
                request.m_type = kNetStopSide;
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
    const pongLerpEntry& sample = pPath->m_queue.m_ring.At(outIndex);
    const cmVec4 position = ToVector(sample.m_position);

    // How far the ball passes the edge of the table.
    const float halfWidth = GetTable().m_extentX * 0.5f;
    const float halfLength = GetTable().m_extentZ * 0.5f;
    const float x = std::fabs(position.x);
    const float z = std::fabs(position.z);
    const cmVec4 offset = {x - (x - halfWidth >= 0.0f ? halfWidth : x), position.y - GetTable().m_surfaceY,
                           z - (z - halfLength >= 0.0f ? halfLength : z), 0.0f};
    const uint32_t ball = *reinterpret_cast<const uint32_t*>(static_cast<uintptr_t>(g_gameBallStatePtr));
    float radius = 0.0f;
    if (ball != 0) {
        const void* const pBall = reinterpret_cast<const void*>(static_cast<uintptr_t>(ball));
        radius = FieldAt<float>(ReadGuestPtr<void>(ReadGuestPtr<void>(pBall, 0x04), 0x0C), 0x08);
    }
    if (std::sqrt(cmDot3(offset, offset)) - radius > m_outDistance) {
        return true;
    }

    const int side = Value_GetSideWithMargin(&sample.m_position.x);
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
bool pongInlineCinematics::RequestMiss(float time, int player, bool isNear, bool isBack) {
    constexpr float kReach = 0.5f;                           // from the player towards the table
    constexpr float kMaxDepthError = 0.3f;                   // @ 0x825C4890
    constexpr float kMaxDistance = 1.2f;                     // @ 0x825C5834
    if (m_nextCamera.m_isAfterPoint || !GetIntensity().m_isBallInPlay) {
        return true;
    }
    const void* const pInstance = ReadGuestPtr<void>(GetPlayer(player)->m_pUnk1C4, 0xA4);
    cmVec4 toTable = FieldAt<cmVec4>(pInstance, 0x30);
    toTable.x = 0.0f;
    toTable.y = 0.0f;
    toTable.z = toTable.z < 0.0f ? 1.0f : -1.0f;
    cmVec4 position = FieldAt<cmVec4>(pInstance, 0x40) + toTable * kReach;

    int32_t index = -1;
    const pongLerpEntry* const pSample = GetBallPath()->FindNearestToPlane(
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
        m_nextCamera.ShowPosition(position, player);
    }
    return true;
}

/** Asks for the scene of a ball that touches the edge of the table. */
bool pongInlineCinematics::RequestTableEdge(float time) {
    constexpr float kMinNetDistance = 0.45f;                 // @ 0x82079CD8
    const pongMatchSlots* const pSlots = static_cast<const pongMatchSlots*>(g_pGameData);
    const PlayerManagerView* const pPlayers = static_cast<const PlayerManagerView*>(g_pPlayerMgr);
    gdBallPredictData* const pPath = GetBallPath();
    cmVec4 position, velocity;
    int32_t index = 0;
    for (;; index++) {
        index = pPath->FindTableEdge(index, reinterpret_cast<vec3*>(&position), reinterpret_cast<vec3*>(&velocity));
        if (index < 0) {
            return false;
        }
        inlineCinematicRequest request;
        int side = Value_GetSideWithMargin(&position.x);
        if (side == 0) {
            side = Value_GetSide(&position.x);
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
        const int slot = isPosZ ? pSlots->m_side[1] : pSlots->m_side[1] == 0;
        const PlayerView* const pPlayer = pPlayers->m_pPlayers[pPlayers->m_slotPlayers[slot]];
        if (!pPlayer) {
            continue;
        }
        const bool isUnattended = pSlots->m_controlMode[FieldAt<int32_t>(pPlayer, 0x1D0)] == 0;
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
        const int player = GetPlayerOf(pMessage);
        const int32_t hitZone = GetLastHit(player).m_hitZone;
        if (!IsBackhand(hitZone) && !IsForehand(hitZone)) {
            return true;
        }
        inlineCinematicRequest request;
        request.m_time = now;
        request.m_eventTime = PlaybackOf(player)->m_contactTime;
        request.m_type = kMissFar;
        request.m_isNear = IsNearPlayer(player);
        request.m_isBack = IsBackhand(hitZone);
        request.m_tolerance = 1.0f;
        if (m_nextCamera.Request(&request)) {
            m_nextCamera.ShowPlayer(player, 0.0f);
        }
        return true;
    }

    if (pMessage->m_id == msgPlyr::kSwingAnimSwing) {
        const int player = GetPlayerOf(pMessage);
        const bool isMissing = !IsSwingHitting(player);
        const pongBallHitData& hit = GetLastHit(player);
        const int32_t swingType = hit.m_swingType;
        const int32_t hitZone = hit.m_hitZone;
        const bool isNear = IsNearPlayer(player);
        m_isPlayerNear[player] = isNear;
        m_lastPlayer = player;
        nop_8240E6D0("Hit zone is '%s', swing type is '%s', playerID is %d", kHitZoneNames[hitZone],
                     kSwingTypeNames[swingType], player);
        if (IsAwkwardHitZone(hitZone)) {
            return true;
        }

        const bool isLunge = hitZone == HIT_ZONE_FOREHAND_LUNGE_FAR || hitZone == HIT_ZONE_BACKHAND_LUNGE_FAR ||
                             hitZone == HIT_ZONE_FOREHAND_LUNGE || hitZone == HIT_ZONE_BACKHAND_LUNGE;
        const bool isBack = IsBackhand(hitZone);
        if (swingType == kSoftSwing || (!isBack && !IsForehand(hitZone))) {
            return true;
        }

        const pcrPlayback* const pPlayback = PlaybackOf(player);
        const bool isHigh = m_reachHeight + GetPlayerPosition(player).y < pPlayback->m_contactPosition.y;
        inlineCinematicRequest request;
        request.m_time = now;
        request.m_eventTime = pPlayback->m_contactTime;
        request.m_isNear = isNear;
        request.m_isFlipped = isBack;
        if (isMissing) {
            return RequestMiss(now, player, isNear, isBack);
        }
        if (swingType >= kFirstFocusSwing && swingType <= kLastFocusSwing) {
            if (!hit.m_unk150[2] && !PARAM_frequentinline.IsSet()) {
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
                m_nextCamera.ShowPlayer(player, isHigh ? m_missHeight : 0.0f);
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
                m_nextCamera.ShowPlayer(player, isHigh ? m_missHeight : 0.0f);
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
