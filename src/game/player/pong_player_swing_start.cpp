/**
 * pong_player_swing_start.cpp — Starting a swing or serve and making its shot final
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "ai_player.hpp"
#include "game/network/pong_remote_player.hpp"
#include "pong_blender.hpp"
#include "plyr_intensity_mgr.hpp"
#include "pong_hit_timing.hpp"
#include "pong_player_internal.hpp"

#include "game/match/match_score.hpp"
#include "game/match/pong_message_ids.hpp"
#include "game/network/pong_net_game_access.hpp"
#include "game/player/player_char_data.hpp"
#include "game/pong_lerp_queue.hpp"
#include "rage/grc_setup_types.h"
#include "game/data/gd_game_data.hpp"

#include <cmath>

extern "C" float g_audRealFrameTime;   // @ 0x825CAF0C  seconds, not changed by slow motion

using namespace pongGuest;

extern void* g_pIntensityMgr;   // @ 0x8271A308
extern void* g_pPongNet;        // @ 0x8271A328
extern uint8_t g_isSwingTimingLogged;  // @ 0x8260642E  log the time from the button press to the end of the swing
extern uint8_t g_isServeMeterRunning;  // @ 0x8260642F

extern "C" void* pongBlender_GetPlannedContact(pongPlayer* playerState);   // @ 0x820CE000 (was pongPlayer_E000_g)  gdBallPredictSample or null
extern const char* pongNet_GetTimeText(void* pongNet);                // @ 0x82391510  the network time as text
extern "C" float g_audRealFrameTime;                               // @ 0x825CAF0C  not changed by slow motion


namespace {

constexpr float kStickHoldTime  = 0.65f;            // @ 0x825C8110
constexpr float kMeterScale     = 0.001f;           // the meter goes up to 1000
constexpr float kSecondsPerTick = 2.0050125e-08f;   // of the time base

constexpr uint16_t kFlagHasHit      = 0x4000;       // the swing has a point of contact
constexpr uint16_t kFlagFinal       = 0x8000;
constexpr uint16_t kFlagCounted     = 0x0800;       // the bits below it are a count of the changes
constexpr uint16_t kFlagCountMask   = 0x07FF;

/** Swing types from 8 on are the ones that need the meter. */
constexpr int32_t kFirstMeterSwing = 8;

const gdPlyrAttr& CharacterStats(const pongPlayer* player) {
    return *GetPlayerCharData(player->m_inputSlotIdx).m_pAttributes;
}

float WholePart(float value) {
    return static_cast<float>(static_cast<int64_t>(static_cast<int32_t>(value)));
}

/** Speed of a shot with that force: 1 without force and for negative force, m_gamePaceFactor with all of it. */
float SpeedFactor(float force) {
    const float factor = __builtin_fmaf(MatchSlots()->m_gamePaceFactor - 1.0f, std::fabs(force), 1.0f);
    return force < 0.0f ? 1.0f : factor;
}

void LogAnticipation(pongPlayer* player) {
    if (!g_isSwingTimingLogged)
        return;
    player->m_anticipationTime = GetMatchTiming()->m_time;
    rage_DebugLog("Player ID %d just reached anticipation at time %f sec", player->m_inputSlotIdx,
                  player->m_anticipationTime);
    rage_DebugLog("The ellapsed time from button press to anticipation for player%d is %f ms",
                  player->m_inputSlotIdx, std::fabs(player->m_anticipationTime - player->m_buttonPressTime) * 1000.0f);
}

void ClearButtonStrengths(pongPlayer* player) {
    player->m_spinChargeLeft = 0.0f;
    player->m_spinChargeRight = 0.0f;
    player->m_spinChargeUp = 0.0f;
    player->m_spinChargeDown = 0.0f;
    player->m_isSpinUpPressed = 0;
    player->m_isSpinDownPressed = 0;
    player->m_isSpinLeftPressed = 0;
    player->m_isSpinRightPressed = 0;
}

}  // namespace

