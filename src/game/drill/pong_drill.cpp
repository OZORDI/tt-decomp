/**
 * pong_drill.cpp — base class of the training drills
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The drills are in drill_movement.cpp, drill_shots.cpp, drill_charging.cpp and
 * drill_spin.cpp.
 */
#include "game/drill/drill_internal.hpp"

#include <cstring>

#include "game/ball/gm_ball_robot.hpp"
#include "game/data/gd_save_values.hpp"
#include "game/data/gd_unlock_conditions.hpp"
#include "game/data/gd_unlock_mgr.hpp"
#include "game/drill/practice_target.hpp"
#include "game/match/pong_message_ids.hpp"
#include "game/pong_controls.hpp"
#include "ui/hud.hpp"
#include "game/match/event_targets.hpp"
#include "game/screen_transition.hpp"
#include "ui/hud_training.hpp"
#include "rage/math/random.hpp"

namespace {

const float kShortTimer = 0.1f;                 // @ 0x8202CFE8
const int kMaxRating = 5;

}  // namespace

/** RoundToInt @ 0x8210CB88 | size: 0x48 */
int RoundToInt(float value) {
    return static_cast<int>(value < 0.0f ? value - 0.5f : value + 0.5f);
}

// ─────────────────────────────────────────────────────────────────────────────
// Set-up and life of a drill
// ─────────────────────────────────────────────────────────────────────────────

/** pongTrainingDrill::SetConfig @ 0x8210CDA0 | size: 0x8 */
void pongTrainingDrill::SetConfig(gdTrainingDrillData* pConfig) {
    m_pConfig = pConfig;
}

/** pongTrainingDrill::CallInit @ 0x8210CDA8 | size: 0x10 */
void pongTrainingDrill::CallInit() {
    Reset();
}

/** pongTrainingDrill::Reset @ 0x8210CDB8 | size: 0x30 */
void pongTrainingDrill::Reset() {
    m_timer = -1.0f;
    m_numTries = 0;
    m_numSuccesses = 0;
    m_successesAtTryStart = 0;
    m_rating = 0;
    m_isMissReported = false;
    m_targetIndex = -1;
}

/** pongTrainingDrill::Begin @ 0x8210CDE8 | size: 0x208 */
void pongTrainingDrill::Begin() {
    Reset();

    g_pTrainingHud->SetDrill(GetType());
    g_pTrainingHud->SetTriesLeft(m_pConfig->m_totalNumTries);
    g_pTrainingHud->SetSuccesses(0);
    g_pTrainingHud->SetValue("HUDranking", 0);
    g_pTrainingHud->ShowServeMeter(false, 0.0f);

    // The serve drills turn the reticle on when the serve meter is shown.
    if (GetType() != DRILL_SERVE_METER && GetType() != DRILL_SERVE_AIM) {
        const bool isEnabled = IsReticleEnabled();
        if (fxReticle* reticle = ActivePlayer()->m_pReticle) {
            reticle->m_isVisible = isEnabled;
        }
    }

    g_pBallRobot->m_isActive = UsesRobot();
    g_pTableTargets->m_wasHit = false;
    g_pTableTargets->m_isOnTable = true;
    g_pTableTargets->m_showsAreas = true;
    g_pTableTargets->m_isVisible = HasTableTargets();

    if (!g_pScreenTransitions->IsRunning()) {
        g_pScreenTransitions->Start(pongScrnTransitionMgr::TRANSITION_FREEZE_AND_CROSS_FADE, true);
    }
    SendDrillMessage(msgTraining::kStartDrill);
}

/** pongTrainingDrill::End @ 0x8210CFF0 | size: 0xA4 */
void pongTrainingDrill::End(pongBallHitData* /*pShot*/) {
    SendDrillMessage(msgTraining::kEndDrill);
    HideReticle();
    UpdateRating(true);
    UnlockReward();
    g_pUnlockMgr->Update(UNLOCK_EVENT_TRAINING);
}

/** pongTrainingDrill::Update @ 0x8210D098 | size: 0x4C */
void pongTrainingDrill::Update(float seconds) {
    SendTimerEventWhenDue(seconds);
}

