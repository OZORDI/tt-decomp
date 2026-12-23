/**
 * pong_drill.cpp — base class of the training drills
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The drills are in drill_movement.cpp, drill_shots.cpp, drill_charging.cpp and
 * drill_spin.cpp.
 */
#include "game/drill/drill_internal.hpp"

#include <cstring>

#include "game/pong_controls.hpp"
#include "ui/hud.hpp"

extern void game_E848(void* unlocks, int controller, int group, const char* name, int value,
                      int force);                                       // @ 0x821EE848
extern void atSingleton_E9F8_w(void* unlocks, int reason);              // @ 0x821EE9F8
extern void util_94B8(void* fade, int unk1, int unk2, const void* rectA, const void* rectB);  // @ 0x823794B8

extern void* g_pUnlockMgr;                      // @ 0x8271A34C  unlock manager
extern void* lbl_826063A4;                      // @ 0x826063A4  not identified; flag at +0x220
extern ControllerRecords* g_pInputDataMgr;      // @ 0x8271A31C
extern const uint8_t g_defaultViewportRect[16]; // @ 0x8261A0C0  zeros

namespace {

const float kShortTimer = 0.1f;                 // @ 0x8202CFE8
const int kMaxRating = 5;

void SetUnkFlag220(bool value) {
    static_cast<uint8_t*>(lbl_826063A4)[0x220] = value;
}

}  // namespace

/** game_CB88 @ 0x8210CB88 | size: 0x48 */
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

    TrainingHud_SetDrill(*g_pTrainingHud, GetType());
    TrainingHud_SetTriesLeft(*g_pTrainingHud, m_pConfig->m_totalNumTries);
    TrainingHud_SetSuccesses(*g_pTrainingHud, 0);
    TrainingHud_SetValue(*g_pTrainingHud, "HUDranking", 0);
    g_pTrainingHud->ShowServeMeter(false, 0.0f);

    // The serve drills turn the reticle on when the serve meter is shown.
    if (GetType() != DRILL_SERVE_METER && GetType() != DRILL_SERVE_AIM) {
        const bool isEnabled = IsReticleEnabled();
        if (drillPlayerView::Reticle* reticle = ActivePlayer()->m_pReticle) {
            reticle->m_isEnabled = isEnabled;
        }
    }

    SetUnkFlag220(GetUnk19());
    g_pTableTargets->m_wasHit = false;
    g_pTableTargets->m_isOnTable = true;
    g_pTableTargets->m_unk16 = true;
    g_pTableTargets->m_isVisible = HasTableTargets();

    if (!ScreenFade()->IsRunning()) {
        util_94B8(lbl_8271A320, 2, 1, g_defaultViewportRect, g_defaultViewportRect);
    }
    SendDrillMessage(MESSAGE_DRILL_BEGIN);
}

