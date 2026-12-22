/**
 * ai_player_choice.cpp — Which shot the computer plays
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "ai_player.hpp"

#include "anim/pcr_swing.hpp"
#include "game/data/player_slots.hpp"
#include "game/pong_lerp_queue.hpp"

#include <cmath>

using namespace pongGuest;

extern float g_missSideLimit;               // @ 0x825C90BC  4.0

namespace {

/** Hit zones that are treated alike below; what they have in common is not established. */
bool IsZoneOfGroup(int32_t zone) {
    return zone == 8 || zone == 16 || zone == 2 || zone == 10 || zone == 3 || zone == 11;
}

bool HasTrackedColumn(int32_t slot) {
    const pongSyncByte* columns = MatchSlots()->TrackedColumns(slot);
    for (int i = 0; i < 3; ++i) {
        if (columns[i].m_value)
            return true;
    }
    return false;
}

bool IsServing(const pongPlayer* player) {
    return player->m_playMode == 4 || player->m_playMode == 2 || player->m_playMode == 3;
}

}  // namespace

/** aiPlayer::HasOpponentSpinPositiveX @ 0x821A0C58 | size: 0x50 (was pongPlayer_0C58_g) */
bool aiPlayer::HasOpponentSpinPositiveX() {
    return ShotEntry(g_currentInputSlot)->GetSpinDirection() == pongBallHitData::SPIN_POSITIVE_X;
}

/**
 * aiPlayer::ChooseShot @ 0x821A2968 | size: 0x1254 (was pongPlayer_2968_g)
 *
 * The aim is -1, 0 or 1 on both axes. m_unk765 says that the choice stands
 * until the next shot; m_unk518 and m_unk523 belong to CorrectAim.
 */