/**
 * pongPlayer_StartSwing @ 0x82190ED8 | size: 0x364
 *
 * Lets the blender choose the swing. When it has one, the shot takes the
 * point of contact from it and the time since the last packet is noted for the
 * estimate of the other machine.
 */
void pongPlayer_StartSwing(pongPlayer* player) {
    pongBallHitData* const shot = ShotEntry(player->m_inputSlotIdx);
    player->m_isSoftShotPressed = 0;
    player->m_creature->ProcessSwingDecision(&player->m_swingFlags, true, false, nullptr);

    const int32_t result = player->m_creature->m_blender->m_swingSelectResult;
    if (result != 0) {
        if (result == 5)
            player->m_isSwingPending = 0;
        return;
    }

    const int64_t ticks = static_cast<int64_t>(
        __mftb() - FieldAt<uint64_t>(ReadGuestPtr<void>(g_pPongNet, 0x14), 0x48));
    HitTiming(player)->m_startSwingDelay.AddSample(static_cast<float>(static_cast<double>(ticks)) * kSecondsPerTick);
    rage_DebugLog("pongPlayer::StartSwing() %s", pongNet_GetTimeText(g_pPongNet));
    pongPlayer_RememberStick(player);
    PostGameMessage(msgNet::kStartCharging, PlayerMessageFlags(player->m_inputSlotIdx), 0, nullptr);

    const gdBallPredictSample* hit = static_cast<gdBallPredictSample*>(
        pongBlender_GetPlannedContact(reinterpret_cast<pongPlayer*>(player->m_creature->m_blender)));
    if (hit) {
        shot->m_flags |= kFlagHasHit;
        if (hit->IsHittable() && player->CanHitBall()) {
            shot->m_hitElapsedTime = hit->m_time;
            shot->m_ballPos = hit->m_position;
            vec3 velocity;
            shot->m_paddleVelocity = *pongBlender_GetPaddleVelocity(&velocity, player->m_creature->m_blender);
            const void* swing = player->m_creature->m_blender->m_pSelectedSolver;
            if (swing)
                shot->m_isSpecialtySwing = (FieldAt<uint8_t>(swing, 0x158) & 0x10) != 0;
        }
    }
    if (shot->m_isSpecialtySwing && shot->m_swingType < kFirstMeterSwing) {
        rage_DebugLog("Attempting Specialty Swing for player: %d", player->m_inputSlotIdx);
        shot->m_swingType = 7;
    }

    if (IsComputerControlled(player)) {
        aiPlayer* ai = player->m_pActionState;
        pongPlayer* aiOwner = ai->m_pPlayer;
        ai->m_isSwingPressed = 0;
        if (aiOwner) {
            aiOwner->m_isItzActivated = 0;
            aiOwner->m_isSoftShot = 0;
        }
    }

    pongCreature* const creature = player->m_creature;
    if (player->m_hasQueuedSwing && !creature->m_isSwingQueued) {
        player->m_hasQueuedSwing = 0;
        creature->SetSwingQueued(false);
    }
    player->m_isSwingPending = 0;

    if (!player->m_pMessageHandler->IsActive()) {
        ShotEntry(player->m_inputSlotIdx)->m_flags &= static_cast<uint16_t>(~(kFlagCounted - 1));
        PostGameMessage(msgNet::kSwingStarted, PlayerMessageFlags(player->m_inputSlotIdx), 0, nullptr);
    }
    player->m_isAimingSwing = 1;
    rage_DebugLog("Swing Pending set to false for player %d", player->m_inputSlotIdx);
}

/**
 * pongPlayer_FinalizeServe @ 0x82191240 | size: 0x3C4
 *
 * Fixes force and speed of a serve from the serve meter, the preparation and
 * the kind of serve, and locks the shot.
 */