/** pongTrainingDrill::End @ 0x8210CFF0 | size: 0xA4 */
void pongTrainingDrill::End(pongDrillShot* /*pShot*/) {
    SendDrillMessage(MESSAGE_DRILL_END);
    HideReticle();
    UpdateRating(true);
    UnlockReward();
    atSingleton_E9F8_w(g_pUnlockMgr, 5);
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

    SetUnkFlag220(GetUnk19());
    SetUpTableTargets();
    TrainingHud_SetTriesLeft(*g_pTrainingHud, m_pConfig->m_totalNumTries - m_numTries + 1);

    if (GetUnk32()) {
        SendDrillMessage(MESSAGE_23);
    } else {
        SendDrillMessage(MESSAGE_0F);
        SendDrillMessage(MESSAGE_24);
    }
    SendDrillMessage(MESSAGE_NEXT_TRY);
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
        rage_debugLog("pongTrainingDrill::IncreaseNumSuccesses() - winning more than total possible, "
                      "something is wrong");
        m_numSuccesses = maximum;
    }
    TrainingHud_SetSuccesses(*g_pTrainingHud, m_numSuccesses);
    PostGameMessagef(MESSAGE_SUCCESS, kSendNow, "i", 1);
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
    auto& ratings = static_cast<drillRatingTable*>(g_pTrainingSaveData)->m_ratings[controller];
    if (ratings[GetType()] < m_rating) {
        ratings[GetType()] = m_rating;
        SendDrillMessage(MESSAGE_BEST_RATING);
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
        game_E848(g_pUnlockMgr, static_cast<int>(controller), 5, name, 0x95, 0);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Shots of the robot
// ─────────────────────────────────────────────────────────────────────────────

/** pongTrainingDrill::SetUpBallHitData @ 0x8210D290 | size: 0x80 */
void pongTrainingDrill::SetUpBallHitData(pongDrillShot* pShot) {
    SetUpBallSpeed(pShot);
    SetUpBallSpin(pShot);
    pShot->m_kickPitchOffset = m_pConfig->m_kickPitchOffset;
    ChooseRobotTarget(pShot);
}

/** pongTrainingDrill::SetUpBallSpeed @ 0x8210D660 | size: 0xD4. Leaves the speed alone without a valid range. */
void pongTrainingDrill::SetUpBallSpeed(pongDrillShot* pShot) {
    const float minimum = m_pConfig->m_minBallSpeed;
    const float maximum = m_pConfig->m_maxBallSpeed;
    if (!(minimum > 0.0f && maximum > 0.0f && minimum <= maximum)) {
        return;
    }
    pShot->m_speed =
        minimum == maximum ? minimum : std::fma(maximum - minimum, RandomFraction(), minimum);
}

/** pongTrainingDrill::SetUpBallSpin @ 0x8210D738 | size: 0x174. Spin along one axis, in a random direction. */
void pongTrainingDrill::SetUpBallSpin(pongDrillShot* pShot) {
    const int spinType = RandomIndex(SPIN_GOAL_COUNT);

    const float minimum = m_pConfig->m_minBallSpin;
    const float maximum = m_pConfig->m_maxBallSpin;
    const float amount = minimum == maximum ? minimum : RandomInRange(minimum, maximum);

    float spin[4] = {};     // the original leaves the fourth value uninitialised
    switch (spinType) {
    case SPIN_X_NEGATIVE: spin[0] = -amount; break;
    case SPIN_X_POSITIVE: spin[0] = amount; break;
    case SPIN_Y_POSITIVE: spin[1] = amount; break;
    case SPIN_Y_NEGATIVE: spin[1] = -amount; break;
    default:
        rage_debugLog("pongTrainingDrill::SetUpBallSpin() - unknown spin type [%d]", spinType);
        break;
    }
    std::memcpy(pShot->m_spin, spin, sizeof(spin));
}

void pongTrainingDrill::UseRobotTarget(pongDrillShot* pShot, int index) {
    m_targetIndex = index;
    pShot->m_target = m_pConfig->m_robotTargets[index];
}

/** pongTrainingDrill::ChooseRobotTarget @ 0x8210D8B0 | size: 0x230 */
void pongTrainingDrill::ChooseRobotTarget(pongDrillShot* pShot) {
    constexpr int kTargetCount = gdTrainingDrillData::kRobotTargetCount;

    // The easy shots go to the target in the middle.
    if (m_numTries <= m_pConfig->m_numEasyShots) {
        for (int i = 0; i < kTargetCount; i++) {
            if (m_pConfig->m_robotTargets[i].x == 0.0f) {
                UseRobotTarget(pShot, i);
                return;
            }
        }
        rage_debugLog("pongTrainingDrill::ChooseRobotTarget() - unable to find centered target, pick first one");
        UseRobotTarget(pShot, 0);
        return;
    }

    if (m_targetIndex < 0) {
        UseRobotTarget(pShot, RandomIndex(kTargetCount));
    } else if (RandomFraction() < m_pConfig->m_probSameShot) {
        UseRobotTarget(pShot, m_targetIndex);
    } else {
        UseRobotTarget(pShot, RandomIndexExcept(kTargetCount, m_targetIndex));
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

/** pongTrainingDrill::GetUnk15 @ 0x8210CC70 | size: 0x8 */
int pongTrainingDrill::GetUnk15() {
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
bool pongTrainingDrill::GetUnk19() { return true; }
bool pongTrainingDrill::GetUnk20() { return true; }
bool pongTrainingDrill::IsTryCounting() { return true; }
bool pongTrainingDrill::IsTryOver() { return false; }
bool pongTrainingDrill::GetUnk32() { return true; }

// ─────────────────────────────────────────────────────────────────────────────
// Steps repeated in the original's functions
// ─────────────────────────────────────────────────────────────────────────────

void pongTrainingDrill::ReportMiss() {
    if (!m_isMissReported) {
        SendDrillMessage(MESSAGE_MISS);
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
        SendDrillMessage(MESSAGE_TIMER_EXPIRED);
    }
}

void pongTrainingDrill::ShowTriesLeft() {
    TrainingHud_SetTriesLeft(*g_pTrainingHud, m_pConfig->m_totalNumTries - m_numTries);
}

void pongTrainingDrill::HideReticle() {
    if (drillPlayerView::Reticle* reticle = ActivePlayer()->m_pReticle) {
        reticle->m_isEnabled = false;
    }
}

/**
 * The part of Process that most drills have in common.
 *
 * @param hitCounts         Whether the shot just made is one the drill asks for;
 *                          only used for EVENT_PLAYER_HIT.
 * @param reportOtherShots  Report a miss when any other shot lands. The return
 *                          and placement drills do not.
 */
void pongTrainingDrill::ProcessShotEvent(const uint16_t* pEvent, int32_t& tryState, bool hitCounts,
                                         bool reportOtherShots) {
    switch (*pEvent) {
    case EVENT_SHOW_TRIES:
        ShowTriesLeft();
        break;

    case EVENT_POINT_ENDED:
        if (tryState != TRY_SUCCEEDED) {
            ReportMiss();
            tryState = TRY_WAITING;
        }
        break;

    case EVENT_PLAYER_HIT:
        if (tryState == TRY_WAITING && hitCounts) {
            tryState = TRY_HIT;
        }
        break;

    case EVENT_SHOT_LANDED:
    case EVENT_TABLE_TARGET_HIT:
        // With targets on the table only a target hit counts, else any landing.
        if (HasTableTargets() != (*pEvent == EVENT_TABLE_TARGET_HIT)) {
            break;
        }
        if (tryState == TRY_HIT) {
            tryState = TRY_SUCCEEDED;
            IncreaseNumSuccesses(1);
        } else if (tryState != TRY_SUCCEEDED && reportOtherShots) {
            ReportMiss();
        }
        break;

    case EVENT_TABLE_TARGET_MISS:
        if (HasTableTargets()) {
            ReportMiss();
        }
        break;
    }
}
