/**
 * drill_shots.cpp — serve, return, placement, soft shot and smash drills
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/drill/drill_internal.hpp"
#include "game/match/match_timing.hpp"

#include <cstring>

#include "game/match/pong_message_ids.hpp"
#include "game/player/pong_player_internal.hpp"
#include "game/ball/pong_ball.hpp"
#include "game/drill/practice_target.hpp"
#include "game/screen_transition.hpp"

namespace {

/** Values of netBallHitState::m_swingType the drills look for. */
enum ShotKind : uint32_t {
    SHOT_SOFT    = 3,
    SHOT_SMASH_A = 6,       // both count as smashes
    SHOT_SMASH_B = 11,
};

/** Position of the ball. */
const float* BallPosition() {
    return &(*g_gameBallStatePtr)->Position().x;
}

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// Serve drills
// ─────────────────────────────────────────────────────────────────────────────

/** pongDrillServeMeter::SetConfig @ 0x8210E490 | size: 0x64 */
void pongDrillServeMeter::SetConfig(gdTrainingDrillData* pConfig) {
    m_pConfig = pConfig;
    if (pConfig->IsType(TYPE_DRILL_SERVE_METER_DATA)) {
        m_pServeConfig = static_cast<gdDrillServeMeterData*>(pConfig);
    }
}

/** pongDrillServing::SetConfig @ 0x8210EA00 | size: 0x64 */
void pongDrillServing::SetConfig(gdTrainingDrillData* pConfig) {
    m_pConfig = pConfig;
    if (pConfig->IsType(TYPE_DRILL_SERVING_DATA)) {
        m_pServeConfig = static_cast<gdDrillServingData*>(pConfig);
    }
}

/** pongDrillServeBase::Reset @ 0x8210E4F8 | size: 0x40 */
void pongDrillServeBase::Reset() {
    pongTrainingDrill::Reset();
    m_tryTimer = -1.0f;
    m_isTryOver = false;
    m_areTargetsPending = false;
    m_serveState = SERVE_WAITING;
}

/** pongDrillServeBase::Update @ 0x8210E538 | size: 0x11C */
void pongDrillServeBase::Update(float seconds) {
    SendTimerEventWhenDue(seconds);

    if (m_tryTimer > 0.0f) {
        m_tryTimer -= seconds;
        if (m_tryTimer <= 0.0f) {
            m_tryTimer = -1.0f;
            m_isTryOver = true;
        }
    }

    if (m_areTargetsPending && !g_pScreenTransitions->IsRunning()) {
        m_areTargetsPending = false;
        pongTrainingDrill::SetUpTableTargets();
        g_pTableTargets->m_isVisible = true;
    }
}

/** pongDrillServeBase::Process @ 0x8210E658 | size: 0x2C0 */
void pongDrillServeBase::Process(const uint16_t* pEvent) {
    switch (*pEvent) {
    case msgPlyr::kServeChargeStart:
        g_pongMatchTiming->m_time = 0.0f;
        g_pongMatchTiming->m_lastTime = 0.0f;
        break;

    case msgBall::kBecomesPhysical:
        if (m_serveState == SERVE_SUCCEEDED) {
            break;
        }
        [[fallthrough]];
    case msgBall::kCollideNet:
        ReportMiss();
        m_isTryOver = true;
        m_serveState = SERVE_WAITING;
        break;

    case msgBall::kBouncePaddleA:
        ShowTriesLeft();
        m_tryTimer = m_pServeConfig->m_tryTime;
        if (m_serveState == SERVE_WAITING) {
            m_serveState = SERVE_HIT;
        }
        break;

    case msgBall::kBounceTableA:
        if (m_serveState == SERVE_HIT) {
            m_serveState = SERVE_BOUNCED;
        }
        break;

    case msgBall::kBounceTableB:
        if (m_serveState == SERVE_BOUNCED &&
            (!HasTableTargets() || g_pTableTargets->Contains(g_pTableTargets->m_radius, BallPosition()))) {
            m_serveState = SERVE_SUCCEEDED;
            IncreaseNumSuccesses(1);
        }
        break;

    case msgGame::kStartServeMeter: {
        const bool isEnabled = IsReticleEnabled();
        if (fxReticle* reticle = ActivePlayer()->m_pReticle) {
            reticle->m_isVisible = isEnabled;
        }
        break;
    }
    }
}

