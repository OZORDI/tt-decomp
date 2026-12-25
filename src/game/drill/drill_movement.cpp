/**
 * drill_movement.cpp — movement drill
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/drill/drill_internal.hpp"

#include "game/match/pong_message_ids.hpp"
#include "game/player/pong_player_internal.hpp"
#include "game/data/gd_game_data.hpp"
#include "game/drill/practice_target.hpp"
#include "game/match/event_targets.hpp"
#include "ui/hud_training.hpp"
#include "rage/math/random.hpp"

namespace {

const float kTargetMargin = 0.05f;      // @ 0x820290F0  between a target and the edge of its area

/** Position of the player in training. */
const float* PlayerPosition() {
    return MatchSlots()->GetPlayerMatrix(0) + 12;
}

}  // namespace

/** pongDrillMovement::SetConfig @ 0x8210DAE0 | size: 0x64 */
void pongDrillMovement::SetConfig(gdTrainingDrillData* pConfig) {
    m_pConfig = pConfig;
    if (pConfig->IsType(TYPE_DRILL_MOVEMENT_DATA)) {
        m_pMovementConfig = static_cast<gdDrillMovementData*>(pConfig);
    }
}

/** pongDrillMovement::Reset @ 0x8210DB48 | size: 0x54 */
void pongDrillMovement::Reset() {
    pongTrainingDrill::Reset();
    m_isTimeUp = false;
    m_timeLeft = m_pMovementConfig->m_drillTime;
    m_targetSide = SIDE_NONE;
    m_targetHitTimer = 0.0f;
    m_isTimeLowShown = false;
}

/** pongDrillMovement::Begin @ 0x8210DBA0 | size: 0xA4 */
void pongDrillMovement::Begin() {
    pongTrainingDrill::Begin();
    g_pTrainingHud->ShowArrow(0);
    UpdateClock();
    g_pTrainingHud->SetTimeLow(false);
    HideReticle();
    g_pTableTargets->m_isOnTable = false;
}

/** pongDrillMovement::End @ 0x8210DC48 | size: 0x30 */
void pongDrillMovement::End(pongBallHitData* pShot) {
    pongTrainingDrill::End(pShot);
    g_pTrainingHud->ShowArrow(0);
}

/** pongDrillMovement::Update @ 0x8210DC78 | size: 0x210 */
void pongDrillMovement::Update(float seconds) {
    SendTimerEventWhenDue(seconds);
    if (m_isTimeUp) {
        return;
    }

    const float previousTime = m_timeLeft;
    m_timeLeft = previousTime - seconds;
    for (const float mark : kCountdown) {
        if (previousTime > mark && m_timeLeft <= mark) {
            SendDrillMessage(msgAudio::kTimerBeep);
            break;
        }
    }
    UpdateClock();
    if (m_timeLeft <= 0.0f) {
        m_timeLeft = 0.0f;
        m_isTimeUp = true;
        return;
    }

    if (m_targetHitTimer > 0.0f) {
        m_targetHitTimer -= seconds;
        if (m_targetHitTimer <= 0.0f) {
            m_targetHitTimer = 0.0f;
            IncreaseNumTries(1);
        }
    } else if (g_pTableTargets->Contains(m_pMovementConfig->m_detectRadius, PlayerPosition())) {
        m_numSuccesses++;
        PostGameMessagef(msgTraining::kTrySuccessful, kEventSendNow, "i", 1);
        m_targetHitTimer = m_pMovementConfig->m_targetHitTime;
        if (m_targetHitTimer <= 0.0f) {
            IncreaseNumTries(1);
        }
    }
}

/** pongDrillMovement::UpdateClock @ 0x8210E378 | size: 0x118 */
void pongDrillMovement::UpdateClock() {
    g_pTrainingHud->SetClock(m_timeLeft);
    if (!m_isTimeLowShown && m_timeLeft <= m_pMovementConfig->m_urgentTime) {
        g_pTrainingHud->SetTimeLow(true);
        m_isTimeLowShown = true;
    }
}

/** pongDrillMovement::IsFinished @ 0x8210DE88 | size: 0x38 */
bool pongDrillMovement::IsFinished(uint8_t* pPassed) {
    if (m_numTries >= m_pConfig->m_totalNumTries) {
        *pPassed = m_numSuccesses >= m_pConfig->m_minNumSuccesses;
    }
    return m_isTimeUp;
}