void pongPlayer_FinalizeServe(pongPlayer* player) {
    rage_DebugLog("pongPlayer::FinalizeServe() %s", pongnet::FormatCurrentTime());
    pongBallHitData* const shot = ShotEntry(player->m_inputSlotIdx);
    PostGameMessage(msgGame::kStopServeMeter, 0x40, 0, nullptr);

    gdGameData* const slots = MatchSlots();
    if (IsComputerControlled(player)) {
        aiPlayer* ai = player->m_pActionState;
        ai->m_strengthX = 0.0f;
        ai->m_strengthY = 0.0f;
        ai->MixUpAim();
    }

    const float prepared = ClampToRange(WholePart(player->m_serveSpin) * 0.01f, 0.0f, 1.0f);
    const float meterForce = std::fabs(player->m_pServeMeter->m_stoppedValue) == 100.0f ? 0.5f : 0.0f;
    float* const force = &slots->m_gamePace[player->m_inputSlotIdx];
    if (player->m_serveSpinFactor == 1.0f && shot->m_swingType != 2)
        *force = meterForce + 0.5f;
    else
        *force = __builtin_fmaf(player->m_serveSpinFactor, 0.25f, meterForce);
    *force = prepared * *force;
    *force = ClampToRange(*force, -1.0f, 1.0f);

    const float finalForce = ClampToRange(*force, 0.0f, 1.0f);
    const float pace = ClampToRange(g_pGameData->GetGamePaceBias() + finalForce, -1.0f, 1.0f);
    shot->m_gamePace = pace;

    pongBallHitData* const entry = ShotEntry(player->m_inputSlotIdx);
    const vec3& velocity = entry->m_serveHitVelocity;
    const float squared = velocity.x * velocity.x + velocity.y * velocity.y + velocity.z * velocity.z;
    const float speed = squared == 0.0f ? 0.0f : squared * (1.0f / __builtin_sqrtf(squared));
    entry->m_finalSpeed = SpeedFactor(pace) * speed;

    alignas(16) vec3 paddleVelocity;
    shot->m_paddleVelocity = *pongBlender_GetPaddleVelocity(&paddleVelocity, player->m_creature->m_blender);
    shot->m_flags = (shot->m_flags & 0x7000) | kFlagFinal | kFlagCounted;
    shot->Lock();
    PostGameMessage(msgPlyr::kBallHitDataDone, PlayerMessageFlags(player->m_inputSlotIdx), 0, nullptr);

    player->m_unk18C9 = 0;
    player->m_isItzActivated = 0;
    player->m_isSoftShot = 0;
    ClearButtonStrengths(player);
    LogAnticipation(player);
    player->m_isAutoServing = 0;
}

/**
 * pongPlayer_FinalizeSwing @ 0x82191608 | size: 0x504
 *
 * Fixes aim, spin, force and speed of the shot of a swing and locks it. Does
 * nothing for a shot that is final already.
 */
