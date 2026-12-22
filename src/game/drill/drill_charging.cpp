/**
 * drill_charging.cpp — charging drill
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/drill/drill_internal.hpp"

extern bool game_4648(const void* player);     // @ 0x82194648  true while the player charges a shot; not decompiled

namespace {

const float kFullCharge = 100.0f;       // @ 0x8202D118
const float kCountdown[] = {5.0f, 4.0f, 3.0f, 2.0f, 1.0f};

int ToPercent(float charge) {
    const int percent = RoundToInt(charge);
    return percent < 0 ? 0 : percent > 100 ? 100 : percent;
}

}  // namespace

/** pongDrillCharging::SetConfig @ 0x8210F600 | size: 0x64 */
void pongDrillCharging::SetConfig(gdTrainingDrillData* pConfig) {
    m_pConfig = pConfig;
    if (pConfig->IsType(TYPE_DRILL_CHARGING_DATA)) {
        m_pChargingConfig = static_cast<gdDrillChargingData*>(pConfig);
    }
}

/** pongDrillCharging::Reset @ 0x8210F668 | size: 0x58 */
void pongDrillCharging::Reset() {
    pongTrainingDrill::Reset();
    m_timeLeft = m_pChargingConfig->m_drillTime;
    m_fullCharges = 0;
    m_pendingCharge = 0.0f;
    m_isTimeLowShown = false;
    m_charge = 0.0f;
    m_tryState = TRY_WAITING;
}

/** pongDrillCharging::Begin @ 0x8210F6C0 | size: 0x58 */
void pongDrillCharging::Begin() {
    pongTrainingDrill::Begin();
    UpdateClock();
    TrainingHud_SetTimeLow(*g_pTrainingHud, false);
    TrainingHud_SetFullCharges(*g_pTrainingHud, m_fullCharges);
}

/** pongDrillCharging::Update @ 0x8210F718 | size: 0x304 */
void pongDrillCharging::Update(float seconds) {
    SendTimerEventWhenDue(seconds);

    const float previousTime = m_timeLeft;
    m_timeLeft = previousTime - seconds;
    for (const float mark : kCountdown) {
        if (previousTime > mark && m_timeLeft <= mark) {
            SendDrillMessage(MESSAGE_COUNTDOWN);
            break;
        }
    }
    UpdateClock();
    if (m_timeLeft <= 0.0f) {
        m_timeLeft = 0.0f;
        return;
    }

    const drillPlayerView* const player = ActivePlayer();
    if (!IsFocusHit(LastHit(player->m_playerIndex)) && game_4648(player)) {
        m_pendingCharge = m_pChargingConfig->m_chargePerFrame + m_pendingCharge;
    }

    TrainingHud_SetValue(*g_pTrainingHud, "charge_meter", ToPercent(m_charge));
    TrainingHud_SetValue(*g_pTrainingHud, "ghost_meter", ToPercent(m_pendingCharge));
}

/** pongDrillCharging::UpdateClock @ 0x82110060 | size: 0x118 */
void pongDrillCharging::UpdateClock() {
    TrainingHud_SetClock(*g_pTrainingHud, m_timeLeft);
    if (!m_isTimeLowShown && m_timeLeft <= m_pChargingConfig->m_urgentTime) {
        TrainingHud_SetTimeLow(*g_pTrainingHud, true);
        m_isTimeLowShown = true;
    }
}

/** pongDrillCharging::IsFinished @ 0x8210FA20 | size: 0x48 */
bool pongDrillCharging::IsFinished(uint8_t* pPassed) {
    if (!(m_timeLeft <= 0.0f)) {
        return false;
    }
    *pPassed = m_fullCharges >= m_pChargingConfig->m_minNumFullCharges;
    return true;
}

/**
 * pongDrillCharging::Process @ 0x8210FA68 | size: 0x204
 *
 * A miss also takes back what was charged for the shot.
 */
void pongDrillCharging::Process(const uint16_t* pEvent) {
    if (*pEvent == EVENT_SHOW_TRIES) {
        return;
    }
    const bool wasMissReported = m_isMissReported;
    ProcessShotEvent(pEvent, m_tryState, true, false);
    if (m_isMissReported && !wasMissReported) {
        m_pendingCharge = m_charge;
    }
}

/** pongDrillCharging::IncreaseNumTries @ 0x8210FC70 | size: 0x3C */
void pongDrillCharging::IncreaseNumTries(int count) {
    pongTrainingDrill::IncreaseNumTries(count);
    m_pendingCharge = m_charge;
    m_tryState = TRY_WAITING;
}

/** pongDrillCharging::GetPostPointDelay @ 0x8210FCB0 | size: 0x24 */
float pongDrillCharging::GetPostPointDelay() {
    return m_timeLeft <= 0.0f ? 0.0f : m_pConfig->m_postPointDelay;
}

/** pongDrillCharging::IncreaseNumSuccesses @ 0x8210FCD8 | size: 0x1FC. Banks what was charged for the shot. */
void pongDrillCharging::IncreaseNumSuccesses(int count) {
    const int previousFullCharges = m_fullCharges;
    m_charge = m_pendingCharge;
    m_numSuccesses += count;

    if (m_pChargingConfig->m_chargeValCarriesOver) {
        while (m_charge >= kFullCharge) {
            m_charge -= kFullCharge;
            m_pendingCharge = m_charge;
            m_fullCharges++;
            TrainingHud_SetFullCharges(*g_pTrainingHud, m_fullCharges);
        }
    } else if (ToPercent(m_charge) == 100) {
        m_pendingCharge = 0.0f;
        m_charge = 0.0f;
        m_fullCharges = previousFullCharges + 1;
        TrainingHud_SetFullCharges(*g_pTrainingHud, m_fullCharges);
    }

    const bool reachedFullCharge = previousFullCharges < m_fullCharges;
    if (reachedFullCharge) {
        PostGameMessagef(MESSAGE_FULL_CHARGE, kSendNow | 1, "i", 0);
    }
    PostGameMessagef(MESSAGE_SUCCESS, kSendNow, "i", reachedFullCharge ? 0 : 1);
}

/** pongDrillCharging::UpdateRating @ 0x8210FED8 | size: 0x184 */
void pongDrillCharging::UpdateRating(bool save) {
    const int required = m_pChargingConfig->m_minNumFullCharges;
    const int highest = m_pChargingConfig->m_hiRankNumFullCharges;
    if (m_fullCharges < required) {
        m_rating = 0;
    } else if (highest == required || m_fullCharges >= highest) {
        m_rating = 5;
    } else {
        const float fraction =
            static_cast<float>(m_fullCharges - required) / static_cast<float>(highest - required);
        const int rating = RoundToInt(std::ceil(fraction * 5.0f));
        m_rating = rating < 1 ? 1 : rating > 4 ? 4 : rating;
    }

    if (save) {
        SaveRatingIfBetter();
    }
}

/** pongDrillCharging::GetType @ 0x8210CCA8 | size: 0x8 */
int pongDrillCharging::GetType() {
    return DRILL_CHARGING;
}

/** pongDrillCharging::GetName @ 0x8210CCB0 | size: 0xC */
const char* pongDrillCharging::GetName() {
    return "Charging";
}

/** pongDrillCharging::IsTryCounting @ 0x8210CCC0 | size: 0x1C */
bool pongDrillCharging::IsTryCounting() {
    return m_tryState >= TRY_HIT;
}