/** pongTrainingDrill::IsFinished @ 0x8210D0E8 | size: 0x40 */
bool pongTrainingDrill::IsFinished(uint8_t* pPassed) {
    if (m_numTries < m_pConfig->m_totalNumTries) {
        return false;
    }
    *pPassed = m_numSuccesses >= m_pConfig->m_minNumSuccesses;
    return true;
}

/** pongTrainingDrill::IncreaseNumTries @ 0x8210D128 | size: 0x164 */
void pongTrainingDrill::IncreaseNumTries(int count) {
    if (GetType() != DRILL_SOFT_SHOT && m_numTries > 0 && m_successesAtTryStart == m_numSuccesses) {
        ReportMiss();
    }
    m_successesAtTryStart = m_numSuccesses;
    m_isMissReported = false;
    m_numTries += count;

    g_pBallRobot->m_isActive = UsesRobot();
    SetUpTableTargets();
    g_pTrainingHud->SetTriesLeft(m_pConfig->m_totalNumTries - m_numTries + 1);

    if (UsesBall()) {
        SendDrillMessage(msgBall::kSetVisible);
    } else {
        SendDrillMessage(msgBall::kDisableCollideAll);
        SendDrillMessage(msgBall::kSetInvisible);
    }
    SendDrillMessage(msgTraining::kStartTry);
}

/** pongTrainingDrill::StartShortTimer @ 0x8210D310 | size: 0x10 */
void pongTrainingDrill::StartShortTimer() {
    m_timer = kShortTimer;
}

/** pongTrainingDrill::SetUpTableTargets @ 0x8210D380 | size: 0x7C */
void pongTrainingDrill::SetUpTableTargets() {
    if (HasTableTargets() && GetType() != DRILL_MOVEMENT) {
        g_pTableTargets->SelectSet(m_pConfig->m_tableTargetSetId, -1, 1);
    }
}

/** pongTrainingDrill::IncreaseNumSuccesses @ 0x8210D400 | size: 0x84 */
void pongTrainingDrill::IncreaseNumSuccesses(int count) {
    m_numSuccesses += count;
    const int maximum = m_pConfig->m_totalNumTries;
    if (m_numSuccesses > maximum) {
        rage_DebugLog("pongTrainingDrill::IncreaseNumSuccesses() - winning more than total possible, "
                      "something is wrong");
        m_numSuccesses = maximum;
    }
    g_pTrainingHud->SetSuccesses(m_numSuccesses);
    PostGameMessagef(msgTraining::kTrySuccessful, kEventSendNow, "i", 1);
}

// ─────────────────────────────────────────────────────────────────────────────
// Rating
// ─────────────────────────────────────────────────────────────────────────────

/** pongTrainingDrill::UpdateRating @ 0x8210D488 | size: 0x144 */
void pongTrainingDrill::UpdateRating(bool save) {
    const int required = m_pConfig->m_minNumSuccesses;
    if (m_numSuccesses < required) {
        return;
    }

    const int range = m_pConfig->m_totalNumTries - required;
    if (range == 0) {
        m_rating = kMaxRating;
    } else {
        const float fraction = static_cast<float>(m_numSuccesses - required) / static_cast<float>(range);
        const int rating = RoundToInt(std::floor(fraction * 5.0f));
        m_rating = rating < 1 ? 1 : rating;
    }

    if (save) {
        SaveRatingIfBetter();
    }
}

void pongTrainingDrill::SaveRatingIfBetter() {
    const int controller = g_pInputDataMgr->m_activeIndex;
    int32_t (&ranks)[gdTrainingSaveValues::kDrillCount] = g_pTrainingSaveData->m_values[controller].m_highestRanks;
    if (ranks[GetType()] < m_rating) {
        ranks[GetType()] = m_rating;
        SendDrillMessage(msgTraining::kHigherRank);
    }
}