void pongPlayer_FinalizeSwing(pongPlayer* player) {
    rage_DebugLog("pongPlayer::FinalizeSwing() %s", pongNet_GetTimeText(g_pPongNet));
    pongBallHitData* const shot = ShotEntry(player->m_inputSlotIdx);
    if (shot->m_flags & kFlagFinal)
        return;

    if (IsComputerControlled(player))
        player->m_pActionState->MixUpAim();
    pongPlayer_SpendMeterForSwing(player, shot->m_hitZone);

    const gdPlyrAttr& stats = CharacterStats(player);
    const bool isShotType3 = shot->m_swingType == 3;
    pongPlayer_ReadSpinButtons(player, (shot->m_flags & pongBallHitData::kFlagServe) != 0);

    pongSwingTracker* const tracker = player->m_pSwingTracker;
    tracker->UpdateAim(player->m_swingStrengthX, player->m_swingStrengthY, GuestPtr<void>(player->m_pBall), stats.m_approachRate,
                       player->m_playMode == PLAY_MODE_WAITING, MatchSlots()->m_bFarSide[player->m_inputSlotIdx], isShotType3);
    tracker->ApplyAim(MatchSlots()->GetPlayerMatrix(player->m_inputSlotIdx) + 12);
    tracker->AddAimError();

    player->m_isSpinStickUsed = 0;
    player->m_swingTypeStartTime = 0.0f;
    const float wayX = player->m_firstTargetX - shot->m_tableTargetPos[0];
    const float wayY = player->m_firstTargetY - shot->m_tableTargetPos[1];
    shot->m_aimDistance = std::sqrt(__builtin_fmaf(wayY, wayY, wayX * wayX));

    gdGameData* const slots = MatchSlots();
    float force = ClampToRange(gdGameData_GetHitForce(slots, player->m_inputSlotIdx, 0.0f, player->m_intensityGhost,
                                                      player->m_focusLevel) + shot->m_forceIncrease, 0.0f, 1.0f);
    float speed = shot->m_postHitSpeed;
    if (slots->m_bXboxLive || slots->m_systemLinkRole)
        pongShot_LimitSpeed(&g_playerShots[player->m_inputSlotIdx], &speed, &force);

    ShotEntry(player->m_inputSlotIdx)->m_finalSpeed = SpeedFactor(force) * speed;
    const float pace = g_pGameData->GetGamePaceBias() + force;
    shot->m_postHitSpeed = speed;
    shot->m_flags |= kFlagFinal;
    shot->m_gamePace = ClampToRange(pace, -1.0f, 1.0f);
    if (shot->m_flags & kFlagCounted)
        shot->m_flags = (shot->m_flags & static_cast<uint16_t>(~kFlagCountMask)) | ((shot->m_flags + 1) & kFlagCountMask);
    else
        shot->m_flags = (shot->m_flags & 0xF000) | kFlagCounted;

    bool hasHit = false;
    const gdBallPredictSample* hit = static_cast<gdBallPredictSample*>(
        pongBlender_GetPlannedContact(reinterpret_cast<pongPlayer*>(player->m_creature->m_blender)));
    if (hit) {
        shot->m_flags |= kFlagHasHit;
        if (hit->IsHittable() && player->CanHitBall()) {
            shot->m_hitElapsedTime = hit->m_time;
            shot->m_ballPos = hit->m_position;
            hasHit = true;
        }
    }

    pongPlayer_UpdateTargetIntensity(player, true);
    player->m_isAimingSwing = 0;
    shot->Lock();
    shot->m_swingState = 2;
    if (hasHit)
        PostGameMessage(msgPlyr::kBallHitDataDone, PlayerMessageFlags(player->m_inputSlotIdx), 0, nullptr);

    plrSwingLogic* const record = SwingLogic(player);
    player->m_isItzActivated = 0;
    player->m_isSoftShot = 0;
    player->m_spinCost = 0.0f;
    ClearButtonStrengths(player);
    record->m_focusMeterTarget = WholePart(record->m_focusMeterGhost.m_value);
    if (player->m_isPointOver)
        record->SettleGhost(true);
    LogAnticipation(player);
}

/**
 * gdGameData_GetHitForce @ 0x821C9A10 | size: 0x15C (was game_9A10)
 *
 * Stores the force that a swing gets on top of m_forceIncrease of its shot, and
 * returns it. It depends on the level at +0x1888 of the player and on whether
 * the marks of the slot are set.
 */
float gdGameData_GetHitForce(gdGameData* slots, int32_t slot, float /*unused1*/, float /*unused2*/,
                                 int32_t level) {
    slots->m_gamePaceDelta[slot] = __builtin_fmaf(slots->m_maxGamePaceDelta - slots->m_minGamePaceDelta, 0.0f, slots->m_minGamePaceDelta);
    float* const force = &slots->m_gamePace[slot];
    if (slots->m_onFire[0][2].m_isSet && slots->m_onFire[1][2].m_isSet) {
        *force = 0.25f;                     // @ 0x825C8080
        return *force;
    }
    const gdGameData::NotifiedFlag* const columns = slots->m_onFire[slot];
    if (columns[0].m_isSet || columns[1].m_isSet || columns[2].m_isSet) {
        *force = 0.1f;
        return *force;
    }
    if (level == 2)
        *force = 0.2f;                      // @ 0x825C8084
    else if (level == 1)
        *force = 0.15f;                     // @ 0x825C89EC
    else if (level == 0)
        *force = 0.1f;
    return *force;
}

