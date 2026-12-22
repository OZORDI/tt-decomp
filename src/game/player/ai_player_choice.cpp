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
            if (NextRandomFraction() <= m_unk740) {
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
        } else if (NextRandomFraction() <= 0.75f) {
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
        if (position.x < farDepth && random <= m_unk740) {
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
                if (NextRandomFraction() <= 0.1f || HasTrackedColumn(m_pPlayer->m_inputSlotIdx)) {
                    PlanKillShot(aimX);
                    if (NextRandomFraction() <= 0.75f) {
                        PlanKillShot(aimX);
                        *aimX = otherSide;
                    }
                } else {
                    SetMeterUse(true);
                }
            } else if (NextRandomFraction() <= 0.25f) {
                SetMeterUse(true);
            }
        } else if (hasPositiveX) {
            m_unk765 = 1;
            const bool isBold = NextRandomFraction() <= 0.1f;
            const bool isBoldWithColumn = NextRandomFraction() <= 0.2f;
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
        if (NextRandomFraction() <= 0.25f) {
            m_pSpin->Clear();
            GetSideAwayFromOpponent(aimX, 0.0f);
            SetSideSpin(*aimX);
            m_pSpin->m_useNegativeY = 1;
            return;
        }
        if (NextRandomFraction() <= m_unk740) {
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
        if (NextRandomFraction() <= 0.6667f) {
            *aimX = otherSide;
            SetSideSpin(otherSide);
            m_unk767 = 0;
            *aimY = 0.0f;
            keepAim();
            m_pSpin->m_useNegativeY = 1;
            if (NextRandomFraction() <= 0.25f)
                SetMeterUse(true);
        } else {
            PlanKillShot(aimX);
            if (NextRandomFraction() <= 0.75f)
                *aimX = otherSide;
        }
        m_unk765 = 1;
        return;
    }

    if (!IsBehindOrLevel() || !isBallAside)
        return;
    if (NextRandomFraction() <= 0.33333f || shotSpeed >= 10.0f) {
        *aimY = 0.0f;
        *aimX = 0.0f;
        PlanKillShot(aimX);
        *aimX = otherSide;
        m_unk765 = 1;
    }
}