/** pongDrillServeBase::IncreaseNumTries @ 0x8210E918 | size: 0xAC */
void pongDrillServeBase::IncreaseNumTries(int count) {
    pongTrainingDrill::IncreaseNumTries(count);
    SendDrillMessage(msgBall::kEnableCollideAll);
    SendDrillMessage(msgGame::kReadyServeA);
    HideReticle();
    g_pTableTargets->m_wasHit = false;
    g_pTableTargets->m_isOnTable = true;
    m_tryTimer = -1.0f;
    m_isTryOver = false;
    m_serveState = SERVE_WAITING;
}

/** pongDrillServeBase::SetUpTableTargets @ 0x8210E9C8 | size: 0x34 */
void pongDrillServeBase::SetUpTableTargets() {
    if (m_numTries == 1) {
        m_areTargetsPending = false;
        pongTrainingDrill::SetUpTableTargets();
    } else {
        m_areTargetsPending = true;
        g_pTableTargets->m_isVisible = false;
    }
}

bool pongDrillServeBase::UsesRobot() { return false; }       // @ 0x8210CAF8
bool pongDrillServeBase::HasRobotShots() { return false; }  // @ 0x8210CAF8

/** pongDrillServeBase::IsTryCounting @ 0x8210CC20 | size: 0x1C */
bool pongDrillServeBase::IsTryCounting() {
    return m_serveState >= SERVE_BOUNCED;
}

/** pongDrillServeBase::IsTryOver @ 0x8210CBF0 | size: 0x8 */
bool pongDrillServeBase::IsTryOver() {
    return m_isTryOver;
}

/** pongDrillServeMeter::GetType @ 0x8210CBD0 | size: 0x8 */
int pongDrillServeMeter::GetType() {
    return DRILL_SERVE_METER;
}

/** pongDrillServeMeter::GetName @ 0x8210CBF8 | size: 0xC */
const char* pongDrillServeMeter::GetName() {
    return "Serve Meter";
}

/** pongDrillServing::GetType @ 0x8210CC08 | size: 0x8 */
int pongDrillServing::GetType() {
    return DRILL_SERVE_AIM;
}

/** pongDrillServing::GetName @ 0x8210CC10 | size: 0xC */
const char* pongDrillServing::GetName() {
    return "Serve Aim";
}

// One point for passing and one for each further success. The serve meter and
// the soft shot drills share this function in the original.
static int RateByExtraSuccesses(int successes, int required) {
    int rating = 1;
    for (int i = required; i < successes && rating < 5; i++) {
        rating++;
    }
    return rating;
}

