/**
 * drill_spin.cpp — spin, focus shot and counter spin drills
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/drill/drill_internal.hpp"

#include <cstring>

#include "game/match/pong_message_ids.hpp"
#include "game/player/pong_player_internal.hpp"

namespace {

// The first tries go through the four directions in order.
const int kOrderedTries = SPIN_GOAL_COUNT;

int NextSpinGoal(int spinGoal, int numTries, float probSameSpin) {
    if (numTries <= kOrderedTries) {
        return spinGoal + 1;
    }
    if (RandomFraction() > probSameSpin) {
        return RandomIndexExcept(SPIN_GOAL_COUNT, spinGoal);
    }
    return spinGoal;
}

/** Focus meters of a player. */
struct drillFocusView {
    pongSyncFloat m_focusMeter;  // +0x00  both are filled up for every try of the focus shot drill
    pongSyncFloat m_focusMeterGhost;  // +0x0C
    float         m_focusMeterTarget;  // +0x18
    uint8_t       m_bLocked;    // +0x1C
};
const uint32_t kFocusViewOffset = 0x1864;       // in the player
const float kFullFocus = 1000.0f;               // @ 0x8202D16C

}  // namespace

// Expanded inline in the original.
bool HasRequestedSpin(int spinGoal, float minSpin, const char* unknownGoalMessage) {
    const float* const spin = LastHit(0).m_hit.m_spinAxis;
    switch (spinGoal) {
    case SPIN_X_NEGATIVE: return spin[0] < -minSpin;
    case SPIN_X_POSITIVE: return spin[0] > minSpin;
    case SPIN_Y_POSITIVE: return spin[1] > minSpin;
    case SPIN_Y_NEGATIVE: return spin[1] < -minSpin;
    default:
        rage_DebugLog(unknownGoalMessage, spinGoal);
        return false;
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Spin drill
// ─────────────────────────────────────────────────────────────────────────────

/** pongDrillSpin::SetConfig @ 0x82110178 | size: 0x64 */
void pongDrillSpin::SetConfig(gdTrainingDrillData* pConfig) {
    m_pConfig = pConfig;
    if (pConfig->IsType(TYPE_DRILL_SPIN_DATA)) {
        m_pSpinConfig = static_cast<gdDrillSpinData*>(pConfig);
    }
}

/** pongDrillSpin::Reset @ 0x821101E0 | size: 0x38 */
void pongDrillSpin::Reset() {
    pongTrainingDrill::Reset();
    m_spinGoal = SPIN_NONE;
    m_tryState = TRY_WAITING;
}

/** pongDrillSpin::Process @ 0x82110218 | size: 0x318 */
void pongDrillSpin::Process(const uint16_t* pEvent) {
    const bool hitCounts = *pEvent == msgBall::kBouncePaddleA && m_tryState == TRY_WAITING &&
                           HasRequestedSpin(m_spinGoal, m_pSpinConfig->m_minSpin,
                                            "pongDrillSpin::Process() - unknown goal spin type [%d]");
    ProcessShotEvent(pEvent, m_tryState, hitCounts, true);
}

/** pongDrillSpin::IncreaseNumTries @ 0x82110530 | size: 0x1F0 */
void pongDrillSpin::IncreaseNumTries(int count) {
    pongTrainingDrill::IncreaseNumTries(count);
    m_spinGoal = NextSpinGoal(m_spinGoal, m_numTries, m_pSpinConfig->m_probSameSpin);
    g_pTrainingHud->SetCurrentSpin(m_spinGoal + 1);
    m_tryState = TRY_WAITING;
}

/** pongDrillSpin::GetType @ 0x8210CCE0 | size: 0x8 */
int pongDrillSpin::GetType() {
    return DRILL_SPIN;
}

/** pongDrillSpin::GetName @ 0x8210CCE8 | size: 0xC */
const char* pongDrillSpin::GetName() {
    return "Spin";
}

/** pongDrillSpin::IsTryCounting @ 0x8210CD10 | size: 0x1C */
bool pongDrillSpin::IsTryCounting() {
    return m_tryState >= TRY_HIT;
}

// ─────────────────────────────────────────────────────────────────────────────
// Focus shot drill
// ─────────────────────────────────────────────────────────────────────────────

/** pongDrillFocusShot::SetConfig @ 0x82110720 | size: 0x64 */
void pongDrillFocusShot::SetConfig(gdTrainingDrillData* pConfig) {
    m_pConfig = pConfig;
    if (pConfig->IsType(TYPE_DRILL_FOCUS_SHOT_DATA)) {
        m_pFocusShotConfig = static_cast<gdDrillFocusShotData*>(pConfig);
    }
}

/** pongDrillFocusShot::Reset @ 0x821101E0 | size: 0x38 */
void pongDrillFocusShot::Reset() {
    pongTrainingDrill::Reset();
    m_spinGoal = SPIN_NONE;
    m_tryState = TRY_WAITING;
}

/**
 * pongDrillFocusShot::Process @ 0x82110788 | size: 0x27C
 *
 * The spin that is asked for is not checked.
 */
void pongDrillFocusShot::Process(const uint16_t* pEvent) {
    const uint32_t kind = LastShotKind();
    const bool isFocusShot = IsFocusHit(LastHit(0)) && kind >= 8 && kind <= 11;
    ProcessShotEvent(pEvent, m_tryState, isFocusShot, true);
}

/** pongDrillFocusShot::IncreaseNumTries @ 0x82110A08 | size: 0x254 */
void pongDrillFocusShot::IncreaseNumTries(int count) {
    pongTrainingDrill::IncreaseNumTries(count);

    auto& focus = pongGuest::FieldAt<drillFocusView>(ActivePlayer(), kFocusViewOffset);
    pongSync_SetFloat(&focus.m_focusMeter, &kFullFocus);
    pongSync_SetFloat(&focus.m_focusMeterGhost, &kFullFocus);
    focus.m_focusMeterTarget = 0.0f;
    focus.m_bLocked = 0;

    m_spinGoal = NextSpinGoal(m_spinGoal, m_numTries, m_pFocusShotConfig->m_probSameSpin);

    // The movie has a second set of four pictures for the focus shots.
    const int spinNumber = m_spinGoal + 1;
    g_pTrainingHud->SetCurrentSpin(spinNumber > 0 ? spinNumber + 4 : spinNumber);
    m_tryState = TRY_WAITING;
}

/** pongDrillFocusShot::GetType @ 0x8210CCF8 | size: 0x8 */
int pongDrillFocusShot::GetType() {
    return DRILL_FOCUS_SHOT;
}

/** pongDrillFocusShot::GetName @ 0x8210CD00 | size: 0xC */
const char* pongDrillFocusShot::GetName() {
    return "Focus Shot";
}

/** pongDrillFocusShot::IsTryCounting @ 0x8210CD10 | size: 0x1C */
bool pongDrillFocusShot::IsTryCounting() {
    return m_tryState >= TRY_HIT;
}

// ─────────────────────────────────────────────────────────────────────────────
// Counter spin drill
// ─────────────────────────────────────────────────────────────────────────────

/** pongDrillCounterSpin::SetConfig @ 0x82110C60 | size: 0x64 */
void pongDrillCounterSpin::SetConfig(gdTrainingDrillData* pConfig) {
    m_pConfig = pConfig;
    if (pConfig->IsType(TYPE_DRILL_COUNTER_SPIN_DATA)) {
        m_pCounterSpinConfig = static_cast<gdDrillCounterSpinData*>(pConfig);
    }
}

/** pongDrillCounterSpin::Reset @ 0x82110CC8 | size: 0x50 */
void pongDrillCounterSpin::Reset() {
    pongTrainingDrill::Reset();
    std::memset(m_robotSpin, 0, sizeof(m_robotSpin));
    m_spinGoal = SPIN_NONE;
    m_secondarySpin = SPIN_Y_POSITIVE;
    m_tryState = TRY_WAITING;
}

/** pongDrillCounterSpin::End @ 0x82110D18 | size: 0x50 */
void pongDrillCounterSpin::End(pongBallHitData* pShot) {
    pongTrainingDrill::End(pShot);
    // The original leaves the fourth value uninitialised.
    std::memset(&pShot->m_spinAxis, 0, sizeof(pShot->m_spinAxis));
}

/** pongDrillCounterSpin::Process @ 0x82110D68 | size: 0x318 */
void pongDrillCounterSpin::Process(const uint16_t* pEvent) {
    const bool hitCounts = *pEvent == msgBall::kBouncePaddleA && m_tryState == TRY_WAITING &&
                           HasRequestedSpin(m_spinGoal, m_pCounterSpinConfig->m_minSpin,
                                            "pongDrillCounterSpin::Process() - unknown spin type [%d]");
    ProcessShotEvent(pEvent, m_tryState, hitCounts, true);
}

/**
 * pongDrillCounterSpin::IncreaseNumTries @ 0x82111080 | size: 0x6B4
 *
 * Chooses the spin of the robot's next shot: a strong one along one axis, full
 * for the first four tries, and a weak one along the other.
 */
void pongDrillCounterSpin::IncreaseNumTries(int count) {
    static const int32_t kFirstGoals[kOrderedTries] = {
        SPIN_X_POSITIVE, SPIN_X_NEGATIVE, SPIN_Y_POSITIVE, SPIN_Y_NEGATIVE};

    pongTrainingDrill::IncreaseNumTries(count);
    const gdDrillCounterSpinData& config = *m_pCounterSpinConfig;

    const bool isOrdered = m_numTries <= kOrderedTries;
    if (isOrdered) {
        if (m_numTries >= 1) {
            m_spinGoal = kFirstGoals[m_numTries - 1];
        } else {
            rage_DebugLog("pongDrillCounterSpin::IncreaseNumTries() - not sure which spin to use on try [%d]", m_numTries);
        }
    } else if (RandomFraction() > config.m_probSameSpin) {
        m_spinGoal = RandomIndexExcept(SPIN_GOAL_COUNT, m_spinGoal);
    }

    const bool isAlongX = m_spinGoal == SPIN_X_NEGATIVE || m_spinGoal == SPIN_X_POSITIVE;
    const bool isGoalKnown = m_spinGoal >= 0 && m_spinGoal < SPIN_GOAL_COUNT;
    if (isGoalKnown || !isOrdered) {
        const bool useFirst = RandomFraction() < 0.5f;
        if (isAlongX) {
            m_secondarySpin = useFirst ? SPIN_Y_POSITIVE : SPIN_Y_NEGATIVE;
        } else {
            m_secondarySpin = useFirst ? SPIN_X_NEGATIVE : SPIN_X_POSITIVE;
        }
    }

    const float primary = isOrdered ? 1.0f : RandomInRange(config.m_minPrimarySpin, 1.0f);
    switch (m_spinGoal) {
    case SPIN_X_NEGATIVE: m_robotSpin[0] = -primary; break;
    case SPIN_X_POSITIVE: m_robotSpin[0] = primary; break;
    case SPIN_Y_POSITIVE: m_robotSpin[1] = primary; break;
    case SPIN_Y_NEGATIVE: m_robotSpin[1] = -primary; break;
    default:
        rage_DebugLog("pongDrillCounterSpin::IncreaseNumTries() - unknown spin type [%d]", m_spinGoal);
        break;
    }

    switch (m_secondarySpin) {
    case SPIN_X_NEGATIVE: m_robotSpin[0] = -(RandomFraction() * config.m_maxSecondaryTopBackSpin); break;
    case SPIN_X_POSITIVE: m_robotSpin[0] = RandomFraction() * config.m_maxSecondaryTopBackSpin; break;
    case SPIN_Y_POSITIVE: m_robotSpin[1] = RandomFraction() * config.m_maxSecondaryLeftRightSpin; break;
    case SPIN_Y_NEGATIVE: m_robotSpin[1] = -(RandomFraction() * config.m_maxSecondaryLeftRightSpin); break;
    default:
        rage_DebugLog("pongDrillCounterSpin::IncreaseNumTries() - unknown spin type [%d]", m_secondarySpin);
        break;
    }
    m_tryState = TRY_WAITING;
}

/** pongDrillCounterSpin::SetUpBallSpin @ 0x82111738 | size: 0x14 */
void pongDrillCounterSpin::SetUpBallSpin(pongBallHitData* pShot) {
    std::memcpy(&pShot->m_spinAxis, m_robotSpin, sizeof(m_robotSpin));
}

/** pongDrillCounterSpin::GetType @ 0x8210CD30 | size: 0x8 */
int pongDrillCounterSpin::GetType() {
    return DRILL_COUNTER_SPIN;
}

/** pongDrillCounterSpin::GetName @ 0x8210CD38 | size: 0xC */
const char* pongDrillCounterSpin::GetName() {
    return "Counter Spin";
}

/** pongDrillCounterSpin::IsTryCounting @ 0x8210CD48 | size: 0x1C */
bool pongDrillCounterSpin::IsTryCounting() {
    return m_tryState >= TRY_HIT;
}