/**
 * pongShot_LimitSpeed @ 0x82283458 | size: 0x270 (was pongPlayer_3458_g)
 *
 * Works out how far the ball flies to the end of the table when it passes
 * over the target, and keeps the shot from getting there in less than
 * m_fastestBallTravelTime of the match slots. A shot that is too fast loses its force.
 * `header` is the entry of the shot table, 0x30 bytes before the shot.
 */
void pongShot_LimitSpeed(void* header, float* speed, float* force) {
    pongBallHitData* const shot = reinterpret_cast<pongBallHitData*>(static_cast<uint8_t*>(header) + 0x30);
    const vec3 target = shot->m_worldTargetPos;
    const vec3 ball = shot->m_ballPos;
    const vec3 way = { target.x - ball.x, target.y - ball.y, target.z - ball.z, 0.0f };
    const vec3 direction = NormalizeOrZero(way);

    const float halfLength = TableDims()->m_extentZ * 0.5f;
    const float remaining = ClampToRange(halfLength - target.z, 0.0f, halfLength);
    const float cosine = target.z < 0.0f ? -direction.z : direction.z;
    const float angle = static_cast<float>(std::acos(static_cast<double>(cosine)));
    const float extra = static_cast<float>(std::tan(angle)) * remaining;

    const vec3 toEnd = { target.x + direction.x * extra - ball.x, target.y + direction.y * extra - ball.y,
                         target.z + direction.z * extra - ball.z, 0.0f };
    const float squared = toEnd.x * toEnd.x + toEnd.y * toEnd.y + toEnd.z * toEnd.z;
    const float distance = squared == 0.0f ? 0.0f : squared * (1.0f / __builtin_sqrtf(squared));

    const gdGameData* const slots = MatchSlots();
    const float shortestTime = slots->m_fastestBallTravelTime;
    float factor = __builtin_fmaf(slots->m_gamePaceFactor - 1.0f, std::fabs(*force), 1.0f);
    if (g_pGameData->GetGamePaceBias() + *force < 0.0f)
        factor = factor > 0.0f ? 1.0f / factor : 1.0f;
    shot->m_pacedSpeed = factor * *speed;

    const float time = 1.0f / (shot->m_pacedSpeed > *speed ? shot->m_pacedSpeed : *speed) * distance;
    if (time < shortestTime) {
        *force = 0.0f;
        shot->m_postHitSpeed = distance / shortestTime;
    }
}

/**
 * pongPlayer_ReadSpinButtons @ 0x82191B10 | size: 0x414 (was pongPlayer_1B10_g)
 *
 * Collects the four spin directions from the buttons 50 to 53 and the right
 * stick of a person, or from what the computer has chosen, and passes them on
 * to the spin of the shot and to the aim.
 */
