/**
 * pong_camera_events.cpp — how the camera of a match answers the events of the game
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include <cmath>

#include "../../physics/ph_segment_tests.hpp"
#include "../match/pong_message_ids.hpp"
#include "../network/pong_net_message_data.hpp"
#include "inline_camera_internal.hpp"
#include "game/pong_lerp_queue.hpp"
#include "rage/misc/rage_cm_tuning_set.hpp"

extern void* g_pBallPredictManager;          // @ 0x8271A2F8  +0x14 is a gdBallPredictData
extern void* g_pOptionsData;                 // @ 0x8271A364
extern int32_t lbl_825C9A2C;                 // @ 0x825C9A2C  network mode, -1 without a network
extern const char* g_optionForceSpectator[4];    // @ 0x825D1768  "forcespectator", then its value

using namespace inlineCinematicParts;

namespace {

// The tilt of the "swing camera", by shot.
float s_restTilt[6] = {};                                        // @ 0x8271A7DC
float s_peakTilt[6] = {1.0f, 0.0f, 0.5f, 0.0f, 0.0f, 0.0f};      // @ 0x825D81B4

/** Part of the options. */
struct CameraOptionsView {
    uint8_t m_unk00[0x40];
    int32_t m_onePlayerCamera;               // +0x40  1: a match starts with shot 2 of the set, or else with shot 0
    int32_t m_twoPlayerCamera;               // +0x44  the same for two players at one console
};

const pongBallHitData& GetLastHit(int player) {
    return *reinterpret_cast<const pongBallHitData*>(g_ballSplashArray + player * kShotEntrySize + 0x30);
}

const phVec4* ToPh(const cmVec4& v) {
    return reinterpret_cast<const phVec4*>(&v);
}

}  // namespace

// ── CMtoCSAdapter::Tilt ─────────────────────────────────────────────────────

void CMtoCSAdapter::Tilt::Prepare() {
    m_riseTime = 0.5f;
    m_isActive = false;
    m_holdTime = 1.5f;
    m_fallTime = 2.0f;
    m_time = 0.0f;
    LoadValues();
}

void CMtoCSAdapter::Tilt::Start() {
    if (!m_isActive) {
        m_time = 0.0f;
        m_isActive = true;
        return;
    }
    const float holdEnd = m_holdTime + m_riseTime;
    const float fallEnd = m_fallTime + holdEnd;
    if (m_time < m_riseTime) {
        return;
    }
    if (m_time < holdEnd) {
        m_time = m_riseTime;
    } else if (m_time < fallEnd) {
        // To the same height in the other direction.
        const float fallen = (m_time - holdEnd) / (fallEnd - holdEnd);
        m_time = std::fma(-fallen, m_riseTime, m_riseTime);
        if (m_time < 0.0f) {
            m_time = 0.0f;
        }
    }
}

/**
 * CMtoCSAdapter::Tilt::LoadValues @ 0x8216CF48 | size: 0x70 (was Camera_LoadPlayerTableValues)
 *
 * Without a shot, -1, the original also reads the word before each table.
 */
void CMtoCSAdapter::Tilt::LoadValues() {
    m_rest = s_restTilt[phBoundCapsule_7D90_g(g_pMatchConfig)];
    m_peak = s_peakTilt[phBoundCapsule_7D90_g(g_pMatchConfig)];
}

// ── CMtoCSAdapter::SideShift ────────────────────────────────────────────────

