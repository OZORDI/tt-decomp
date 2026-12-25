/**
 * ai_player_aim.cpp — How the computer aims and which spin it uses
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "ai_player.hpp"
#include "game/camera/pong_camera.hpp"

#include <cmath>

using namespace pongGuest;

/** aiPlayer::SetMeterUse @ 0x821A0CA8 | size: 0x268 (was pongPlayer_0CA8_g). Whether the next shot uses the focus meter. */
void aiPlayer::SetMeterUse(bool isWanted) {
    uint8_t& isFocusShot = ShotEntry(m_pPlayer->m_inputSlotIdx)->m_isFocusShot;
    if (!isWanted) {
        isFocusShot = 0;
        m_pPlayer->m_swingLogic.m_isItzActivated = 0;
        return;
    }
    const float meter = m_pPlayer->m_swingLogic.m_focusMeter.m_value * 0.001f;
    if (IsBehindOrLevel()) {
        const float random = NextRandomFraction();
        if (random <= AiData()->GetIntelligence() && meter <= 0.125f
            && MatchSlots()->m_onFire[m_pPlayer->m_inputSlotIdx][2].m_isSet == 0) {
            isFocusShot = 0;
            m_pPlayer->m_swingLogic.m_isItzActivated = 0;
            return;
        }
    }
    isFocusShot = !(IsBehindOrLevel() && ShotEntry(m_pPlayer->m_inputSlotIdx)->m_kickPitchOffset > 5);
    m_pPlayer->m_swingLogic.m_isItzActivated = 1;
}

/**
 * aiPlayer::GetSideAwayFromOpponent @ 0x821A0F10 | size: 0xB8 (was pongPlayer_0F10_g)
 *
 * -1 when the opponent is at or above X = 0, else 1. Leaves the output alone
 * while the opponent is inside the dead zone.
 */
void aiPlayer::GetSideAwayFromOpponent(float* outX, float deadZone) const {
    const float x = PlayerPosition(m_pPlayer->m_inputSlotIdx == 0 ? 1 : 0).x;
    if (!(std::fabs(x) >= deadZone))
        return;
    *outX = x >= 0.0f ? -1.0f : 1.0f;
}

/**
 * aiPlayer::SetSideSpin @ 0x821A0FC8 | size: 0xF8 (was pongPlayer_0FC8_g)
 *
 * Spin to the side that the shot is aimed at. The sides are swapped at the far
 * end and with pongMatchConfig +5.
 */
void aiPlayer::SetSideSpin(float aimX) {
    const uint8_t side = MatchSlots()->m_bFarSide[m_pPlayer->m_inputSlotIdx];
    const bool isNegative = aimX < 0.0f;
    bool usePositiveX;
    if (static_cast<const ActiveCamera*>(g_pActiveCamera)->m_isCameraPosZ != side)
        usePositiveX = side ? !isNegative : isNegative;
    else
        usePositiveX = side ? isNegative : !isNegative;
    if (usePositiveX)
        m_pSpin->m_usePositiveX = 1;
    else
        m_pSpin->m_useNegativeX = 1;
}

/** aiPlayer::PlanSpinShot @ 0x821A10C0 | size: 0x148 (was pongPlayer_10C0_g). Aims away from the opponent, with side spin. */
void aiPlayer::PlanSpinShot(float* aimX) {
    GetSideAwayFromOpponent(aimX, 0.0f);
    SetSideSpin(*aimX);
    const float chance = m_combineSpinFactor * AiData()->GetCombineSpin();
    if (Happens(chance)) {
        const float negative = m_pSpin->m_chanceNegativeY;
        const float total = m_pSpin->m_chancePositiveY + negative;
        if (Happens(negative / total))
            m_pSpin->m_useNegativeY = 1;
        else
            m_pSpin->m_usePositiveY = 1;
    }
}

/**
 * aiPlayer::PlanShortShot @ 0x821A1208 | size: 0x120 (was pongPlayer_1208_g)
 *
 * Aims at the net after a slow ball that came near the player, or a high one.
 */
void aiPlayer::PlanShortShot(float* aimY) {
    if (!GetOpponent(m_pPlayer))
        return;
    const pongBallHitData* shot = ShotEntry(g_currentInputSlot);
    const float distance = PlayerPosition(m_pPlayer->m_inputSlotIdx).x - shot->m_worldTargetPos.x;
    if (!(std::fabs(distance) <= 0.5f && shot->m_postHitSpeed < 9.0f) && !(shot->m_kickPitchOffset > 5))
        return;
    SetMeterUse(false);
    m_pPlayer->m_swingLogic.m_isSoftShot = 1;
    m_softShotForce = 0.75f;
    m_isShortShotPlanned = 1;
    *aimY = -1.0f;
}