void pongDrillMovement::Process(const uint16_t* /*pEvent*/) {
}

/**
 * pongDrillMovement::IncreaseNumTries @ 0x8210DEC0 | size: 0x348
 *
 * Puts the next target on the side of the player that has more room: along x
 * at a random place, or along z at the end of the area. The axis of the last
 * target is used again one time in ten.
 */
void pongDrillMovement::IncreaseNumTries(int count) {
    pongTrainingDrill::IncreaseNumTries(count);
    if (m_numTries > m_pMovementConfig->m_totalNumTries) {
        g_pTableTargets->m_isVisible = false;
        m_isTimeUp = true;
        return;
    }

    vec3 areaMin;
    vec3 areaMax;
    g_pGameData->GetPlayerArea(0, &areaMin.x, &areaMax.x);
    const float x = PlayerPosition()[0];
    const float z = PlayerPosition()[2];

    float probabilityOfX = 0.5f;
    if (m_targetSide == SIDE_MIN_X || m_targetSide == SIDE_MAX_X) {
        probabilityOfX = 0.1f;
    } else if (m_targetSide == SIDE_MIN_Z || m_targetSide == SIDE_MAX_Z) {
        probabilityOfX = 0.9f;
    }

    const float radius = m_pMovementConfig->m_targetRadius;
    float minX = radius + areaMin.x + kTargetMargin;
    float maxX = areaMax.x - radius - kTargetMargin;
    const float minZ = radius + areaMin.z + kTargetMargin;
    const float maxZ = areaMax.z - radius - kTargetMargin;

    float target[4];
    if (g_random.GetFloat() < probabilityOfX) {
        if (areaMax.x - x > x - areaMin.x) {
            m_targetSide = SIDE_MAX_X;
            minX = radius + x + kTargetMargin;
        } else {
            m_targetSide = SIDE_MIN_X;
            maxX = x - radius - kTargetMargin;
        }
        target[0] = RandomInRange(minX, maxX);
        target[2] = minZ;
    } else {
        const bool useMinimum = z - areaMin.z > areaMax.z - z;
        m_targetSide = useMinimum ? SIDE_MIN_Z : SIDE_MAX_Z;
        target[0] = RandomInRange(minX, maxX);
        g_random.GetInt();  // the original picks from a range of length zero
        target[2] = useMinimum ? minZ : maxZ;
    }
    target[1] = m_pMovementConfig->m_verticalOffset;
    target[3] = radius;

    g_pTableTargets->m_wasHit = false;
    g_pTableTargets->m_isOnTable = false;
    g_pTableTargets->SetPosition(target);
    g_pTableTargets->m_isVisible = true;
}

/**
 * pongDrillMovement::UpdateRating @ 0x8210E208 | size: 0x16C
 *
 * The rating depends on the time left after the last target.
 */
void pongDrillMovement::UpdateRating(bool save) {
    const bool reachedAll = m_numSuccesses >= m_pMovementConfig->m_totalNumTries;
    if (reachedAll) {
        const float range = m_pMovementConfig->m_drillTime - m_pMovementConfig->m_highestRankTime;
        if (m_timeLeft >= range) {
            m_rating = 5;
        } else {
            const int rating = RoundToInt(std::floor(m_timeLeft / range * 5.0f));
            m_rating = rating < 1 ? 1 : rating;
        }
    } else if (m_timeLeft <= 0.0f) {
        m_rating = 0;
    }

    if (save) {
        SaveRatingIfBetter();
    }
}

/** pongDrillMovement::GetType @ 0x8210CAF8 | size: 0x8 */
int pongDrillMovement::GetType() {
    return DRILL_MOVEMENT;
}

/** pongDrillMovement::GetName @ 0x8210CBE0 | size: 0xC */
const char* pongDrillMovement::GetName() {
    return "Movement";
}

/** pongDrillMovement::IsTryOver @ 0x8210CBF0 | size: 0x8 */
bool pongDrillMovement::IsTryOver() {
    return m_isTimeUp;
}

bool pongDrillMovement::HasTableTargets() { return true; }      // @ 0x8210CBD0
bool pongDrillMovement::HasRobotShots() { return false; }       // @ 0x8210CAF8
bool pongDrillMovement::IsReticleEnabled() { return false; }    // @ 0x8210CAF8
bool pongDrillMovement::UsesBall() { return false; }            // @ 0x8210CAF8