/** CMtoCSAdapter::SideShift::Start @ 0x8216C820 | size: 0x2C8 (was pongCameraMgr_C820_fw) */
bool CMtoCSAdapter::SideShift::Start(const float* pPosition, const float* pVelocity, bool isCameraPosZ) {
    constexpr float kReach = 0.15f;                  // @ 0x825C89EC
    constexpr float kLeastDistance = 0.3f;           // @ 0x825C4890

    const CreatureSlots* const pSlots = static_cast<const CreatureSlots*>(g_pGameData);
    const int side = isCameraPosZ ? pSlots->m_courtSide[1] : pSlots->m_courtSide[1] == 0;

    const cmVec4 position = {pPosition[0], 0.0f, pPosition[1], 0.0f};
    const cmVec4 velocity = {pVelocity[0], 0.0f, pVelocity[1], 0.0f};
    if ((velocity.x == 0.0f && velocity.z == 0.0f) || (position.x == 0.0f && position.z == 0.0f)) {
        return false;
    }
    const cmVec4 direction = rage::cmNormalize(velocity);

    // The plane through the player, across the table and facing the net.
    const float* const pPlayer = pSlots->m_creatureMatrix[side] + 12;
    const float playerZ = pPlayer[2];
    const float normalZ = -(playerZ > 0.0f ? 1.0f : playerZ < 0.0f ? -1.0f : 0.0f);
    const cmVec4 plane = {0.0f, 0.0f, normalZ, -std::fabs(playerZ)};
    float distance = 0.0f;
    if (normalZ == 0.0f ||
        !phPlane_IntersectRay(ToPh(position), ToPh(direction), ToPh(plane), &distance, true) || !(distance > 0.0f)) {
        return false;
    }

    const float playerX = pPlayer[0];
    const float shift = direction.x * distance;
    float ballX = position.x + shift;
    bool isSideKnown = true;
    if (std::fabs(ballX - playerX) < kReach) {
        // It comes straight at the player, so the place that it comes from decides, or else the last side stays.
        ballX = pPosition[0];
        isSideKnown = !(std::fabs(ballX - playerX) < kLeastDistance);
    }
    if (isSideKnown) {
        m_state = isCameraPosZ ? ballX < playerX : ballX > playerX;
    }
    m_isEnabled = true;
    m_isServe = false;
    return true;
}

// ── pongCameraMgr ───────────────────────────────────────────────────────────

/** Changes how the camera trembles, to suit a scene or the game. Part of OnMessage. */
void pongCameraMgr::ChangeShake(const pongMessage* pMessage) {
    constexpr int kShakeTuning = 2;                  // place among the chosen diffs

    bool isScene = false;
    bool isSmooth = false;
    bool isGame = false;
    switch (pMessage->m_id) {
        case msgInline::kEnvelopeCutIn:
            isScene = true;
            break;
        case msgInline::kEnvelopeTransitionInStart:
            isScene = true;
            isSmooth = true;
            break;
        case msgInline::kEnvelopeTransitionOutStart:
            isSmooth = true;
            isGame = true;
            break;
        case msgInline::kEnvelopeCutOut:
        case msgInline::kEnvelopeAborted:
        case msgGame::kEnterGameState:
            isGame = true;
            break;
        case msgGame::kExitGameState:
            break;
        default:
            return;
    }

    CMtoCSAdapter* const pCamera = m_pMatchCamera;
    rage::cmDiffTuningSet* const pTuning = pCamera->m_pCMCamera->m_pTuning;
    for (rage::cmTuningDiff*& pDiff : pTuning->m_chosenDiffs.m_items) {
        pDiff = nullptr;
    }
    if (isGame) {
        pTuning->m_chosenDiffs.m_items[kShakeTuning] = pCamera->m_shakeTuning.m_pContinuous;
    } else if (isScene) {
        const int32_t type = GetInlineCinematics()->m_camera.m_request.m_type;
        pTuning->m_chosenDiffs.m_items[kShakeTuning] = pCamera->m_inlineShakeTuning[type].m_pContinuous;
    }
    static const cmVec4 kOrigin;                     // the shared zero vector @ 0x82606740
    pTuning->Update(kOrigin);

    cameraShake& shake = m_pMatchCamera->m_shakes[0];
    shake.m_next.Restart();
    shake.m_next.LoadTuning();
    shake.m_isSmooth = isSmooth;
    shake.m_blendDuration = 1.0f;
    shake.m_blendTime = 0.0f;
}