void aiPlayer::ChooseShot(float* aimX, float* aimY) {
    constexpr float kHardStrength = 60.0f;          // @ 0x825C4948
    constexpr float kSoftStrength = 0.083333336f;   // @ 0x82079BC0

    const int32_t slot = m_pPlayer->m_inputSlotIdx;
    const pongBallHitData* const shot = ShotEntry(g_currentInputSlot);
    const pongBallHitData* const ownShot = ShotEntry(slot);
    const float shotSpeed = shot->m_postHitSpeed;
    const vec3 position = PlayerPosition(slot);
    const float farDepth = __builtin_fmaf(TableDims()->m_extentZ, 0.5f, 0.5f);

    float ballX = 0.0f;
    if (!IsServing(m_pPlayer)) {
        gdBallPredictData* const path = ReadGuestPtr<gdBallPredictData>(g_pBallPredictManager, 0x14);
        ballX = path->m_queue.m_ring.m_count > 0
              ? BallPath_FindNearestDepth(path, m_catchPosition.z)->m_position.x
              : m_catchPosition.x;
    } else if (const pongPlayer* opponent = GetOpponent(m_pPlayer)) {
        const void* character = plrPlayerMgr_GetCharData(MatchSlots(), opponent->m_inputSlotIdx);
        if (FieldAt<float>(ReadGuestPtr<void>(character, 0x28), 0x18) >= 0.9f) {
            if (Happens(m_shortFactor)) {
                m_unk4F9 = 1;
            } else {
                if (NextRandomFraction() < 0.333f)
                    m_unk4F9 = 1;
                m_unk768 = 1;
            }
        }
    }
    const float opponentX = PlayerPosition(slot == 0 ? 1 : 0).x;
    const float otherSide = ballX < 0.0f ? 1.0f : -1.0f;
    const bool isBallAside = std::fabs(ballX) >= 0.6f;
    const bool isKicked = shot->m_kickPitchOffset > 5;

    const auto keepAim = [this] {
        m_unk523 = 1;
        m_unk518 = 1;
    };

    if (isKicked && IsBehindOrLevel()) {
        *aimY = -1.0f;
        m_pSpin->Clear();
        m_strengthY = 0.0f;
        m_strengthX = kHardStrength;
        m_pSpin->m_usePositiveY = 1;
        m_unk767 = 0;
        *aimX = otherSide;
        keepAim();
        m_unk765 = 1;
        if (std::fabs(opponentX) < 1.25f)
            m_unk768 = 1;
        return;
    }

    if (shot->m_swingType == 2) {
        m_pSpin->Clear();
        const pongBallHitData::SpinDirection spin = shot->GetSpinDirection();
        if (spin == pongBallHitData::SPIN_NEGATIVE_X)
            m_pSpin->m_usePositiveY = 1;
        else if (HasOpponentSpinPositiveX())
            m_pSpin->m_useNegativeY = 1;
        else if (spin == pongBallHitData::SPIN_POSITIVE_Y)
            m_pSpin->m_usePositiveX = 1;
        else if (spin == pongBallHitData::SPIN_NEGATIVE_Y)
            m_pSpin->m_useNegativeX = 1;
        m_unk767 = 0;
        m_unk523 = 0;
        m_unk518 = 0;
        m_unk765 = 1;
        return;
    }

    const bool isOpponentAside = std::fabs(opponentX) > 0.8f && opponentX * ballX > 0.0f;
    const bool isOpponentFarAside = std::fabs(opponentX) >= 1.25f;
    if ((isOpponentAside || isOpponentFarAside) && shotSpeed >= 7.5f) {
        *aimY = 0.0f;
        *aimX = 0.0f;
        PlanKillShot(aimX);
        m_unk765 = 1;
        return;
    }
    if (shotSpeed > 10.0f && IsZoneOfGroup(ownShot->m_hitZone)) {
        m_unk765 = 1;
        *aimX = 0.0f;
        *aimY = 1.0f;
        return;
    }

    if (IsZoneOfGroup(ownShot->m_hitZone) && std::fabs(ballX) >= 0.25f) {
        *aimY = 0.0f;
        *aimX = 0.0f;
        m_pPlayer->m_unk1862 = 0;
        m_pSpin->Clear();
        keepAim();
        if ((isOpponentAside && shotSpeed >= 8.5f) || isOpponentFarAside) {
            m_strengthY = 0.0f;
            m_strengthX = kHardStrength;
            m_pSpin->m_usePositiveY = 1;
            GetSideAwayFromOpponent(aimX, 0.0f);
        } else if ((position.x < 1.25f || NextRandomFraction() < 0.8f) && !IsBehindOrLevel()) {
            m_strengthY = 0.0f;
            m_strengthX = kHardStrength;
            *aimX = otherSide;
            SetSideSpin(otherSide);
        } else if (!IsBehindOrLevel()) {
            *aimX = 0.0f;
            m_pSpin->m_useNegativeY = 1;
        } else if (Happens(0.75f)) {
            m_strengthY = 0.0f;
            *aimX = 0.0f;
            m_strengthX = kSoftStrength;
            m_pSpin->m_useNegativeY = 1;
        } else {
            m_strengthY = 0.0f;
            m_strengthX = kSoftStrength;
            *aimX = otherSide;
            SetSideSpin(otherSide);
        }
        m_unk765 = 1;
        return;
    }

    if (m_unk768 && (isBallAside || std::fabs(position.z) >= farDepth || IsServing(m_pPlayer)) && !isKicked) {
        *aimY = 0.0f;
        *aimX = 0.0f;
        m_pSpin->Clear();
        const float random = NextRandomFraction();
        *aimX = otherSide;
        SetSideSpin(*aimX);
        if (position.x < farDepth && random <= m_shortFactor) {
            PlanShortShot(aimY);
            m_unk765 = 1;
            keepAim();
            return;
        }

        const bool hasPositiveX = HasOpponentSpinPositiveX();
        const int32_t zone = ownShot->m_hitZone;
        const bool isSafeZone = zone == 14 || zone == 6 || IsZoneOfGroup(zone);
        if ((!hasPositiveX && !isSafeZone) || IsServing(m_pPlayer)) {
            *aimY = -1.0f;
            m_unk767 = 1;
            if (IsBehindOrLevel()) {
                if (Happens(0.1f) || HasTrackedColumn(m_pPlayer->m_inputSlotIdx)) {
                    PlanKillShot(aimX);
                    if (Happens(0.75f)) {
                        PlanKillShot(aimX);
                        *aimX = otherSide;
                    }
                } else {
                    SetMeterUse(true);
                }
            } else if (Happens(0.25f)) {
                SetMeterUse(true);
            }
        } else if (hasPositiveX) {
            m_unk765 = 1;
            const bool isBold = Happens(0.1f);
            const bool isBoldWithColumn = Happens(0.2f);
            if (isBold || (HasTrackedColumn(m_pPlayer->m_inputSlotIdx) && isBoldWithColumn)) {
                *aimY = 1.0f;
                m_unk767 = 0;
                PlanKillShot(aimX);
            } else {
                *aimY = 0.0f;
                m_unk767 = 0;
                m_pSpin->m_useNegativeY = 1;
            }
        } else {
            *aimY = 0.0f;
            m_unk767 = 0;
            m_unk765 = 1;
        }
        keepAim();
        return;
    }

    if (HasOpponentSpinPositiveX() && !isKicked) {
        *aimY = 0.0f;
        *aimX = 0.0f;
        if (Happens(0.25f)) {
            m_pSpin->Clear();
            GetSideAwayFromOpponent(aimX, 0.0f);
            SetSideSpin(*aimX);
            m_pSpin->m_useNegativeY = 1;
            return;
        }
        if (Happens(m_shortFactor)) {
            *aimY = 0.0f;
            *aimX = 0.0f;
            m_pSpin->Clear();
            GetSideAwayFromOpponent(aimX, 0.0f);
            PlanShortShot(aimY);
            m_pSpin->m_useNegativeY = 1;
            m_unk765 = 1;
            return;
        }
        m_pSpin->Clear();
        if (Happens(0.6667f)) {
            *aimX = otherSide;
            SetSideSpin(otherSide);
            m_unk767 = 0;
            *aimY = 0.0f;
            keepAim();
            m_pSpin->m_useNegativeY = 1;
            if (Happens(0.25f))
                SetMeterUse(true);
        } else {
            PlanKillShot(aimX);
            if (Happens(0.75f))
                *aimX = otherSide;
        }
        m_unk765 = 1;
        return;
    }

    if (!IsBehindOrLevel() || !isBallAside)
        return;
    if (Happens(0.33333f) || shotSpeed >= 10.0f) {
        *aimY = 0.0f;
        *aimX = 0.0f;
        PlanKillShot(aimX);
        *aimX = otherSide;
        m_unk765 = 1;
    }
}