void pongPlayer_ReadSpinButtons(pongPlayer* player, bool isServe) {
    const int32_t slot = player->m_inputSlotIdx;
    const pongBallHitData* const shot = ShotEntry(slot);
    player->m_isSpinUpPressed = 0;
    player->m_isSpinDownPressed = 0;
    player->m_isSpinLeftPressed = 0;
    player->m_isSpinRightPressed = 0;

    float up = 0.0f, down = 0.0f, left = 0.0f, right = 0.0f;
    if (MatchSlots()->m_controlModes[slot] == gdGameData::CONTROL_HUMAN && !player->m_isAutoServing
            && !pongPlayer_IsInAIBattle(player)) {
        const ControllerRecord* record = PlayerRecord(PlayerRecordIndex(slot));
        // The spin that the shot already has cannot be turned round.
        if (record->IsButtonDown(50) && !(shot->m_spinAxis.x > 0.0f))
            up = 1.0f;
        if (record->IsButtonDown(51) && (!(shot->m_spinAxis.x < 0.0f) || -shot->m_spinAxis.x == 0.0f))
            down = 1.0f;
        if (record->IsButtonDown(52))
            left = 1.0f;
        if (record->IsButtonDown(53))
            right = 1.0f;

        switch (pongPlayer_GetSpinStickDirection(player)) {
        case 1: up = 1.0f; break;
        case 2: right = 1.0f; up = 1.0f; break;
        case 3: right = 1.0f; break;
        case 4: right = 1.0f; down = 1.0f; break;
        case 5: down = 1.0f; break;
        case 6: left = 1.0f; down = 1.0f; break;
        case 7: left = 1.0f; break;
        case 8: left = 1.0f; up = 1.0f; break;
        }
        if (g_isServeMeterRunning) {
            player->m_serveSpinLeft = left;
            player->m_serveSpinRight = right;
            player->m_serveSpinUp = up;
            player->m_serveSpinDown = down;
        }
    } else {
        aiSpin* spin = player->m_pActionState->m_pSpin;
        if (!spin->m_isChosen)
            spin->Choose();
        aiPlayer* ai = player->m_pActionState;
        if (isServe) {
            if (ai->m_isSwingPressed) {
                left  = spin->m_presses[3];
                right = spin->m_presses[2];
                up    = spin->m_presses[0];
                down  = spin->m_presses[1];
                player->m_serveSpinLeft = left;
                player->m_serveSpinRight = right;
                player->m_serveSpinUp = up;
                player->m_serveSpinDown = down;
            }
        } else if (ai->m_strengthY < ai->m_strengthX) {
            const float pressed = ai->m_strengthY;
            left  = spin->m_presses[3];
            right = spin->m_presses[2];
            up    = spin->m_presses[0];
            down  = spin->m_presses[1];
            ai->m_strengthY = g_audRealFrameTime + pressed;
        }
    }

    if (!isServe && (player->m_swingFlags & 0x01)) {
        if (player->m_swingFlags & 0x08)
            down = 0.0f;
        else if (player->m_swingFlags & 0x10)
            up = 0.0f;
    }

    if (up != 0.0f)
        player->m_isSpinUpPressed = 1;
    if (down != 0.0f)
        player->m_isSpinDownPressed = 1;
    if (left != 0.0f)
        player->m_isSpinLeftPressed = 1;
    if (right != 0.0f)
        player->m_isSpinRightPressed = 1;

    if (!isServe) {
        pongPlayer_ChargeSwing(player, left, right, up, down);
    } else if (player->m_isSpinUpPressed || player->m_isSpinDownPressed || player->m_isSpinLeftPressed || player->m_isSpinRightPressed) {
        pongPlayer_ChargeSwing(player, player->m_serveSpinLeft, player->m_serveSpinRight, player->m_serveSpinUp, player->m_serveSpinDown);
    } else {
        player->m_isServeSpinReleased = 1;
        return;
    }
    player->m_pSwingTracker->MoveBySpin(0, left, right, up, down);
}

/**
 * pongPlayer_UpdateTargetIntensity @ 0x82192AE0 | size: 0x1EC (was game_2AE0)
 *
 * Sets where the two intensities of the HUD go after a swing: m_targetIntensity
 * follows how much the last event changed the intensity of the point, and
 * m_settledIntensity sinks by an amount that depends on the score.
 */
void pongPlayer_UpdateTargetIntensity(pongPlayer* player, bool hasSwung) {
    const int32_t slot = player->m_inputSlotIdx;
    const MatchScore* score = static_cast<const MatchScore*>(g_pMatchData);
    const float lead = slot == 0
        ? static_cast<float>(static_cast<int64_t>(score->m_points[0])) - static_cast<float>(static_cast<int64_t>(score->m_points[1]))
        : static_cast<float>(static_cast<int64_t>(score->m_points[1])) - static_cast<float>(static_cast<int64_t>(score->m_points[0]));
    const float leadFraction = std::fabs(lead) / static_cast<float>(static_cast<int64_t>(MatchSlots()->m_pointsToWin));

    const plyrIntensityMgr* intensity = static_cast<const plyrIntensityMgr*>(g_pIntensityMgr);
    const float first  = ClampToRange(intensity->m_pointIntensity[slot], 0.0f, g_maxPointIntensity);
    const float second = ClampToRange(intensity->m_previousPointIntensity[slot], 0.0f, g_maxPointIntensity);
    const gdPlyrAttr& stats = CharacterStats(player);
    const float scale = 1.0f / g_maxPointIntensity;
    const float change = __builtin_fmaf(scale, first, -(scale * second));
    player->m_targetIntensity = ClampToRange(__builtin_fmaf(change, stats.m_momentum, player->m_targetIntensity), 0.0f, 1.0f);

    const float rested = player->m_settledIntensity;
    if (player->m_targetIntensity > rested) {
        player->m_intensityGhost = player->m_targetIntensity;
        player->m_intensity = rested;
    } else if (rested > player->m_targetIntensity) {
        player->m_intensity = player->m_targetIntensity;
        player->m_intensityGhost = rested;
    }

    const float cost = lead > 0.0f ? __builtin_fmaf(leadFraction, 24.0f, 1.0f)
                                   : __builtin_fmaf(-leadFraction, 0.75f, 1.0f);
    if (hasSwung) {
        player->m_settledIntensity = __builtin_fmaf(-cost, 0.005f, rested);
        player->m_intensity = player->m_settledIntensity;
    }
}

