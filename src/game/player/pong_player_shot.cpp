/**
 * pong_player_shot.cpp — Shot targets, serves and their messages
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "game/match/pong_message_ids.hpp"
#include "game/network/pong_remote_player.hpp"
#include "ai_player.hpp"
#include "pong_player_internal.hpp"

#include "pong_hit_timing.hpp"

#include "game/creature/pong_mover.hpp"
#include "game/network/pong_net_game_access.hpp"
#include "game/data/gd_shot_data.hpp"
#include "game/player/player_char_data.hpp"
#include "game/pong_lerp_queue.hpp"
#include "physics/ph_archetype.hpp"
#include "rage/grc_setup_types.h"
#include "game/data/gd_game_data.hpp"
#include "game/data/player_slots.hpp"
#include "game/camera/pong_camera.hpp"

#include <cfloat>
#include <cmath>

using namespace pongGuest;

extern const float g_floatConstant4;  // @ 0x825C7600  -11.85
extern float g_gravity[];             // @ 0x825CBCE0  element 1 is -9.8 once initialised
extern uint32_t g_prngState[2];       // @ 0x825CA2C8  value, carry

extern void*   g_pPongNet;            // @ 0x8271A328
extern void*   g_pPlayerMgr;          // @ 0x82606430
extern uint8_t g_isSwingTimingLogged;  // @ 0x8260642E  log the times of a swing

extern void PostGameMessagef(int messageId, int flags, const char* format, ...);              // @ 0x8225E480
extern void  pongPlayer_Serve(pongPlayer* player);                                            // @ 0x82193298
extern void  pongPlayer_IsServeLocked(pongPlayer* player, uint32_t* result);                  // @ 0x82198A48
extern bool  pongPlayer_IsServing(const pongPlayer* player);                                  // @ 0x8218C690
extern void  pongMover_SetStick(void* physicsBound, float velocityX,
                                float velocityZ);                           // @ 0x820CB088

/**
 * pongBallHitData::GetTargetPosition @ 0x821D6470 | size: 0x13C
 *
 * World position of the shot target: the fixed target if the entry uses one,
 * otherwise the grid position on the default area of the entry's half of the
 * table. While there is a ball object, the float at +0x08 of the object that
 * its member +0x04 holds at +0x0C is added to the table height.
 */
vec3 pongBallHitData::GetTargetPosition(uint8_t ignoreFixedTarget) const {
    if (m_bUseFixedTarget && !ignoreFixedTarget)
        return m_fixedTarget;

    const pongTableDims* table = TableDims();
    vec3 cornerA, cornerB;
    table->GetZoneCorners(m_side, &cornerA, &cornerB, 0, 0);

    float height = 0.0f;
    if (void* ball = *g_gameBallStatePtr)
        height = rage::phInst_GetBound(ball)->m_radiusAboutCentroid;

    const vec3& from = m_side ? cornerB : cornerA;
    const vec3& to   = m_side ? cornerA : cornerB;
    vec3 position;
    position.x = __builtin_fmaf((to.x - from.x) * (m_tableTargetPos[0] + 1.0f), 0.5f, from.x);
    position.y = table->m_surfaceY + height;
    position.z = __builtin_fmaf((to.z - from.z) * (m_tableTargetPos[1] + 1.0f), 0.5f, from.z);
    return position;
}

/** pongBallHitData::UpdateWorldTarget @ 0x821D62A8 | size: 0x60 */
void pongBallHitData::UpdateWorldTarget(uint8_t ignoreFixedTarget) {
    const vec3 target = GetTargetPosition(ignoreFixedTarget);
    m_worldTargetPos = {
        target.x + m_tableTargetError.x + m_tableTargetKick.x,
        target.y + m_tableTargetError.y + m_tableTargetKick.y,
        target.z + m_tableTargetError.z + m_tableTargetKick.z,
        target._pad + m_tableTargetError._pad + m_tableTargetKick._pad,
    };
}