/** aiPlayer::PlanShot @ 0x821A1328 | size: 0x138 (was pongPlayer_1328_g) */
void aiPlayer::PlanShot() {
    if (m_isShotChosen && !IsBehindOrLevel())
        return;
    float aimX = m_aimX;
    float aimY = m_aimY;
    const float random = NextRandomFraction();
    if (random <= AiData()->GetIntelligence())
        ChooseShot(&aimX, &aimY);
    m_pSpin->Choose();
    SetAim(aimX, aimY);
    m_isShotPlanned = 1;
}

/** aiPlayer::PlanKillShot @ 0x821A2858 | size: 0x110 (was pongPlayer_2858_g) */
void aiPlayer::PlanKillShot(float* aimX) {
    const float random = NextRandomFraction();
    const bool isWide = random <= m_wideFactor * AiData()->GetAttackWide();
    m_pPlayer->m_swingLogic.m_isSoftShot = 0;
    m_pSpin->Clear();
    GetSideAwayFromOpponent(aimX, 0.0f);
    m_strengthY = 0.0f;
    m_strengthX = 60.0f;
    SetMeterUse(true);
    m_aimsForEdge = 1;
    m_usesTouch = 1;
    if (isWide)
        SetSideSpin(*aimX);
    m_pSpin->m_usePositiveY = 1;
}

/**
 * aiPlayer::SetAim @ 0x821A3BC0 | size: 0x110 (was pongPlayer_3BC0_g)
 *
 * The directions are numbered clockwise: 1 far, 3 right, 5 near, 7 left; 0 is
 * none. X counts from the near end of the table.
 */
void aiPlayer::SetAim(float x, float y) {
    m_aimX = x;
    m_aimY = y;
    if (!MatchSlots()->m_bFarSide[m_pPlayer->m_inputSlotIdx])
        x *= -1.0f;
    if (m_isAimFinal)
        return;
    if (x > 0.0f && y > 0.0f)
        m_aimDirection = 2;
    else if (x > 0.0f && y == 0.0f)
        m_aimDirection = 3;
    else if (x > 0.0f && y < 0.0f)
        m_aimDirection = 4;
    else if (x == 0.0f && y > 0.0f)
        m_aimDirection = 1;
    else if (x == 0.0f && y < 0.0f)
        m_aimDirection = 5;
    else if (x < 0.0f && y < 0.0f)
        m_aimDirection = 6;
    else if (x < 0.0f && y == 0.0f)
        m_aimDirection = 7;
    else if (x < 0.0f && y > 0.0f)
        m_aimDirection = 8;
    else
        m_aimDirection = 0;
}

/**
 * aiPlayer::GetRandomAim @ 0x821A3CD0 | size: 0x150 (was pongPlayer_3CD0_g)
 *
 * 0, 1 or -1 on both axes with the same chances; the first two random numbers
 * are not used.
 */
void aiPlayer::GetRandomAim(float* outX, float* outY) const {
    NextRandomFraction();
    NextRandomFraction();
    const float randomX = NextRandomFraction();
    const float randomY = NextRandomFraction();
    const auto choose = [](float random) {
        if (random < 0.3333f)
            return 0.0f;
        return random >= 0.333f && random < 0.667f ? 1.0f : -1.0f;
    };
    *outX = choose(randomX);
    *outY = choose(randomY);
}

/** aiPlayer::MixUpAim @ 0x821A4870 | size: 0x178 (was pongPlayer_4870_g) */
void aiPlayer::MixUpAim() {
    float x = m_aimX;
    float y = m_aimY;
    m_isAimFinal = 0;
    const float random = NextRandomFraction();
    const bool attacksOpenSide = random <= AiData()->GetAttackOpenSide();
    const int32_t zone = ShotEntry(m_pPlayer->m_inputSlotIdx)->m_hitZone;
    if ((!m_attacksWide || zone == 4 || zone == 12) && attacksOpenSide) {
        GetSideAwayFromOpponent(&x, 0.2f);
        if (x != 0.0f)
            SetAim(x, y);
    }
    if (m_serveLetCount > 0) {
        GetRandomAim(&x, &y);
        SetAim(x, y);
    }
}