/** pongTrainingDrill::UnlockReward @ 0x8210D5D0 | size: 0x90 */
void pongTrainingDrill::UnlockReward() {
    const char* const name = GetUnlockDrillName();
    if (name == nullptr || name[0] == '\0') {
        return;
    }
    const uint32_t controller = static_cast<uint32_t>(g_pInputDataMgr->m_activeIndex);
    if (controller <= 3) {
        g_pUnlockMgr->Unlock(static_cast<int>(controller), GROUP_TRAINING_DRILLS, name, 0x95, false);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Shots of the robot
// ─────────────────────────────────────────────────────────────────────────────

/** pongTrainingDrill::SetUpBallHitData @ 0x8210D290 | size: 0x80 */
void pongTrainingDrill::SetUpBallHitData(pongBallHitData* pShot) {
    SetUpBallSpeed(pShot);
    SetUpBallSpin(pShot);
    pShot->m_kickPitchOffset = m_pConfig->m_kickPitchOffset;
    ChooseRobotTarget(pShot);
}

/** pongTrainingDrill::SetUpBallSpeed @ 0x8210D660 | size: 0xD4. Leaves the speed alone without a valid range. */
void pongTrainingDrill::SetUpBallSpeed(pongBallHitData* pShot) {
    const float minimum = m_pConfig->m_minBallSpeed;
    const float maximum = m_pConfig->m_maxBallSpeed;
    if (!(minimum > 0.0f && maximum > 0.0f && minimum <= maximum)) {
        return;
    }
    pShot->m_postHitSpeed =
        minimum == maximum ? minimum : std::fma(maximum - minimum, g_random.GetFloat(), minimum);
}

/** pongTrainingDrill::SetUpBallSpin @ 0x8210D738 | size: 0x174. Spin along one axis, in a random direction. */
void pongTrainingDrill::SetUpBallSpin(pongBallHitData* pShot) {
    const int spinType = RandomIndex(SPIN_GOAL_COUNT);

    const float minimum = m_pConfig->m_minBallSpin;
    const float maximum = m_pConfig->m_maxBallSpin;
    const float amount = minimum == maximum ? minimum : RandomInRange(minimum, maximum);

    float spin[4] = {};     // the original leaves the fourth value uninitialised
    switch (spinType) {
    case SPIN_TOP: spin[0] = -amount; break;
    case SPIN_BACK: spin[0] = amount; break;
    case SPIN_LEFT: spin[1] = amount; break;
    case SPIN_RIGHT: spin[1] = -amount; break;
    default:
        rage_DebugLog("pongTrainingDrill::SetUpBallSpin() - unknown spin type [%d]", spinType);
        break;
    }
    std::memcpy(&pShot->m_spinAxis, spin, sizeof(spin));
}

void pongTrainingDrill::UseRobotTarget(pongBallHitData* pShot, int index) {
    m_targetIndex = index;
    pShot->m_tableTargetPos[0] = m_pConfig->m_robotTargets[index].x;
    pShot->m_tableTargetPos[1] = m_pConfig->m_robotTargets[index].y;
}

/** pongTrainingDrill::ChooseRobotTarget @ 0x8210D8B0 | size: 0x230 */
void pongTrainingDrill::ChooseRobotTarget(pongBallHitData* pShot) {
    constexpr int kTargetCount = gdTrainingDrillData::kRobotTargetCount;

    // The easy shots go to the target in the middle.
    if (m_numTries <= m_pConfig->m_numEasyShots) {
        for (int i = 0; i < kTargetCount; i++) {
            if (m_pConfig->m_robotTargets[i].x == 0.0f) {
                UseRobotTarget(pShot, i);
                return;
            }
        }
        rage_DebugLog("pongTrainingDrill::ChooseRobotTarget() - unable to find centered target, pick first one");
        UseRobotTarget(pShot, 0);
        return;
    }

    if (m_targetIndex < 0) {
        UseRobotTarget(pShot, RandomIndex(kTargetCount));
    } else if (g_random.GetFloat() < m_pConfig->m_probSameShot) {
        UseRobotTarget(pShot, m_targetIndex);
    } else {
        int others[kTargetCount];
        int otherCount = 0;
        for (int i = 0; i < kTargetCount; i++) {
            if (i != m_targetIndex) {
                others[otherCount++] = i;
            }
        }
        UseRobotTarget(pShot, others[RandomIndex(otherCount)]);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Properties
// ─────────────────────────────────────────────────────────────────────────────

/** pongTrainingDrill::HasTableTargets @ 0x8210D320 | size: 0x20 */
bool pongTrainingDrill::HasTableTargets() {
    return m_pConfig->m_tableTargetSetId >= 0;
}

/** pongTrainingDrill::GetAimDelay @ 0x8210D340 | size: 0xC */
float pongTrainingDrill::GetAimDelay() {
    return m_pConfig->m_aimDelay;
}

/** pongTrainingDrill::GetPostPointDelay @ 0x8210D350 | size: 0xC */
float pongTrainingDrill::GetPostPointDelay() {
    return m_pConfig->m_postPointDelay;
}

/** pongTrainingDrill::GetBestRating @ 0x8210CC70 | size: 0x8 */
int pongTrainingDrill::GetBestRating() {
    return 5;
}

/** pongTrainingDrill::GetUnlockDrillName @ 0x8210D360 | size: 0xC */
const char* pongTrainingDrill::GetUnlockDrillName() {
    return m_pConfig->m_pUnlockDrillName;
}

/** pongTrainingDrill::GetRating @ 0x8210CBD8 | size: 0x8 */
int pongTrainingDrill::GetRating() {
    return m_rating;
}

/** pongTrainingDrill::IsReticleEnabled @ 0x8210D370 | size: 0xC */
bool pongTrainingDrill::IsReticleEnabled() {
    return m_pConfig->m_enableReticle;
}

// Shared with every other function that returns a constant: true is 0x8210CBD0,
// false is 0x8210CAF8.
bool pongTrainingDrill::UsesRobot() { return true; }
bool pongTrainingDrill::HasRobotShots() { return true; }
bool pongTrainingDrill::IsTryCounting() { return true; }
bool pongTrainingDrill::IsTryOver() { return false; }
bool pongTrainingDrill::UsesBall() { return true; }

// ─────────────────────────────────────────────────────────────────────────────
// Steps repeated in the original's functions
// ─────────────────────────────────────────────────────────────────────────────

void pongTrainingDrill::ReportMiss() {
    if (!m_isMissReported) {
        SendDrillMessage(msgTraining::kTryFailed);
        m_isMissReported = true;
    }
}

void pongTrainingDrill::SendTimerEventWhenDue(float seconds) {
    if (!(m_timer > 0.0f)) {
        return;
    }
    m_timer -= seconds;
    if (m_timer <= 0.0f) {
        m_timer = -1.0f;
        SendDrillMessage(msgBall::kEnableCollideAll);
    }
}

void pongTrainingDrill::ShowTriesLeft() {
    g_pTrainingHud->SetTriesLeft(m_pConfig->m_totalNumTries - m_numTries);
}

void pongTrainingDrill::HideReticle() {
    if (fxReticle* reticle = ActivePlayer()->m_pReticle) {
        reticle->m_isVisible = false;
    }
}

/**
 * The part of Process that most drills have in common.
 *
 * @param hitCounts         Whether the shot just made is one the drill asks for;
 *                          only used for msgBall::kBouncePaddleA.
 * @param reportOtherShots  Report a miss when any other shot lands. The return
 *                          and placement drills do not.
 */
void pongTrainingDrill::ProcessShotEvent(const uint16_t* pEvent, int32_t& tryState, bool hitCounts,
                                         bool reportOtherShots) {
    switch (*pEvent) {
    case msgGame::kRobotShotBall:
        ShowTriesLeft();
        break;

    case msgBall::kBecomesPhysical:
        if (tryState != TRY_SUCCEEDED) {
            ReportMiss();
            tryState = TRY_WAITING;
        }
        break;

    case msgBall::kBouncePaddleA:
        if (tryState == TRY_WAITING && hitCounts) {
            tryState = TRY_HIT;
        }
        break;

    case msgBall::kBounceTableB:
    case msgBall::kHitTarget:
        // With targets on the table only a target hit counts, else any landing.
        if (HasTableTargets() != (*pEvent == msgBall::kHitTarget)) {
            break;
        }
        if (tryState == TRY_HIT) {
            tryState = TRY_SUCCEEDED;
            IncreaseNumSuccesses(1);
        } else if (tryState != TRY_SUCCEEDED && reportOtherShots) {
            ReportMiss();
        }
        break;

    case msgBall::kMissedTarget:
        if (HasTableTargets()) {
            ReportMiss();
        }
        break;
    }
}