/** pongBallHitData::UpdateWorldTargetWithoutKick @ 0x821D6308 | size: 0x54 */
void pongBallHitData::UpdateWorldTargetWithoutKick() {
    const vec3 target = GetTargetPosition(0);
    m_worldTargetPos = {
        target.x + m_tableTargetError.x,
        target.y + m_tableTargetError.y,
        target.z + m_tableTargetError.z,
        target._pad + m_tableTargetError._pad,
    };
}

/**
 * pongBallHitData::UpdateGravity @ 0x821D6100 | size: 0xA8
 *
 * Interpolates the gravity between -9.8 and -11.85. The input is clamped to a range
 * whose two ends are both -0.9, so the result is always 90% of the way. The
 * original has separate cases for shot types 8, 9 and 10 with equal contents.
 */
void pongBallHitData::UpdateGravity(float inputPower) {
    const float clamped = ClampToRange(inputPower, -0.9f, -0.9f);  // @ 0x82079D50, 0x82079D48
    const float first   = g_gravity[1];
    m_gravity = __builtin_fmaf(g_floatConstant4 - first, std::fabs(clamped), first);
}

/**
 * pongPlayer::UpdateSwingTracker @ 0x82192CD0 | size: 0xB4 (was UpdateSwingTrajectory)
 *
 * Passes the swing strength and the player's position to the swing tracker.
 */
void pongPlayer::UpdateSwingTracker() {
    const gdGameData* slots = MatchSlots();
    const int32_t slot = m_inputSlotIdx;

    m_pSwingTracker->UpdateAim(m_swingStrengthX, m_swingStrengthY, GuestPtr<void>(m_pBall),
                               GetPlayerCharData(slot).m_pAttributes->m_approachRate, m_playMode == PLAY_MODE_WAITING,
                               slots->m_bFarSide[slot], ShotEntry(slot)->m_swingType == 3);
    m_pSwingTracker->ApplyAim(&FieldAt<float>(slots->GetPlayerMatrix(slot), 0x30));
}

/**
 * pongPlayer::WalkToRestPosition @ 0x82195D50 | size: 0x9C (was InitMovementAndContact)
 *
 * Returns to play mode 0. A player in control mode 0, or one that
 * pongPlayer_IsInAIBattle accepts, also walks to the rest position of his
 * creature.
 */
void pongPlayer::WalkToRestPosition() {
    pongPlayer_SetPlayMode(this, PLAY_MODE_NONE);
    if (MatchSlots()->m_controlModes[m_inputSlotIdx] != gdGameData::CONTROL_CPU && !pongPlayer_IsInAIBattle(this))
        return;

    float restMatrix[16];
    pongMover::CalcInitMatrix(restMatrix, m_creature->m_mover,
                              false);
    m_pActionState->WalkTo(reinterpret_cast<vec3*>(restMatrix + 12), 10.0f, 0.25f);  // @ 0x825C8A50, 0x825C8080
}

/**
 * pongPlayer::UpdateAlpha @ 0x8218CD48 | size: 0xB8
 *
 * How solid the body is drawn. The view of the current camera shot has one value
 * for the player near the camera and one for the other. It is 1 when no shot is
 * shown or the camera has no sides.
 */
void pongPlayer::UpdateAlpha() {
    const camShotMgr* const shots = static_cast<const camShotMgr*>(g_pCamShotMgr);
    const int32_t current = shots->m_shotIndex;

    float alpha = g_kFloatOne;
    if (current >= 0 && current < shots->m_stateCount - 1 && static_cast<const ActiveCamera*>(g_pActiveCamera)->m_cameraHasSides) {
        const gdViewData& view = *static_cast<const camShot*>(shots->m_pStates[current + 1])->m_pDefinition->m_pView;
        const int32_t firstPlayer = MatchSlots()->m_bFarSide[0] ^ static_cast<const ActiveCamera*>(g_pActiveCamera)->m_isCameraPosZ;
        alpha = firstPlayer == m_inputSlotIdx ? view.m_nearAlpha : view.m_farAlpha;
    }
    m_creature->m_alpha = alpha;
}