/**
 * pongPlayer_SpendMeterForSwing @ 0x821937E0 | size: 0x284 (was pongPlayer_37E0_g)
 *
 * Takes the price of a swing in some hit zones off the meter; it depends on
 * how the levels at +0x1888 of the two players differ. What the meter does not
 * have goes to +0x1898. Does nothing once the counter at +0x14 of the match
 * slots is above 0.
 */
void pongPlayer_SpendMeterForSwing(pongPlayer* player, int32_t hitZone) {
    if (MatchSlots()->m_trainingType > 0)
        return;

    const int32_t slot = player->m_inputSlotIdx;
    if (!IsZoneOfGroup(hitZone) || IsOnFire(slot)) {
        if (ShotEntry(slot)->m_swingType == 3 && player->m_focusMeter * kMeterScale <= 0.0f && player->m_focusLevel < 1)
            player->m_isSpinBlocked = 1;
        return;
    }
    if (player->m_focusMeter * kMeterScale > 0.9999f) {
        player->m_isSpinBlocked = 1;
        return;
    }

    const pongPlayer* opponent = GetOpponent(player);
    const int32_t difference = opponent ? player->m_focusLevel - opponent->m_focusLevel : 0;
    float price = 180.0f;                   // @ 0x825C8130
    if (difference == -1)
        price = 170.0f;                     // @ 0x825C8134
    else if (difference == -2)
        price = 160.0f;                     // @ 0x825C8124
    else if (difference == 1)
        price = 200.0f;
    else if (difference == 2)
        price = 220.0f;                     // @ 0x825C8118

    const float left = WholePart(player->m_focusMeter) - price;
    if (left < 0.0f) {
        player->m_missingFocus = std::fabs(left);
        price = std::fabs(price - std::fabs(left));
    }
    SwingLogic(player)->LowerFocusMeter(price);
    SwingLogic(player)->SettleGhost(true);
    player->m_isSpinBlocked = 1;
}

/**
 * pongPlayer_RememberStick @ 0x82196180 | size: 0x140 (was pongPlayer_6180_g)
 *
 * Notes the direction of the left stick of a person when a swing starts, for
 * the change that pongPlayer_ForgetStick watches for.
 */
void pongPlayer_RememberStick(pongPlayer* player) {
    const int32_t slot = player->m_inputSlotIdx;
    if (MatchSlots()->m_controlModes[slot] != gdGameData::CONTROL_HUMAN || player->m_remembersStick <= 0)
        return;

    const ControllerRecord* record = PlayerRecord(PlayerRecordIndex(slot));
    player->m_rememberedStickX = ControllerRecord_GetStickValue(record, 30);
    player->m_rememberedStickY = ControllerRecord_GetStickValue(record, 31);
    player->m_standingStartTime = 0.0f;
    player->m_isStickRemembered = 1;
    player->m_isStickReleasable = 0;
    player->m_stickHoldTime = (ShotEntry(slot)->m_flags & pongBallHitData::kFlagServe) ? 1.0f : kStickHoldTime;
}
