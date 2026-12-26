/**
 * pong_swing_power.cpp — What the four spin buttons add to a swing
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * While a swing runs the buttons build up spin and force, use up the meter,
 * and work against the spin that the ball already has.
 */

#include "pong_blender.hpp"
#include "platform/host_frame_time.hpp"
#include "pong_player_internal.hpp"

#include "game/pong_lerp_queue.hpp"
#include "../anim/pcr_swing_blender.hpp"
#include "game/ball/pong_ball.hpp"
#include "game/data/gd_char_data.hpp"

#include <cmath>

#include "game/data/gd_itz_data.hpp"
#include "game/data/gd_game_data.hpp"
#include "rage/time_manager.hpp"
#include "anim/pcr_swing.hpp"

using namespace pongGuest;


namespace {

constexpr float kTwoPi      = 6.28318548f;  // @ 0x8202C02C
constexpr float kMeterScale = 0.001f;       // the meter goes up to 1000

/** Values of a character for one kind of swing, seven floats each from +0x10 of its statistics. */
struct SwingStats {
    float m_topSpin;   // +0x00
    float m_backSpin;  // +0x04
    float m_strength;  // +0x08
    float m_sidespin;  // +0x0C
    float m_accuracy;  // +0x10
    float m_reservedAfterAccuracy[2];  // +0x14  not used here, purpose unknown
};

/** The three kinds that swings are sorted into: 2 for a full meter at its limit, 1 for a partial or full meter, 0 for the others. */
int SwingKind(int32_t swingType) {
    switch (swingType) {
    case pongBallHitData::SWING_ITZ_MAX:     return 2;
    case pongBallHitData::SWING_ITZ_FULL:
    case pongBallHitData::SWING_ITZ_PARTIAL: return 1;
    default:                               return 0;
    }
}

const gdCharData& CharacterOf(int32_t slot) {
    return *static_cast<const gdCharData*>(plrPlayerMgr_GetCharData(g_pGameData, slot));
}

float WholePart(float value) {
    return static_cast<float>(static_cast<int64_t>(static_cast<int32_t>(value)));
}

/** 1, 0 or -1. */
float Sign(float value) {
    return value > 0.0f ? 1.0f : value < 0.0f ? -1.0f : 0.0f;
}

void CapStrength(float* strength, float limit) {
    if (*strength > 0.0f)
        *strength = limit;
}

void CapStrengths(pongPlayer* player, float limit) {
    CapStrength(&player->m_spinChargeLeft, limit);
    CapStrength(&player->m_spinChargeRight, limit);
    CapStrength(&player->m_spinChargeUp, limit);
    CapStrength(&player->m_spinChargeDown, limit);
}

bool IsAnySpinButtonDown(const pongPlayer* player) {
    return player->m_isSpinUpPressed || player->m_isSpinDownPressed || player->m_isSpinLeftPressed || player->m_isSpinRightPressed;
}

}  // namespace

/**
 * pongPlayer_ChargeSwing @ 0x82193A68 | size: 0xBE0
 *
 * Turns the strength of the four spin directions, each 0 to 1, into spin and
 * force of the shot and takes what they cost from the meter. A serve gets its
 * spin at once; in other swings it builds up, faster for better characters.
 */