/**
 * pongPlayer::ResetServePosition @ 0x821936D8 | size: 0x60
 *
 * Moves the player to the other court side and returns its creature
 * to its rest position.
 */
void pongPlayer::ResetServePosition() {
    pongPlayer_SetSide(this, MatchSlots()->m_bFarSide[m_inputSlotIdx] == 0);
    m_creature->m_mover->Reset(pongPlayer_IsServing(this));
}

/**
 * pongPlayer::SetMoveInput @ 0x82193738 | size: 0xA8 (was UpdateOpponentSwingTiming)
 *
 * For a player in control mode 1: gives the mover of the creature its top speed
 * (and the square of it) and the position of the stick.
 */
void pongPlayer::SetMoveInput(float swingDirection, float swingPower) {
    if (MatchSlots()->m_controlModes[m_inputSlotIdx] != gdGameData::CONTROL_HUMAN)
        return;

    const float value = pongPlayer_GetTopSpeed(this);
    pongMover* const mover = m_creature->m_mover;
    mover->m_topSpeed = value;
    mover->m_topSpeedSquared = value * value;
    pongMover_SetStick(mover, swingDirection, swingPower);
}

/**
 * pongPlayer::HandlePlayerStop @ 0x82195598 | size: 0xF4 (was SendServeOrMovementMessage)
 *
 * Handles a PlayerStopMessage. While the remote player may be moved, the
 * creature walks to the target and stops there, unless it reacts to the point.
 * Otherwise only the marker is placed if hasDirectMovement is set.
 */
void pongPlayer::HandlePlayerStop(vec3* targetVec, uint8_t hasDirectMovement) {
    auto* remotePlayer = m_pMessageHandler;
    if (!remotePlayer->m_isMoveEnabled) {
        if (hasDirectMovement)
            remotePlayer->PlaceMarker(targetVec->x, targetVec->z);
        return;
    }
    if (m_creature->m_blender->IsReactingToPoint())
        return;

    pongMover* const mover = m_creature->m_mover;
    mover->m_stickX = 0.0f;
    mover->m_stickZ = 0.0f;
    mover->m_flags |= pongMover::kUseRemoteRestMatrix;
    remotePlayer->StopAt(*targetVec, false);
}

// ── Serve and hit ────────────────────────────────────────────────────────────

namespace {

/** Function to call later, in guest words. */
struct serveCallback {
    uint32_t m_pObject;    // +0x00
    uint32_t m_pFunction;  // +0x04
    uint32_t m_argument;   // +0x08
    uint32_t m_kind;       // +0x0C  1: function(object), 4: function(object, &result)
};

template <class Function>
serveCallback MakeCallback(pongPlayer* player, Function* function, uint32_t kind) {
    return {static_cast<uint32_t>(reinterpret_cast<uintptr_t>(player)),
            static_cast<uint32_t>(reinterpret_cast<uintptr_t>(function)), 0, kind};
}

pongPlayer* PlayerOfSlot(int32_t slot) {
    return reinterpret_cast<pongPlayer*>(plrPlayerMgr::GetPlayer(slot));
}

}  // namespace

/** pongPlayer_StartServe @ 0x82193190 | size: 0x104. The clip of the serve calls pongPlayer_Serve. */
void pongPlayer_StartServe(pongPlayer* player) {
    rage_DebugLog("pongPlayer::StartServe() %s", pongnet::FormatCurrentTime());
    if (g_pGameData->IsOnlineMatch()) {
        player->m_serveLockTime = FLT_MAX;
        player->m_serveLockReason = 2;
    }
    alignas(16) const serveCallback onServe  = MakeCallback(player, &pongPlayer_Serve, 1);
    alignas(16) const serveCallback isLocked = MakeCallback(player, &pongPlayer_IsServeLocked, 4);
    player->m_creature->StartServe(reinterpret_cast<const vec3*>(&onServe),
                                    reinterpret_cast<const vec3*>(&isLocked));

    player->m_unk18C8 = 1;
    PostGameMessage(msgNet::kServeStarted, PlayerMessageFlags(player->m_inputSlotIdx), 0, nullptr);
    ShotHeader(player->m_inputSlotIdx)->m_isServeReady = 0;
    ShotHeader(player->m_inputSlotIdx)->m_isServeWanted = 0;
}

