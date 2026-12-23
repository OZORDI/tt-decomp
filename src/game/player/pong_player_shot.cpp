/**
 * pong_player_shot.cpp — Shot targets, serves and their messages
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "ai_player.hpp"
#include "pong_player_internal.hpp"

#include "pong_hit_timing.hpp"

#include "game/creature/pong_mover.hpp"
#include "game/network/pong_net_game_access.hpp"
#include "game/pong_lerp_queue.hpp"
#include "rage/grc_setup_types.h"

#include <cfloat>
#include <cmath>

using namespace pongGuest;

extern const float g_floatConstant4;  // @ 0x825C7600  -11.85
extern float g_unk825CBCE0[];         // @ 0x825CBCE0  element 1 is -9.8 once initialised
extern uint32_t g_prngState[2];       // @ 0x825CA2C8  value, carry

extern void*   g_pPongNet;            // @ 0x8271A328
extern void*   g_pPlayerMgr;          // @ 0x82606430
extern uint8_t g_unk8260642E;         // @ 0x8260642E  log the times of a swing

extern void PostGameMessagef(int messageId, int flags, const char* format, ...);              // @ 0x8225E480
extern void  pg_2758_w(void* entryHeader);                                                    // @ 0x82282758
extern void  pongPlayer_Serve(pongPlayer* player);                                            // @ 0x82193298
extern void  pongPlayer_IsServeLocked(pongPlayer* player, uint32_t* result);                  // @ 0x82198A48
extern bool  pongPlayer_IsServing(const pongPlayer* player);                                  // @ 0x8218C690
extern float pongPlayer_C7A8_g(pongPlayer* player);                          // @ 0x8218C7A8
extern void  pongPlayer_B088_2hr(void* physicsBound, float velocityX,
                                 float velocityZ);                           // @ 0x820CB088
extern void ServeStartedMessage_CFE8_2h(void* messageHandler, const vec3* position,
                                        int unk);                            // @ 0x8239CFE8
extern void PlayerMovementMessage_D258_2hr(void* messageHandler, float x,
                                           float z);                         // @ 0x8239D258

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
    if (void* ball = ReadGuestPtr<void>(GuestPtr<void>(g_gameBallStatePtr), 0))
        height = FieldAt<float>(ReadGuestPtr<void>(ReadGuestPtr<void>(ball, 0x04), 0x0C), 0x08);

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
    const float first   = g_unk825CBCE0[1];
    m_gravity = __builtin_fmaf(g_floatConstant4 - first, std::fabs(clamped), first);
}

/**
 * pongPlayer::UpdateSwingTrajectory @ 0x82192CD0 | size: 0xB4
 *
 * Passes the swing strength and the player's position to the swing tracker.
 */
void pongPlayer::UpdateSwingTrajectory() {
    const pongMatchSlots* slots = MatchSlots();
    const int32_t slot = m_inputSlotIdx;
    const void* record = plrPlayerMgr_GetCharData(g_pGameData, static_cast<uint32_t>(slot));
    const float recordValue = FieldAt<float>(ReadGuestPtr<void>(record, 0x28), 0x9C);

    static_cast<pongSwingTracker*>(m_pSwingTracker)->UpdateAim(m_swingStrengthX, m_swingStrengthY, GuestPtr<void>(m_unk1C0), recordValue,
                      m_playMode == 4, slots->m_side[slot], ShotEntry(slot)->m_swingType == 3);
    static_cast<pongSwingTracker*>(m_pSwingTracker)->ApplyAim(&FieldAt<float>(slots->m_pTransform[slot], 0x30));
}

/**
 * pongPlayer::InitMovementAndContact @ 0x82195D50 | size: 0x9C
 *
 * Returns to play mode 0. For a player in control mode 0, or one that
 * pongPlayer_5B60_gen accepts, the action state is also given the opponent's
 * rest position.
 */
void pongPlayer::InitMovementAndContact() {
    pongPlayer_SetPlayMode(this, 0);
    if (MatchSlots()->m_controlMode[m_inputSlotIdx] != 0 && !pongPlayer_5B60_gen(this))
        return;

    float restMatrix[16];
    pongMover::CalcInitMatrix(restMatrix, static_cast<pongMover*>(m_pOpponent->m_pPhysicsBound),
                              false);
    static_cast<aiPlayer*>(m_pActionState)->WalkTo(reinterpret_cast<vec3*>(restMatrix + 12), 10.0f, 0.25f);  // @ 0x825C8A50, 0x825C8080
}