/**
 * aiPlayer::PrepareShot @ 0x821A1460 | size: 0x13F8 (was pongPlayer_InitActionState)
 *
 * Before a swing: decides by chance about the meter, the aim, the spin and the
 * strength. The settings of the difficulty are the chances. An intelligent
 * computer lets ChooseShot have the last word.
 */
void aiPlayer::PrepareShot() {
    static_cast<pongSwingTracker*>(m_pPlayer->m_pSwingTracker)->ResetTrackingState();
    m_pSpin->Clear();
    m_unk718 = 1.0f;
    m_serveMeterTarget = 90.0f;
    m_serveChargeTarget = 0.6f;
    m_isAimFinal = 0;
    m_unk758 = 0;
    m_unk521 = 0;
    m_isAimHeld = 0;
    m_isShotPlanned = 0;
    m_unk765 = 0;
    m_unk766 = 0;
    m_unk767 = 0;
    m_unk768 = 0;

    const int32_t slot = m_pPlayer->m_inputSlotIdx;
    const float positionX = PlayerPosition(slot).x;
    const float opponentX = PlayerPosition(slot == 0 ? 1 : 0).x;
    if (GetLead() <= 2)
        m_unk718 = 0.1f;
    float x = 0.0f;
    float y = 0.0f;

    const gdaiDataMgr* const data = AiData();
    const gdaiSkillStats* const stats = AiSkillStats(data);
    const float worstPrecision = stats ? stats->m_worstPrecision : 0.0f;
    const float imprecision = 1.0f - data->GetPrecision() + 0.025f;
    m_aimHoldTime = 0.0f;
    NextRandomFraction();
    m_aimHoldLimit = static_cast<float>(g_prngState[0] & 0x7FFFFF) * worstPrecision * imprecision * 1.1920929e-07f;
    m_unk518 = Happens(data->GetUseTouch());
    m_unk523 = Happens(data->GetAimForEdge());
    m_unk766 = Happens(m_unk730 * m_unk718);

    // The focus meter and the strength.
    const float meter = m_pPlayer->m_focusMeter * 0.001f;
    const bool isAwareOfMeter = Happens(data->GetMeterLogicAwareness());
    if (!IsServing(m_pPlayer))
        m_unk750 = 0;
    m_strengthY = 0.0f;
    m_strengthX = 0.083333336f;
    const bool isServe = (ShotEntry(slot)->m_flags & pongBallHitData::kFlagServe) != 0;
    const pongBallHitData* const shot = ShotEntry(g_currentInputSlot);
    const bool isKicked = shot->m_kickPitchOffset > 5;
    const bool hasColumn = MatchSlots()->TrackedColumns(slot)[2].m_value != 0;
    const bool avoidsShortShot = Happens(m_unk4B8 * (hasColumn ? 1.25f : 1.0f));
    const bool countersNegativeX = Happens(m_unk4B4 * (hasColumn ? 0.75f : 1.0f));
    const bool wantsCharge = NextRandomFraction() < data->GetCharging();
    bool isCharging = wantsCharge;
    if (isAwareOfMeter && !isServe) {
        bool isFocusShot = false;
        if (Happens(data->GetDoFocusShot())) {
            SetMeterUse(true);
            isCharging = true;
            isFocusShot = true;
        }
        if (Happens(data->GetChargeMeter()))
            isCharging = true;
        const float minimumMeter = __builtin_fmaf(m_unk4B8, 0.5f, 0.25f);
        const pongPlayer* opponent = GetOpponent(m_pPlayer);
        const bool isOpponentAhead = opponent && opponent->m_unk1888 > m_pPlayer->m_unk1888;
        const float secondX = PlayerPosition(1).x;      // of slot 1, whichever player this is
        const bool isSecondAside = secondX < -0.25f || secondX > 0.25f;
        if (isFocusShot && (meter < minimumMeter || isOpponentAhead || isKicked || !isSecondAside
                            || shot->m_swingType == 3))
            SetMeterUse(false);
    } else {
        SetMeterUse(false);
    }

    // The aim and the spin.
    m_unk768 = Happens(m_wideFactor * data->GetAttackWide());
    if (m_unk768) {
        PlanSpinShot(&x);
    } else {
        const float openSide = m_openSideFactor * data->GetAttackOpenSide();
        const float targetCounter = m_targetCounterFactor * data->GetUseTargetCounter();
        const float mixUp = m_mixUpFactor * data->GetMixUpTargets();
        const float weakSide = m_weakSideFactor * data->GetAttackWeakSide();
        const float choice = NextRandomFraction();
        if (Happens(data->GetShotSelectionAwareness())) {
            if (choice <= openSide) {
                GetSideAwayFromOpponent(&x, 0.0f);
            } else if (choice <= targetCounter + openSide) {
                if (HasOpponentSpinPositiveX()) {
                    if (Happens(data->GetAttackWide())) {
                        PlanSpinShot(&x);
                        y = 1.0f;
                    }
                } else if (shot->GetSpinDirection() == pongBallHitData::SPIN_POSITIVE_Y) {
                    x = -1.0f;
                } else if (shot->GetSpinDirection() == pongBallHitData::SPIN_NEGATIVE_Y) {
                    x = 1.0f;
                }
            } else if (choice <= mixUp + targetCounter + openSide) {
                GetRandomAim(&x, &y);
            } else if (choice <= weakSide + mixUp + targetCounter + openSide) {
                x = PlayerPosition(m_pPlayer->m_inputSlotIdx == 0 ? 1 : 0).x < 0.0f ? 1.0f : -1.0f;
            } else {
                GetSideAwayFromOpponent(&x, 0.0f);
            }

            if (Happens(m_longFactor * data->GetAttackLong()))
                y = 1.0f;

            const float shortChance = data->GetAttackShort() * m_shortFactor;
            const float random = NextRandomFraction();
            const bool isShort = random <= data->GetAttackShort();
            const bool isSurelyShort = random <= shortChance && !isKicked;
            const float ownZ = std::fabs(PlayerPosition(m_pPlayer->m_inputSlotIdx).z);
            const float opponentZ = std::fabs(PlayerPosition(m_pPlayer->m_inputSlotIdx == 0 ? 1 : 0).z);
            if (isShort) {
                if (IsServing(m_pPlayer) && isSurelyShort)
                    m_unk4F9 = 1;
                if (Happens(m_shortFactor)) {
                    // Only with the opponent far behind the table and the player close to it.
                    constexpr float kCloseZ = 2.5f;
                    if (!isServe && opponentZ > 3.5f && ownZ < kCloseZ) {
                        if (!isKicked || !avoidsShortShot)
                            PlanShortShot(&y);
                    } else if (opponentZ > g_missSideLimit && ownZ < kCloseZ) {
                        PlanShortShot(&y);
                    }
                }
                if (isSurelyShort)
                    PlanShortShot(&y);
            }

            if (Happens(m_spinCounterFactor * data->GetUseSpinCounter())) {
                if (wantsCharge)
                    isCharging = true;
                if (shot->GetSpinDirection() == pongBallHitData::SPIN_NEGATIVE_X && countersNegativeX)
                    m_pSpin->m_usePositiveY = 1;
                else if (HasOpponentSpinPositiveX())
                    m_pSpin->m_useNegativeY = 1;
                else if (shot->GetSpinDirection() == pongBallHitData::SPIN_POSITIVE_Y)
                    m_pSpin->m_usePositiveX = 1;
                else if (shot->GetSpinDirection() == pongBallHitData::SPIN_NEGATIVE_Y)
                    m_pSpin->m_useNegativeX = 1;
            } else {
                m_pSpin->Choose();
            }
        }
        if (m_pSpin->m_usePositiveY && !m_unk758)
            y = ClampToRange(y, 0.0f, 1.0f);
    }

    if (IsServing(m_pPlayer))
        SetMeterUse(false);
    if (isCharging) {
        m_strengthY = 0.0f;
        m_strengthX = 60.0f;
    }
    x = ClampToRange(x, -1.0f, 1.0f);
    y = ClampToRange(y, -1.0f, 1.0f);
    if (m_unk750 > 0) {
        m_pSpin->Clear();
        m_pSpin->Choose();
        GetRandomAim(&x, &y);
    }
    const float random = NextRandomFraction();
    if (!m_unk758) {
        if (random <= data->GetDefendSoftShot() && shot->m_swingType == 3)
            y = 1.0f;
        if (Happens(data->GetUseTargetCounter()) && HasOpponentSpinPositiveX())
            y = 1.0f;
    }
    if (Happens(data->GetMixUpTargets()) && x == 0.0f)
        x = NextRandomFraction() > 0.5f ? 1.0f : -1.0f;
    if ((std::fabs(opponentX) >= 0.75f && positionX * opponentX > 0.0f) || std::fabs(opponentX) >= 1.25f) {
        if (Happens(data->GetUseKillShot()))
            PlanKillShot(&x);
    }
    if (Happens(data->GetIntelligence()))
        ChooseShot(&x, &y);
    m_pSpin->Choose();
    SetAim(x, y);

    // How far from the net CorrectAim keeps the target.
    if (m_unk758)
        m_unk714 = Happens(m_unk72C) ? 0.125f : 0.2f;
    else
        m_unk714 = m_unk767 ? 0.275f : 0.2f;

    if (!IsServing(m_pPlayer))
        return;
    m_serveMeterTarget = 90.0f;
    if (m_unk750 > 0) {
        m_serveChargeTarget = 0.6f;
    } else if (m_unk4F9) {
        m_serveChargeTarget = 0.0f;
        m_serveMeterTarget = 25.0f;
    } else {
        const bool isGood = Happens(data->GetIntelligence());
        m_serveChargeTarget = 0.85f;
        if (isGood)
            return;
        NextRandomFraction();
        m_serveMeterTarget = static_cast<float>(g_prngState[0] & 0x7FFFFF) * m_serveMeterTarget * 1.1920929e-07f;
        NextRandomFraction();
        m_serveChargeTarget = static_cast<float>(g_prngState[0] & 0x7FFFFF) * m_serveChargeTarget * 1.1920929e-07f;
    }
}