/**
 * pongPlayer_SendApex @ 0x821984B8 | size: 0x2F4 (was pongPlayer_84B8_g)
 *
 * Announces where the ball stops to rise after the hit, unless it falls from
 * the beginning. The second argument is not used.
 */
void pongPlayer_SendApex(pongPlayer* player, float) {
    const bool isServe = (ShotEntry(player->m_inputSlotIdx)->m_flags & pongBallHitData::kFlagServe) != 0;
    if (player->m_pMessageHandler->IsActive())
        HitTiming(player)->ResetReceived();
    if (isServe)
        return;

    const auto& path = g_pBallPredictManager->GetCorrectedPath()->m_queue.m_ring;
    if (path.m_count <= 1 || !(path.At(1).m_velocity.y > 0.0f))
        return;
    int32_t apex = 1;
    while (apex < path.m_count && path.At(apex).m_velocity.y > 0.0f)
        ++apex;
    const vec3& position = path.At(apex).m_position;
    PostGameMessagef(msgBall::kHitApex, 0xC0, "fff", static_cast<double>(position.x), static_cast<double>(position.y),
                     static_cast<double>(position.z));
}

/** pongPlayer_HitBall @ 0x821981D0 | size: 0x2E8 */
void pongPlayer_HitBall(pongPlayer* player) {
    const float now = CallVirtual<float>(ReadGuestPtr<void>(g_pPongNet, 0x0C), 2);
    rage_DebugLog("%s plyrID = %d %s", "pongPlayer::HitBall", player->m_inputSlotIdx,
                  pongnet::FormatTime(now));

    const int64_t ticks = static_cast<int64_t>(
        __mftb() - FieldAt<uint64_t>(ReadGuestPtr<void>(g_pPongNet, 0x14), 0x48));
    HitTiming(player)->m_hitDelay.AddSample(static_cast<float>(static_cast<double>(ticks)) * 2.0050125e-08f);

    float hitTimeError = 0.0f;
    const int32_t slot = player->m_inputSlotIdx;
    if (ShotEntry(slot)->m_flags & pongBallHitData::kFlagServe) {
        PostGameMessage(msgGame::kServeHit, LocalPlayerMessageFlags(slot), 0, nullptr);
    } else {
        uint32_t isLocal = player->m_isRemote == 0;
        PostGameMessage(msgBall::kHitBall, PlayerMessageFlags(slot), 1, &isLocal);
        ShotEntry(player->m_inputSlotIdx)->m_swingState = 3;
        const float expected = HitTiming(player)->m_estimates.m_average.m_average;
        HitTiming(player)->OnHit(now);
        hitTimeError = now - expected;
    }

    if (player->m_pMessageHandler->IsActive())
        player->m_pMessageHandler->m_isSwingStarted = false;
    player->m_unk1855 = 1;
    player->m_hasHitBall = 1;
    player->m_unk1858 = 0;
    ShotHeader(player->m_inputSlotIdx)->OnHit();
    pongPlayer_SendApex(player, hitTimeError);
    if (IsComputerControlled(player))
        player->m_pActionState->m_pSpin->Clear();

    if (!g_isSwingTimingLogged)
        return;
    player->m_hitLogTime = GetMatchTiming()->m_time;
    rage_DebugLog("Player ID %d just hit the ball at time %f sec", player->m_inputSlotIdx,
                  static_cast<double>(player->m_hitLogTime));
    rage_DebugLog("The elapsed time between anticipation and hit for player%d is %f ms", player->m_inputSlotIdx,
                  static_cast<double>(std::fabs(player->m_anticipationTime - player->m_hitLogTime) * 1000.0f));
    rage_DebugLog("The ellapsed time between player0 and player1 anticipations is %f ms",
                  static_cast<double>(std::fabs(PlayerOfSlot(0)->m_anticipationTime - PlayerOfSlot(1)->m_anticipationTime)
                                       * 1000.0f));
}