/**
 * pongPlayer::UpdateServeSpeed @ 0x8218CD48 | size: 0xB8
 *
 * Writes the opponent's serve speed. It comes from the entry after the current
 * one in the match state's list, which has a value for each player. It is 1
 * when there is no such entry or byte 6 of the match configuration is 0.
 */
void pongPlayer::UpdateServeSpeed() {
    const int32_t current = FieldAt<int32_t>(g_pCamShotMgr, 0x1C);
    const int32_t count   = FieldAt<int32_t>(g_pCamShotMgr, 0x08);

    float speed = g_kFloatOne;
    if (current >= 0 && current < count - 1 && FieldAt<uint8_t>(g_pMatchConfig, 6)) {
        const uint32_t* entries = ReadGuestPtr<uint32_t>(g_pCamShotMgr, 0x0C);
        const void* values = ReadGuestPtr<void>(
            ReadGuestPtr<void>(GuestPtr<void>(entries[current + 1]), 0x08), 0x28);
        const int32_t firstPlayer = MatchSlots()->m_side[0] ^ FieldAt<uint8_t>(g_pMatchConfig, 5);
        speed = FieldAt<float>(values, firstPlayer == m_inputSlotIdx ? 0x18 : 0x1C);
    }
    m_pOpponent->m_serveSpeed = speed;
}

/**
 * pongPlayer::ResetServePosition @ 0x821936D8 | size: 0x60
 *
 * Moves the player to the other court side and returns the creature at
 * m_pOpponent to its rest position.
 */
void pongPlayer::ResetServePosition() {
    pongPlayer_3628_g(this, MatchSlots()->m_side[m_inputSlotIdx] == 0);
    static_cast<pongMover*>(m_pOpponent->m_pPhysicsBound)->Reset(pongPlayer_IsServing(this));
}

/**
 * pongPlayer::UpdateOpponentSwingTiming @ 0x82193738 | size: 0xA8
 *
 * For a player in control mode 1: stores a value and its square at +0x48 and
 * +0x4C of the opponent's bound and requests a movement from it.
 */
void pongPlayer::UpdateOpponentSwingTiming(float swingDirection, float swingPower) {
    if (MatchSlots()->m_controlMode[m_inputSlotIdx] != 1)
        return;

    const float value = pongPlayer_C7A8_g(this);
    void* bound = m_pOpponent->m_pPhysicsBound;
    FieldAt<float>(bound, 0x48) = value;
    FieldAt<float>(bound, 0x4C) = value * value;
    pongPlayer_B088_2hr(bound, swingDirection, swingPower);
}

/**
 * pongPlayer::SendServeOrMovementMessage @ 0x82195598 | size: 0xF4
 *
 * With the byte at +0x16B of the message handler set, stops the opponent's
 * bound and reports a started serve, unless the opponent's second creature
 * state is active. Otherwise sends X and Z of the target as a movement if
 * hasDirectMovement is set.
 */
void pongPlayer::SendServeOrMovementMessage(vec3* targetVec, uint8_t hasDirectMovement) {
    if (!FieldAt<uint8_t>(m_pMessageHandler, 0x16B)) {
        if (hasDirectMovement)
            PlayerMovementMessage_D258_2hr(m_pMessageHandler, targetVec->x, targetVec->z);
        return;
    }
    if (m_pOpponent->m_pPlayerState->IsCreatureState2Active())
        return;

    void* bound = m_pOpponent->m_pPhysicsBound;
    FieldAt<float>(bound, 0x20) = 0.0f;
    FieldAt<float>(bound, 0x24) = 0.0f;
    FieldAt<uint8_t>(bound, 0x40) |= 0x10;
    ServeStartedMessage_CFE8_2h(m_pMessageHandler, targetVec, 0);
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
    const int32_t index = FieldAt<int32_t>(g_pPlayerMgr, 0x84 + 4 * slot);
    return ReadGuestPtr<pongPlayer>(g_pPlayerMgr, 0x74 + 4 * index);
}

}  // namespace

