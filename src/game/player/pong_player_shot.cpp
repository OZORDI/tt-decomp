/**
 * pong_player_shot.cpp — Shot targets, serves and their messages
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "pong_player_internal.hpp"

#include "game/creature/pong_mover.hpp"

#include <cmath>

using namespace pongGuest;

extern const float g_floatConstant4;  // @ 0x825C7600  -11.85
extern float g_unk825CBCE0[];         // @ 0x825CBCE0  element 1 is -9.8 once initialised
extern uint32_t g_prngState[2];       // @ 0x825CA2C8  value, carry

extern void pongPlayer_EF38_g(void* tracker, float strengthX, float strengthY, uint32_t unk1C0,
                              float recordValue, uint8_t inPlayMode4, uint8_t side,
                              uint8_t isShotType3);                          // @ 0x8219EF38
extern void pongPlayer_F2A0_g(void* tracker, const void* position);          // @ 0x8219F2A0
extern void pongPlayer_5DF8_g(void* actionState, const void* position,
                              float unk1, float unk2);                       // @ 0x821A5DF8
extern bool  game_C690(pongPlayer* player);                                  // @ 0x8218C690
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
vec3* pongBallHitData::GetTargetPosition(vec3* outPosition, uint8_t ignoreFixedTarget) const {
    if (m_bUseFixedTarget && !ignoreFixedTarget) {
        *outPosition = m_fixedTarget;
        return outPosition;
    }

    const pongTableDims* table = TableDims();
    vec3 cornerA, cornerB;
    table->GetZoneCorners(m_side, &cornerA, &cornerB, 0, 0);

    float height = 0.0f;
    if (void* ball = ReadGuestPtr<void>(GuestPtr<void>(g_gameBallStatePtr), 0))
        height = FieldAt<float>(ReadGuestPtr<void>(ReadGuestPtr<void>(ball, 0x04), 0x0C), 0x08);

    const vec3& from = m_side ? cornerB : cornerA;
    const vec3& to   = m_side ? cornerA : cornerB;
    outPosition->x = __builtin_fmaf((to.x - from.x) * (m_tableTargetPos[0] + 1.0f), 0.5f, from.x);
    outPosition->y = table->m_surfaceY + height;
    outPosition->z = __builtin_fmaf((to.z - from.z) * (m_tableTargetPos[1] + 1.0f), 0.5f, from.z);
    return outPosition;
}

/** pongBallHitData::UpdateWorldTarget @ 0x821D62A8 | size: 0x60 */
void pongBallHitData::UpdateWorldTarget(uint8_t ignoreFixedTarget) {
    vec3 target = {};
    GetTargetPosition(&target, ignoreFixedTarget);
    m_worldTargetPos = {
        target.x + m_tableTargetError.x + m_tableTargetKick.x,
        target.y + m_tableTargetError.y + m_tableTargetKick.y,
        target.z + m_tableTargetError.z + m_tableTargetKick.z,
        target._pad + m_tableTargetError._pad + m_tableTargetKick._pad,
    };
}

/** pongBallHitData::UpdateWorldTargetWithoutKick @ 0x821D6308 | size: 0x54 */
void pongBallHitData::UpdateWorldTargetWithoutKick() {
    vec3 target = {};
    GetTargetPosition(&target, 0);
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
 * pongPlayer_6A98_g @ 0x821A6A98 | size: 0xE4
 *
 * Draws two new random values (base + range * [0, 1)) and restarts what counts
 * towards them. The object type is not established.
 */
void pongPlayer_6A98_g(void* object) {
    struct RandomTimers {
        uint32_t m_unk00;       // +0x00
        float    m_firstValue;  // +0x04
        float    m_firstBase;   // +0x08
        uint8_t  _pad0C[4];     // +0x0C
        float    m_firstRange;  // +0x10
        float    m_unk14;       // +0x14
        float    m_unk18;       // +0x18  restored from +0x14
        uint8_t  _pad1C[20];    // +0x1C
        float    m_unk30;       // +0x30
        float    m_unk34;       // +0x34
        uint8_t  m_unk38;       // +0x38
        uint8_t  m_unk39;       // +0x39
        uint8_t  _pad3A[2];     // +0x3A
        float    m_secondBase;  // +0x3C
        float    m_secondRange; // +0x40
        float    m_secondValue; // +0x44
        float    m_unk48;       // +0x48
        uint8_t  m_unk4C;       // +0x4C
        uint8_t  m_unk4D;       // +0x4D
    };
    static_assert(sizeof(RandomTimers) == 0x50, "layout");

    const auto random = [](float base, float range) {
        const uint64_t next = static_cast<uint64_t>(g_prngState[0]) * 0x5CDCFAA7u + g_prngState[1];
        g_prngState[0] = static_cast<uint32_t>(next);
        g_prngState[1] = static_cast<uint32_t>(next >> 32);
        const float bits = static_cast<float>(g_prngState[0] & 0x7FFFFF);
        return __builtin_fmaf(bits * range, 1.0f / 8388608.0f, base);  // @ 0x82079E68
    };

    RandomTimers* timers = static_cast<RandomTimers*>(object);
    timers->m_unk38 = 0;
    timers->m_unk18 = timers->m_unk14;
    timers->m_unk39 = 0;
    timers->m_firstValue = random(timers->m_firstBase, timers->m_firstRange);
    timers->m_unk34 = 0.0f;
    timers->m_unk30 = 0.0f;

    timers->m_unk48 = 0.0f;
    timers->m_unk4C = 0;
    timers->m_unk4D = 1;
    timers->m_secondValue = random(timers->m_secondBase, timers->m_secondRange);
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

    pongPlayer_EF38_g(m_pSwingTracker, m_swingStrengthX, m_swingStrengthY, m_unk1C0, recordValue,
                      m_playMode == 4, slots->m_side[slot], ShotEntry(slot)->m_swingType == 3);
    pongPlayer_F2A0_g(m_pSwingTracker, &FieldAt<vec3>(slots->m_pTransform[slot], 0x30));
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
    pongPlayer_5DF8_g(m_pActionState, restMatrix + 12, 10.0f, 0.25f);  // @ 0x825C8A50, 0x825C8080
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
    static_cast<pongMover*>(m_pOpponent->m_pPhysicsBound)->Reset(game_C690(this));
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