void pongPlayer_ChargeSwing(pongPlayer* player, float left, float right, float up, float down) {
    const int32_t slot = player->m_inputSlotIdx;
    pongBallHitData* const shot = ShotEntry(slot);
    const int32_t zone = shot->m_hitZone;
    player->m_isOTTZone = zone == HIT_ZONE_BH_OTT || zone == HIT_ZONE_FH_OTT;

    const gdGameData* const slots = MatchSlots();
    const gdPlyrAttr* const attributes = CharacterOf(slot).m_pAttributes;
    const powerZoneAttr* const powerZones = CharacterOf(slot).m_pPowerZones;
    const gdPlyrLimits* const limits = g_pCharDataMgr->m_pLimits;
    const int32_t swingType = shot->m_swingType;
    if (player->m_isSpinBlocked) {
        left = 0.0f;
        right = 0.0f;
        up = 0.0f;
        down = 0.0f;
    }

    const bool isSmashZone = shot->m_hitZone == HIT_ZONE_FH_SLAM || shot->m_hitZone == HIT_ZONE_BH_SLAM;
    if (isSmashZone) {
        if (swingType == pongBallHitData::SWING_NORMAL)
            shot->m_swingType = pongBallHitData::SWING_SLAM;
        else if (swingType == pongBallHitData::SWING_ITZ_FULL || swingType == pongBallHitData::SWING_ITZ_MAX)
            shot->m_swingType = pongBallHitData::SWING_ITZ_SLAM;
    }
    const float scale = swingType == pongBallHitData::SWING_ITZ_PARTIAL ? g_pITZDataMgr->m_pData->m_partialITZMultiplier : 1.0f;
    const int kind = SwingKind(swingType);
    const float endurance = attributes->m_momentum;
    const float chargeTime = (&limits->m_maxSpinChargeTime)[kind];
    if (player->m_logsHitZone && player->m_hasHitBall)
        rage_DebugLog("Player#%d\tHitZone\t=FH", player->m_inputSlotIdx);

    const float sum = left + right + up + down;
    float leftShare = 0.0f, rightShare = 0.0f, upShare = 0.0f, downShare = 0.0f;
    if (sum > 0.0f) {
        const float reciprocal = 1.0f / sum;
        leftShare = reciprocal * left;
        rightShare = reciprocal * right;
        upShare = reciprocal * up;
        downShare = reciprocal * down;
    }

    float force = 0.0f;
    if (IsInServeMode(player)) {
        player->m_accuracy = 1.0f;
        player->m_spinDefense = 1.0f;
        player->m_strength = 1.0f;
        player->m_accuracy = attributes->m_serveAccuracy;
        const float prepared = WholePart(player->m_serveSpin) * 0.01f;
        left = prepared * leftShare * scale;
        right = prepared * rightShare * scale;
        up = prepared * upShare * scale;
        down = prepared * downShare * scale;
    } else {
        float sideLimit, upLimit, downLimit, hitForce;
        if ((MatchSlots()->m_onFire[player->m_inputSlotIdx][2].m_isSet && !player->m_isOTTZone)
            || shot->m_isFocusShot) {
            player->m_accuracy = 1.0f;
            player->m_strength = 1.0f;
            hitForce = 1.0f;
            sideLimit = 1.0f;
            upLimit = 1.0f;
            downLimit = 1.0f;
            if (!player->m_isOTTZone)
                force = 1.0f;
        } else {
            const SwingStats& values = reinterpret_cast<const SwingStats*>(&attributes->m_topSpin)[kind];
            const powerZoneData* const zoneValues = powerZones->m_pZones[zone];
            const float sideScale = values.m_sidespin * scale;
            const float upScale = values.m_topSpin * scale;
            const float downScale = values.m_backSpin * scale;
            force = values.m_strength * scale;
            hitForce = values.m_accuracy * scale;
            player->m_strength = zoneValues->m_strength;
            const float zoneSpin = zoneValues->m_vertSpin;
            const float zoneSide = zoneValues->m_sideSpin;
            player->m_accuracy = zoneValues->m_accuracy;
            player->m_spinDefense = zoneValues->m_spinDef;
            player->m_speedDefense = zoneValues->m_speedDef;
            sideLimit = zoneSide * sideScale;
            upLimit = zoneSpin * upScale;
            downLimit = zoneSpin * downScale;
        }

        const float timeStep = g_timeManager.m_frameTime;
        shot->m_force = force;
        const float chargeRate = (&limits->m_maxSpinChargeRate)[kind];
        if (sum > 0.0f) {
            const auto charge = [&](float* strength, float limit, float share, float pressed) {
                limit = ClampToRange(limit, 0.0f, 0.99f);
                Float_Approach(strength,
                               hostFrameTime_PerConsolePicture(timeStep) / ((1.0f - limit) * chargeTime) * share * pressed * 1000.0f,
                               chargeRate * limit, timeStep);
            };
            charge(&player->m_spinChargeLeft, sideLimit, leftShare, left);
            charge(&player->m_spinChargeRight, sideLimit, rightShare, right);
            charge(&player->m_spinChargeUp, upLimit, upShare, up);
            charge(&player->m_spinChargeDown, downLimit, downShare, down);
            if (player->m_spinChargeLeft < left)
                player->m_spinChargeLeft = left;
            if (player->m_spinChargeRight < right)
                player->m_spinChargeRight = right;
            if (player->m_spinChargeUp < up)
                player->m_spinChargeUp = up;
            if (player->m_spinChargeDown < down)
                player->m_spinChargeDown = down;
        } else {
            player->m_spinChargeLeft = 0.0f;
            player->m_spinChargeRight = 0.0f;
            player->m_spinChargeUp = 0.0f;
            player->m_spinChargeDown = 0.0f;
        }
        player->m_accuracy *= hitForce;
        player->m_strength *= force;
        shot->m_hitForce = player->m_strength;
    }

    player->m_hasHitBall = 0;
    if ((isSmashZone || upShare >= 0.5f || MatchSlots()->m_onFire[player->m_inputSlotIdx][2].m_isSet)
        && shot->m_kickPitchOffset < 1 && !player->m_isOTTZone)
        shot->m_forceIncrease = ClampToRange(
            hostFrameTime_PerPicture(force * force * 0.003f) + shot->m_forceIncrease, 0.0f, 1.0f);

    if (IsInServeMode(player)) {
        const float presses[4] = { left, right, up, down };
        shot->SetSpin(presses);
    } else {
        const int32_t currentType = shot->m_swingType;
        float mostSpin = currentType >= 8 && player->m_intensityGhost != 1.0f ? 0.8f : 1.0f;
        float weakness = 1.0f;
        if (!pongPlayer_IsSpinTooEarly(player) || isSmashZone || player->m_isOTTZone || currentType == 3)
            CapStrengths(player, 0.1f);
        if (player->m_swingLogic.m_focusMeter.m_value * kMeterScale <= 0.0f && shot->m_swingType >= pongBallHitData::SWING_ITZ_PARTIAL) {
            weakness = 0.1f;
            CapStrengths(player, 0.1f);
        }
        if (player->m_spinChargeLeft > 0.0f || player->m_spinChargeRight > 0.0f)
            mostSpin = ClampToRange(1.0f - shot->m_distanceFactor, 0.0f, 1.0f) * 0.75f + 0.25f;
        const float presses[4] = {
            hostFrameTime_PerPicture(player->m_spinChargeLeft * weakness * kMeterScale),
            hostFrameTime_PerPicture(player->m_spinChargeRight * weakness * kMeterScale),
            hostFrameTime_PerPicture(player->m_spinChargeUp * weakness * kMeterScale),
            hostFrameTime_PerPicture(player->m_spinChargeDown * weakness * kMeterScale),
        };
        shot->AddSpin(presses, 0.0f, mostSpin);

        player->m_spinCost = g_pCharDataMgr->m_pLimits->m_meterChargeDelta;
        const float frames = ClampToRange(g_timeManager.m_frameTime / g_timeManager.m_realFrameTime, 0.0f, 1.0f);
        if (pongPlayer_IsSpinTooEarly(player) && !player->m_isPointOver) {
            const int32_t ownSlot = player->m_inputSlotIdx;
            plrSwingLogic* const record = &player->m_swingLogic;
            if (!ShotEntry(ownSlot)->m_isFocusShot && pongPlayer_IsSpinTooEarly(player)) {
                const float cost = endurance * 0.75f + 0.25f;
                const float intensityCost = (player->m_intensityGhost + 1.0f) * 0.5f;
                const float levelCost = player->m_swingLogic.m_focusLevel.m_value == 0 ? 0.8f : player->m_swingLogic.m_focusLevel.m_value == 1 ? 0.7f : 0.6f;
                if (!IsOnFire(ownSlot)) {
                    record->RaiseFocusMeterGhost(
                        hostFrameTime_PerPicture(player->m_spinCost * levelCost * cost * intensityCost * frames), ownSlot);
                    if (!record->m_isMeterRising && !record->m_isGhostFalling)
                        record->m_isMeterRising = 1;
                }
            } else {
                const int32_t spent = static_cast<int32_t>(record->m_focusMeterGhost.m_value)
                                    - static_cast<int32_t>(record->m_focusMeter.m_value);
                if (spent >= 0 && static_cast<float>(static_cast<int64_t>(spent)) < 280.0f
                    && !IsOnFire(ownSlot) && !ShotEntry(g_currentInputSlot)->m_isNetHit) {
                    record->LowerFocusMeter(hostFrameTime_PerPicture(10.0f));
                    record->SettleGhost(false);
                }
            }
        }
    }

    if (player->m_isSpinDefenseEnabled && player->m_playMode != PLAY_MODE_WAITING)
        pongPlayer_AimAgainstSpin(player);

    float meterSpent = player->m_swingLogic.m_focusMeterGhost.m_value * kMeterScale - player->m_swingLogic.m_focusMeter.m_value * kMeterScale;
    if (MatchSlots()->m_onFire[player->m_inputSlotIdx][2].m_isSet)
        meterSpent = 1.0f;
    g_playerShots[player->m_inputSlotIdx].UpdateSpeed(ClampToRange(meterSpent, 0.0f, 1.0f),
                                                      player->m_swingLogic.m_focusLevel.m_value);
}