/** pongDrillServeMeter::UpdateRating @ 0x8210F148 | size: 0xF8 */
void pongDrillServeMeter::UpdateRating(bool save) {
    if (m_numSuccesses < m_pConfig->m_minNumSuccesses) {
        return;
    }
    m_rating = RateByExtraSuccesses(m_numSuccesses, m_pConfig->m_minNumSuccesses);
    if (save) {
        SaveRatingIfBetter();
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Return drill
// ─────────────────────────────────────────────────────────────────────────────

/** pongDrillReturn::SetConfig @ 0x8210EA68 | size: 0x64 */
void pongDrillReturn::SetConfig(gdTrainingDrillData* pConfig) {
    m_pConfig = pConfig;
    if (pConfig->IsType(TYPE_DRILL_RETURN_DATA)) {
        m_pReturnConfig = static_cast<gdDrillReturnData*>(pConfig);
    }
}

/** pongDrillReturn::Reset @ 0x8210EAD0 | size: 0x34 */
void pongDrillReturn::Reset() {
    pongTrainingDrill::Reset();
    m_tryState = TRY_WAITING;
}

/** pongDrillReturn::Process @ 0x8210EB08 | size: 0x230 */
void pongDrillReturn::Process(const uint16_t* pEvent) {
    ProcessShotEvent(pEvent, m_tryState, true, false);
}

/** pongDrillReturn::IncreaseNumTries @ 0x82111A60 | size: 0x34 */
void pongDrillReturn::IncreaseNumTries(int count) {
    pongTrainingDrill::IncreaseNumTries(count);
    m_tryState = TRY_WAITING;
}

/** pongDrillReturn::GetType @ 0x8210CC40 | size: 0x8 */
int pongDrillReturn::GetType() {
    return DRILL_RETURN;
}

/** pongDrillReturn::GetName @ 0x8210CC48 | size: 0xC */
const char* pongDrillReturn::GetName() {
    return "Return";
}

/** pongDrillReturn::IsTryCounting @ 0x8210CD80 | size: 0x1C */
bool pongDrillReturn::IsTryCounting() {
    return m_tryState >= TRY_HIT;
}

// ─────────────────────────────────────────────────────────────────────────────
// Placement drill
// ─────────────────────────────────────────────────────────────────────────────

/** pongDrillPlacement::SetConfig @ 0x8210ED38 | size: 0x64 */
void pongDrillPlacement::SetConfig(gdTrainingDrillData* pConfig) {
    m_pConfig = pConfig;
    if (pConfig->IsType(TYPE_DRILL_PLACEMENT_DATA)) {
        m_pPlacementConfig = static_cast<gdDrillPlacementData*>(pConfig);
    }
}

/** pongDrillPlacement::Reset @ 0x8210EAD0 | size: 0x34 */
void pongDrillPlacement::Reset() {
    pongTrainingDrill::Reset();
    m_tryState = TRY_WAITING;
}

/** pongDrillPlacement::Process @ 0x8210EB08 | size: 0x230 */
void pongDrillPlacement::Process(const uint16_t* pEvent) {
    ProcessShotEvent(pEvent, m_tryState, true, false);
}

/** pongDrillPlacement::IncreaseNumTries @ 0x82111A60 | size: 0x34 */
void pongDrillPlacement::IncreaseNumTries(int count) {
    pongTrainingDrill::IncreaseNumTries(count);
    m_tryState = TRY_WAITING;
}

/** pongDrillPlacement::GetType @ 0x8210CC58 | size: 0x8 */
int pongDrillPlacement::GetType() {
    return DRILL_PLACEMENT;
}

/** pongDrillPlacement::GetName @ 0x8210CC60 | size: 0xC */
const char* pongDrillPlacement::GetName() {
    return "Placement";
}

/** pongDrillPlacement::IsTryCounting @ 0x8210CD80 | size: 0x1C */
bool pongDrillPlacement::IsTryCounting() {
    return m_tryState >= TRY_HIT;
}

// ─────────────────────────────────────────────────────────────────────────────
// Soft shot drill
// ─────────────────────────────────────────────────────────────────────────────

/** pongDrillSoftShot::SetConfig @ 0x8210EDA0 | size: 0x64 */
void pongDrillSoftShot::SetConfig(gdTrainingDrillData* pConfig) {
    m_pConfig = pConfig;
    if (pConfig->IsType(TYPE_DRILL_SOFT_SHOT_DATA)) {
        m_pSoftShotConfig = static_cast<gdDrillSoftShotData*>(pConfig);
    }
}

/** pongDrillSoftShot::Reset @ 0x8210EE08 | size: 0x44 */
void pongDrillSoftShot::Reset() {
    pongTrainingDrill::Reset();
    m_spinGoal = SPIN_NONE;
    m_previousSpinGoal = SPIN_NONE;
    m_spinShotsLeft = 0;
    m_sameShotCount = 0;
    m_tryState = TRY_WAITING;
}

/** pongDrillSoftShot::Begin @ 0x8210EE50 | size: 0x38 */
void pongDrillSoftShot::Begin() {
    pongTrainingDrill::Begin();
    m_spinShotsLeft = m_pSoftShotConfig->m_numSpinShots;
}

/**
 * pongDrillSoftShot::Process @ 0x8210EE88 | size: 0x288
 *
 * A ball without spin has to be returned with a soft shot, any other ball with
 * any other shot.
 */
void pongDrillSoftShot::Process(const uint16_t* pEvent) {
    const bool isSoftShot = LastShotKind() == SHOT_SOFT;
    const bool isPlainBall = m_spinGoal == SPIN_NONE;
    ProcessShotEvent(pEvent, m_tryState, isSoftShot == isPlainBall, true);
}

/** pongDrillSoftShot::IncreaseNumTries @ 0x8210F110 | size: 0x38 */
void pongDrillSoftShot::IncreaseNumTries(int count) {
    pongTrainingDrill::IncreaseNumTries(count);
    m_spinGoal = SPIN_NONE;
    m_tryState = TRY_WAITING;
}

/**
 * pongDrillSoftShot::SetUpBallSpin @ 0x8210F240 | size: 0x3BC
 *
 * Mixes shots with and without spin so that all spin shots fit into the tries
 * that are left and neither kind comes too often in a row.
 */
void pongDrillSoftShot::SetUpBallSpin(pongBallHitData* pShot) {
    const gdDrillSoftShotData& config = *m_pSoftShotConfig;
    const int triesLeft = config.m_totalNumTries - m_numTries + 1;

    bool useSpin = false;
    if (m_spinShotsLeft > 0) {
        if (m_sameShotCount >= config.m_maxSameShotInARoll) {
            useSpin = m_previousSpinGoal == SPIN_NONE;
        } else {
            useSpin = m_spinShotsLeft >= triesLeft || RandomFraction() < 0.5f;
        }
    }
    if (useSpin) {
        m_spinShotsLeft--;
    }

    const bool sameAsBefore = useSpin == (m_previousSpinGoal != SPIN_NONE);
    m_sameShotCount = sameAsBefore ? m_sameShotCount + 1 : 1;

    float spin[4] = {};     // the original leaves the fourth value uninitialised
    if (useSpin) {
        m_spinGoal = RandomIndex(SPIN_GOAL_COUNT);
        const float primary = RandomInRange(config.m_minPrimarySpin, 1.0f);
        const float maxTopBack = config.m_maxSecondaryTopBackSpin;
        const float maxLeftRight = config.m_maxSecondaryLeftRightSpin;
        switch (m_spinGoal) {
        case SPIN_TOP:
        case SPIN_BACK:
            spin[0] = m_spinGoal == SPIN_TOP ? -primary : primary;
            spin[1] = RandomInRange(-maxLeftRight, maxLeftRight);
            break;
        case SPIN_LEFT:
        case SPIN_RIGHT:
            spin[1] = m_spinGoal == SPIN_RIGHT ? -primary : primary;
            spin[0] = RandomInRange(-maxTopBack, maxTopBack);
            break;
        default:
            rage_DebugLog("pongDrillSoftShot::SetUpBallHitData() - unknown spin type [%d]", m_spinGoal);
            break;
        }
    }
    m_previousSpinGoal = m_spinGoal;
    std::memcpy(&pShot->m_spinAxis, spin, sizeof(spin));
}

/** pongDrillSoftShot::UpdateRating @ 0x8210F148 | size: 0xF8 */
void pongDrillSoftShot::UpdateRating(bool save) {
    if (m_numSuccesses < m_pConfig->m_minNumSuccesses) {
        return;
    }
    m_rating = RateByExtraSuccesses(m_numSuccesses, m_pConfig->m_minNumSuccesses);
    if (save) {
        SaveRatingIfBetter();
    }
}

/** pongDrillSoftShot::GetType @ 0x8210CC70 | size: 0x8 */
int pongDrillSoftShot::GetType() {
    return DRILL_SOFT_SHOT;
}

/** pongDrillSoftShot::GetName @ 0x8210CC78 | size: 0xC */
const char* pongDrillSoftShot::GetName() {
    return "Soft Shot";
}

/** pongDrillSoftShot::IsTryCounting @ 0x8210CC88 | size: 0x1C */
bool pongDrillSoftShot::IsTryCounting() {
    return m_tryState >= TRY_HIT;
}

// ─────────────────────────────────────────────────────────────────────────────
// Smash drill
// ─────────────────────────────────────────────────────────────────────────────

/** pongDrillSmash::SetConfig @ 0x82111798 | size: 0x64 */
void pongDrillSmash::SetConfig(gdTrainingDrillData* pConfig) {
    m_pConfig = pConfig;
    if (pConfig->IsType(TYPE_DRILL_SMASH_DATA)) {
        m_pSmashConfig = static_cast<gdDrillSmashData*>(pConfig);
    }
}

/** pongDrillSmash::Reset @ 0x8210EAD0 | size: 0x34 */
void pongDrillSmash::Reset() {
    pongTrainingDrill::Reset();
    m_tryState = TRY_WAITING;
}

/** pongDrillSmash::Process @ 0x82111800 | size: 0x260 */
void pongDrillSmash::Process(const uint16_t* pEvent) {
    const uint32_t kind = LastShotKind();
    ProcessShotEvent(pEvent, m_tryState, kind == SHOT_SMASH_A || kind == SHOT_SMASH_B, true);
}

/** pongDrillSmash::IncreaseNumTries @ 0x82111A60 | size: 0x34 */
void pongDrillSmash::IncreaseNumTries(int count) {
    pongTrainingDrill::IncreaseNumTries(count);
    m_tryState = TRY_WAITING;
}

/**
 * pongDrillSmash::ChooseRobotTarget @ 0x82111A98 | size: 0x408
 *
 * When the table has targets only the robot targets on one half of the table
 * are used: x <= 0 while one of the areas 0, 3 and 6 is active, else x >= 0.
 */
void pongDrillSmash::ChooseRobotTarget(pongBallHitData* pShot) {
    constexpr int kTargetCount = gdTrainingDrillData::kRobotTargetCount;

    if (m_numTries <= m_pConfig->m_numEasyShots) {
        pongTrainingDrill::ChooseRobotTarget(pShot);
        return;
    }

    const bool useNegativeSide =
        g_tableTargetActive[0] == 1 || g_tableTargetActive[3] == 1 || g_tableTargetActive[6] == 1;

    int usable[kTargetCount];
    int usableCount = 0;
    if (HasTableTargets()) {
        vec3 cornerA;
        vec3 cornerB;
        TableDims()->GetZoneCorners(0, &cornerA, &cornerB, 0, 0);
        const float width = cornerB.x - cornerA.x;
        for (int i = 0; i < kTargetCount; i++) {
            const float x = std::fma((m_pConfig->m_robotTargets[i].x + 1.0f) * width, 0.5f, cornerA.x);
            if (useNegativeSide ? x <= 0.0f : x >= 0.0f) {
                usable[usableCount++] = i;
            }
        }
    } else {
        for (int i = 0; i < kTargetCount; i++) {
            usable[usableCount++] = i;
        }
    }

    const bool repeatShot = RandomFraction() < m_pConfig->m_probSameShot;
    int others[kTargetCount];
    int otherCount = 0;
    for (int i = 0; i < usableCount; i++) {
        if (usable[i] != m_targetIndex) {
            others[otherCount++] = usable[i];
        } else if (repeatShot) {
            UseRobotTarget(pShot, m_targetIndex);
            return;
        }
    }

    if (otherCount > 0) {
        UseRobotTarget(pShot, others[RandomIndex(otherCount)]);
    } else if (usableCount > 0) {
        UseRobotTarget(pShot, usable[RandomIndex(usableCount)]);
    } else {
        rage_DebugLog("pongDrillSmash::ChooseRobotTarget() - no robot target on the same side as table target, pick first one");
        UseRobotTarget(pShot, 0);
    }
}

/** pongDrillSmash::GetType @ 0x8210CD68 | size: 0x8 */
int pongDrillSmash::GetType() {
    return DRILL_SMASH;
}

/** pongDrillSmash::GetName @ 0x8210CD70 | size: 0xC */
const char* pongDrillSmash::GetName() {
    return "Smash";
}

/** pongDrillSmash::IsTryCounting @ 0x8210CD80 | size: 0x1C */
bool pongDrillSmash::IsTryCounting() {
    return m_tryState >= TRY_HIT;
}