/**
 * aiPlayer::CorrectAim @ 0x821A5078 | size: 0x2B0 (was pongPlayer_5078_g)
 *
 * During the swing the target moves with the stick. The computer lets go near
 * the edge of the table, and pushes back when the target is beyond it.
 */
void aiPlayer::CorrectAim() {
    const int32_t slot = m_pPlayer->m_inputSlotIdx;
    const vec3 target = ShotEntry(slot)->m_worldTargetPos;
    const float scale = m_isAimHeld ? 0.975f : m_aimsNearEdge ? 0.985f : 0.98f;
    const float beyondX = -__builtin_fmaf(TableDims()->m_extentX * 0.5f, scale, -std::fabs(target.x));
    const float beyondZ = -__builtin_fmaf(TableDims()->m_extentZ * 0.5f, scale, -std::fabs(target.z));
    const float beyondNet = std::fabs(target.z) - m_minNetDistance;
    if (!m_isAimHeld) {
        const auto* tracker = m_pPlayer->m_pSwingTracker;
        if (tracker && tracker->m_isTargetOutside)
            m_isAimHeld = 1;
    }

    if (!m_isAimFinal && !m_isAimHeld) {
        if (!m_aimsForEdge) {
            if (!(beyondX < 0.0f) || !(beyondZ < 0.0f))
                return;
            if (std::fabs(beyondX) < 0.2f || std::fabs(beyondZ) < 0.2f || std::fabs(beyondNet) < 0.3f) {
                m_isAimFinal = 1;
                m_aimDirection = 0;
            }
            return;
        }
        if (!m_usesTouch)
            return;
        if (!(beyondX >= 0.0f) && !(beyondZ >= 0.0f) && !(beyondNet <= 0.0f))
            return;
        if (!m_pPlayer->m_isAimingSwing)
            return;
        m_aimHoldTime = g_timeManager.m_realFrameTime + m_aimHoldTime;
        if (!(m_aimHoldTime > m_aimHoldLimit))
            return;
        if (m_isShortShotPlanned || ShotEntry(slot)->m_isAimPushed) {
            m_isAimFinal = 1;
            m_isAimStopped = 1;
            m_aimDirection = 0;
        }
        m_aimHoldTime = 0.0f;
        return;
    }

    if (m_isAimHeld && m_usesTouch && !m_isAimFinal) {
        float x = m_aimX;
        float y = m_aimY;
        if (beyondX > 0.0f)
            x = target.x < 0.0f ? 1.0f : -1.0f;
        if (beyondZ > 0.0f)
            y = -1.0f;
        SetAim(x, y);
    }
}

/**
 * aiSpin::Choose @ 0x821A66A8 | size: 0x218 (was pongPlayer_66A8_g)
 *
 * Without a wish, one direction by chance. At most one of the two directions of
 * each axis is used.
 */
void aiSpin::Choose() {
    if (m_isChosen)
        return;
    for (float& press : m_presses)
        press = 0.0f;
    for (aiChance& chance : m_reservedChances)
        chance.m_value = ClampToRange(chance.m_value, 0.0f, chance.m_maximum);

    if (!m_usePositiveY && !m_useNegativeY && !m_usePositiveX && !m_useNegativeX) {
        float total = m_chancePositiveY + m_chanceNegativeY + m_chanceNegativeX + m_chancePositiveX;
        const float random = NextRandomFraction();
        if (total == 0.0f)
            total = 1.0f;
        const float scale = 1.0f / total;
        const float positiveY = scale * m_chancePositiveY;
        const float negativeY = scale * m_chanceNegativeY;
        const float negativeX = scale * m_chanceNegativeX;
        if (random <= positiveY)
            m_usePositiveY = 1;
        else if (random <= negativeY + positiveY)
            m_useNegativeY = 1;
        else if (random <= negativeX + negativeY + positiveY)
            m_useNegativeX = 1;
        else if (random <= __builtin_fmaf(scale, m_chancePositiveX, negativeX) + negativeY + positiveY)
            m_usePositiveX = 1;
        else
            m_usePositiveY = 1;
    }

    if (m_usePositiveY)
        m_presses[0] = 1.0f;
    else if (m_useNegativeY)
        m_presses[1] = 1.0f;
    if (m_useNegativeX)
        m_presses[2] = 1.0f;
    else if (m_usePositiveX)
        m_presses[3] = 1.0f;
    m_isChosen = 1;
}