/**
 * pongPlayer_IsSpinTooEarly @ 0x82194648 | size: 0xD4
 *
 * Whether a spin button is held while the swing is still running and the ball
 * is neither a lunge nor just in time.
 */
bool pongPlayer_IsSpinTooEarly(const pongPlayer* player) {
    const int32_t zone = ShotEntry(player->m_inputSlotIdx)->m_hitZone;
    if (!IsAnySpinButtonDown(player))
        return false;
    const pcrSwingBlender* const swing = player->m_creature->m_blender->m_swingBlender;
    return swing && swing->IsRunning() && !IsLungeOrJITZone(zone);
}

/**
 * pongPlayer_AimAgainstSpin @ 0x82194720 | size: 0x4E4
 *
 * The spin of the ball that comes in pushes the return to the side and up or
 * down. A spin of the own shot that works against it reduces that. The push
 * adds up in +0x19B0 and +0x19B4.
 */
void pongPlayer_AimAgainstSpin(pongPlayer* player) {
    gdBallPredictData* const path = g_pBallPredictManager->GetCorrectedPath();
    shotTarget* const tracker = player->m_pShotTarget;
    if (path->m_queue.m_ring.m_count <= 1) {
        tracker->GetPressure(0.0f, 0.0f);
        tracker->ProcessInputVector(player->m_isSpinBlocked, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
        return;
    }

    alignas(16) const vec3 ballSpin = path->m_initialAngularVelocity;
    alignas(16) vec3 spin = ballSpin;
    alignas(16) vec3 velocity = {};
    alignas(16) vec3 nextSpin;
    path->GetNextVelocity(&velocity, &nextSpin);
    const float power = pongBallHit_GetSpinPower(&spin, &velocity);

    const pongBallHitData* const incoming = ShotEntry(g_currentInputSlot);
    const float fullSpin = g_pCharDataMgr->m_pLimits->GetRevolutions(
        incoming->GetSpinType(), 9, (incoming->m_flags & pongBallHitData::kFlagServe) != 0) * kTwoPi;
    const float strength = rage::RefinedLength(rage::DotProduct3(ballSpin, ballSpin));

    pongBallHitData* const shot = ShotEntry(player->m_inputSlotIdx);
    alignas(16) vec3 ownSpin;
    pongBallHitData::GetAngularVelocity(&shot->m_spinAxis, &ownSpin, shot, true);

    const float relative = strength / fullSpin;
    const float relativeSquared = relative * relative;
    const float signX = Sign(spin.x);
    const float signY = Sign(spin.y);
    const float total = std::fabs(spin.y) + std::fabs(spin.x);
    const float shareX = 1.0f / total * std::fabs(spin.x);
    const float shareY = 1.0f / total * std::fabs(spin.y);
    const float ownX = ownSpin.x * -1.0f;
    ownSpin.x = ownX;

    float push = power * 2.0f;
    float remains = 1.0f;
    if ((shot->m_isFocusShot && WholePart(player->m_swingLogic.m_focusMeter.m_value * 0.1f) > 0.0f)
        || MatchSlots()->m_onFire[player->m_inputSlotIdx][2].m_isSet) {
        push = 0.05f;
        remains = 0.1f;
    }
    const float spinScale = remains * power;
    spin.x = ballSpin.x * spinScale;
    spin.y = ballSpin.y * spinScale;

    if (IsAnySpinButtonDown(player) && total > 5.0f) {
        const float ownY = ownSpin.y;
        float leftX = spin.x;
        if (std::fabs(ownX) > 0.0f) {
            const float against = ownX * signX;
            if (against > 0.0f) {
                leftX = spin.x - ownX;
                player->m_spinPushX += shareX * relativeSquared * push * 0.0f;
            } else if (against < 0.0f) {
                leftX = ownX * 0.5f + spin.x;
                player->m_spinPushX += hostFrameTime_PerPicture(shareX * relativeSquared * push * 0.1f);
            }
            if (ownY == 0.0f && std::fabs(spin.y) > 0.0f) {
                player->m_spinPushY += hostFrameTime_PerPicture(shareY * relativeSquared * push * 0.275f);
                shot->m_isAimPushed = 1;
            }
        }
        if (std::fabs(ownY) > 0.0f) {
            const float against = ownY * signY;
            if (against > 0.0f)
                player->m_spinPushY += shareY * relativeSquared * push * 0.0f;
            else if (against < 0.0f)
                player->m_spinPushY += hostFrameTime_PerPicture(shareY * relativeSquared * push * 0.1f);
            if (ownX == 0.0f && std::fabs(leftX) > 0.0f) {
                player->m_spinPushX += hostFrameTime_PerPicture(shareX * relativeSquared * push * 0.5f);
                shot->m_isAimPushed = 1;
            }
        }
    }

    const float pressure = tracker->GetPressure(incoming->m_postHitSpeed, player->m_speedDefense);
    float pushX = hostFrameTime_PerPicture(pressure * push) + player->m_spinPushX;
    player->m_spinPushX = pushX;
    float pushY = signY >= 0.0f ? player->m_spinPushY : player->m_spinPushY * -1.0f;
    if (!(signX >= 0.0f))
        pushX = pushX * -1.0f;
    if (MatchSlots()->m_bFarSide[player->m_inputSlotIdx])
        pushY = pushY * -1.0f;
    tracker->ProcessInputVector(player->m_isSpinBlocked, 0.0f, pushX, pushY, ownSpin.x, player->m_spinDefense);
}

/**
 * shotTarget::GetPressure @ 0x8219FDD0 | size: 0x280
 *
 * How much a fast ball troubles the player: 0 below a speed of 18, more the
 * faster it is and the further the player is from the end of the area to stand
 * in. At most 5, or 0.005 for lunges and hits just in time.
 */
float shotTarget::GetPressure(float ballSpeed, float /*unused*/) {
    const pongBallHitData* const incoming = ShotEntry(g_currentInputSlot);
    const int32_t slot = m_pOwner->m_inputSlotIdx;
    const pongBallHitData* const shot = ShotEntry(slot);
    const float playerZ = PlayerPosition(slot).z;

    alignas(16) vec3 lower, upper;
    g_pGameData->GetPlayerArea(slot, &lower.x, &upper.x);
    const float margin = std::fabs(lower.z - upper.z) * 0.2f;
    alignas(16) const vec3 target = shot->GetTargetPosition(0);

    const float edge = MatchSlots()->m_bFarSide[m_pOwner->m_inputSlotIdx] ? lower.z + margin : upper.z - margin;
    const float depth = (playerZ - edge) / margin;
    float fromBall = 0.0f;
    if (ballSpeed >= 18.0f) {
        const float speed = ClampToRange((ballSpeed - 10.0f) * (1.0f / 12.0f), 0.0f, 1.0f);
        const float sum = incoming->m_forceIncrease * 0.5f * 0.5f + speed;
        fromBall = sum * sum;
    }
    const float ownSpeed = ClampToRange((shot->m_postHitSpeed - 10.0f) * (1.0f / 12.0f), 0.0f, 1.0f);
    const float amount = ClampToRange((ownSpeed * ownSpeed + shot->m_forceIncrease * 0.5f + 1.0f) * fromBall, 0.0f, 1.0f);

    float pressure = 0.0f;
    if (target.z < 0.0f ? depth <= 0.0f : depth >= 0.0f)
        pressure = amount * 5.0f * depth;
    pressure = std::fabs(pressure);

    if (!m_pOwner->m_isSpinBlocked && !IsLungeOrJITZone(shot->m_hitZone))
        return ClampToRange(pressure, 0.0f, 5.0f);
    return ClampToRange(pressure, 0.0f, 0.005f);
}