/** pongPlayer_StartServe @ 0x82193190 | size: 0x104. The clip of the serve calls pongPlayer_Serve. */
void pongPlayer_StartServe(pongPlayer* player) {
    nop_8240E6D0("pongPlayer::StartServe() %s", pongnet::FormatCurrentTime());
    if (static_cast<uint8_t>(io_Input_poll_9D68(g_pGameData))) {
        player->m_unk17E8 = FLT_MAX;
        player->m_unk17EC = 2;
    }
    alignas(16) const serveCallback onServe  = MakeCallback(player, &pongPlayer_Serve, 1);
    alignas(16) const serveCallback isLocked = MakeCallback(player, &pongPlayer_IsServeLocked, 4);
    player->m_pOpponent->SetupRecoverySlots(reinterpret_cast<const vec3*>(&onServe),
                                            reinterpret_cast<const vec3*>(&isLocked));

    player->m_unk18C8 = 1;
    PostGameMessage(0x380B, PlayerMessageFlags(player->m_inputSlotIdx), 0, nullptr);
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
    if (FieldAt<int32_t>(player->m_pMessageHandler, 0x60) == 1)
        HitTiming(player)->ResetReceived();
    if (isServe)
        return;

    const auto& path = ReadGuestPtr<gdBallPredictData>(g_pBallPredictManager, 0x14)->m_queue.m_ring;
    if (path.m_count <= 1 || !(path.At(1).m_velocity.y > 0.0f))
        return;
    int32_t apex = 1;
    while (apex < path.m_count && path.At(apex).m_velocity.y > 0.0f)
        ++apex;
    const vec3& position = path.At(apex).m_position;
    PostGameMessagef(0x26, 0xC0, "fff", static_cast<double>(position.x), static_cast<double>(position.y),
                     static_cast<double>(position.z));
}

/** pongPlayer_HitBall @ 0x821981D0 | size: 0x2E8 */
void pongPlayer_HitBall(pongPlayer* player) {
    const float now = CallVirtual<float>(ReadGuestPtr<void>(g_pPongNet, 0x0C), 2);
    pongnet::FormatTime(pongnet::g_timeText, now);
    nop_8240E6D0("%s plyrID = %d %s", "pongPlayer::HitBall", player->m_inputSlotIdx, pongnet::g_timeText);

    const int64_t ticks = static_cast<int64_t>(
        __mftb() - FieldAt<uint64_t>(ReadGuestPtr<void>(g_pPongNet, 0x14), 0x48));
    HitTiming(player)->m_unk3E4.AddSample(static_cast<float>(static_cast<double>(ticks)) * 2.0050125e-08f);

    float hitTimeError = 0.0f;
    const int32_t slot = player->m_inputSlotIdx;
    if (ShotEntry(slot)->m_flags & pongBallHitData::kFlagServe) {
        PostGameMessage(0x821, LocalPlayerMessageFlags(slot), 0, nullptr);
    } else {
        uint32_t isLocal = player->m_unk1D4 == 0;
        PostGameMessage(0x21, PlayerMessageFlags(slot), 1, &isLocal);
        ShotEntry(player->m_inputSlotIdx)->m_unk0D0 = 3;
        const float expected = HitTiming(player)->m_estimates.m_average.m_average;
        HitTiming(player)->OnHit(now);
        hitTimeError = now - expected;
    }

    if (FieldAt<int32_t>(player->m_pMessageHandler, 0x60) == 1)
        FieldAt<uint8_t>(player->m_pMessageHandler, 0x16A) = 0;
    player->m_unk1855 = 1;
    player->m_unk026 = 1;
    player->m_unk1858 = 0;
    pg_2758_w(ShotHeader(player->m_inputSlotIdx));
    pongPlayer_SendApex(player, hitTimeError);
    if (IsComputerControlled(player))
        static_cast<aiPlayer*>(player->m_pActionState)->m_pSpin->Clear();

    if (!g_unk8260642E)
        return;
    player->m_hitLogTime = FieldAt<float>(g_pongMatchTiming, 0x30);
    nop_8240E6D0("Player ID %d just hit the ball at time %f sec", player->m_inputSlotIdx,
                 static_cast<double>(player->m_hitLogTime));
    nop_8240E6D0("The elapsed time between anticipation and hit for player%d is %f ms", player->m_inputSlotIdx,
                 static_cast<double>(std::fabs(player->m_anticipationTime - player->m_hitLogTime) * 1000.0f));
    nop_8240E6D0("The ellapsed time between player0 and player1 anticipations is %f ms",
                 static_cast<double>(std::fabs(PlayerOfSlot(0)->m_anticipationTime - PlayerOfSlot(1)->m_anticipationTime)
                                     * 1000.0f));
}