/** Follows the player if the ball of the new prediction passes at the side. Part of OnMessage. */
void pongCameraMgr::StartSideShift(const pongMessage* pMessage) {
    int32_t isHit = 0;
    Message_ReadArguments(pMessage, "i", &isHit);
    if (isHit != 1 || lbl_825C9A2C == 1) {
        return;
    }
    gdBallPredictData* const pPath = ReadGuestPtr<gdBallPredictData>(g_pBallPredictManager, 0x14);
    float position[2] = {0.0f, 0.0f};
    if (pPath->m_queue.m_ring.m_count > 0) {
        const pongLerpEntry& sample = pPath->m_queue.m_ring.At(0);
        position[0] = sample.m_position.x;
        position[1] = sample.m_position.z;
    }
    float velocity[2];
    BallPath_MeanVelocity(velocity, pPath);
    CMtoCSAdapter* const pCamera = GetMatchCamera();
    pCamera->m_sideShift.Start(position, velocity, pCamera->m_isCameraPosZ);
}

/** Chooses the shot with which a match starts. Part of OnMessage. */
void pongCameraMgr::SelectFirstShot() const {
    constexpr int32_t kUsualShot = 0;
    constexpr int32_t kOtherShot = 2;
    constexpr int32_t kSpectatorShot = 3;

    const pongMatchSlots* const pSlots = static_cast<const pongMatchSlots*>(g_pGameData);
    const CameraOptionsView* const pOptions = static_cast<const CameraOptionsView*>(g_pOptionsData);
    const int playerCount = (pSlots->m_controlMode[0] == 1) + (pSlots->m_controlMode[1] == 1);

    int32_t shot = kUsualShot;
    if (lbl_825C9A2C == 2 || g_optionForceSpectator[1] != nullptr) {
        shot = kSpectatorShot;
    } else if (pSlots->m_unk14E || pSlots->m_unk154 != 0) {
        shot = kOtherShot;
    } else if (lbl_825C9A2C == 1) {
        shot = kUsualShot;
    } else if (playerCount == 1) {
        shot = pOptions->m_onePlayerCamera == 1 ? kOtherShot : kUsualShot;
    } else if (playerCount == 2) {
        shot = pOptions->m_twoPlayerCamera == 1 ? kOtherShot : kUsualShot;
    }
    static_cast<const ActiveCamera*>(g_pMatchConfig)->SelectShot(shot);
}

/** pongCameraMgr::OnMessage @ 0x82166678 | size: 0x740 */
void pongCameraMgr::OnMessage(const pongMessage* pMessage) {
    constexpr int32_t kLeastKick = 5;                // a harder one moves the "swing camera"
    if (pMessage == nullptr) {
        return;
    }
    if (pMessage->m_id == msgGame::kRallyCount) {
        int32_t rallyCount = 0;
        Message_ReadArguments(pMessage, "i", &rallyCount);
        m_pMatchCamera->m_rallyCount = rallyCount;
        return;
    }

    ChangeShake(pMessage);

    switch (pMessage->m_id) {
        case msgGame::kEnterPreServe:
        case msgGame::kEnterSwPAim:
        case msgGame::kEnterSwPInit:
            GetMatchCamera()->m_swingTilt.Prepare();
            break;
        case msgBall::kBouncePaddleA:
        case msgBall::kBouncePaddleB: {
            const int player = pMessage->m_id != msgBall::kBouncePaddleA;
            const pongMatchSlots* const pSlots = static_cast<const pongMatchSlots*>(g_pGameData);
            if (GetLastHit(player).m_kickPitchOffset > kLeastKick &&
                (player == GetPlayerByDistance(true) || pSlots->m_controlMode[player] == 1)) {
                GetMatchCamera()->m_swingTilt.Start();
            }
            break;
        }
        case msgBall::kRecomputedPredictions:
            StartSideShift(pMessage);
            break;
        case msgGame::kEnterGameState:
            SelectFirstShot();
            break;
    }
}
