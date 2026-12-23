/**
 * pong_player_remote.cpp — what the network messages do with a player
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Movement, serve and swing of a player that another machine controls, the
 * state that both machines keep equal, and the serve itself.
 */
#include <cfloat>
#include <cmath>
#include <initializer_list>

#include "anim/pcr_serve_blender.hpp"
#include "game/ball/pong_ball_internal.hpp"
#include "game/network/pong_net_game_access.hpp"
#include "game/network/pong_remote_player.hpp"
#include "game/player/pong_blender.hpp"
#include "game/player/pong_player_internal.hpp"
#include "physics/ph_collider.hpp"

extern float g_gravity[];                 // @ 0x825CBCE0 — element 1 is the gravity, -9.8
extern void* g_pPlayerMgr;                // @ 0x82606430
extern "C" float g_cm_frameRate;          // @ 0x825CAEC4

extern "C" void* pongPlayerState_GetActiveSwing(pongPlayer* playerState);  // @ 0x820CE000 (was pongPlayer_E000_g)
void game_3860(void* gameState, int unused, const char* caller);          // @ 0x821D3860

using pongGuest::CallVirtual;
using pongGuest::FieldAt;
using pongGuest::ReadGuestPtr;
using pongnet::Field;
using pongnet::ToGuest;

namespace {

pongRemotePlayer* GetRemotePlayer(pongPlayer* player) {
    return static_cast<pongRemotePlayer*>(player->m_pMessageHandler);
}

/** Function with its argument, as the recovery state keeps it. */
struct alignas(16) serveCallback {
    uint32_t m_argument;     // +0x00
    uint32_t m_function;     // +0x04
    uint32_t m_unk08;        // +0x08
    uint32_t m_unk0C;        // +0x0C  1 for the serve itself, 4 for the test whether it has to wait
};

}  // namespace

/** pongRemotePlayer_StartJunkSwing @ 0x82195690 | size: 0x98 */
void pongRemotePlayer_StartJunkSwing(pongPlayer* player, float delay) {
    pongRemotePlayer* remotePlayer = GetRemotePlayer(player);
    if (!remotePlayer->IsActive()) {
        return;
    }
    const int32_t playMode = remotePlayer->m_pPlayer->m_playMode;
    if (playMode == 2 || playMode == 3) {
        nop_8240E6D0("Cannot Junk Swing in this move mode %d", playMode);
        return;
    }
    nop_8240E6D0("\nPlayer %d %s", remotePlayer->m_pPlayer->m_inputSlotIdx,
                 "pongRemotePlayer::StartJunkSwing");
    pongPlayer_ProcessSwingInput(remotePlayer->m_pPlayer->m_pOpponent, delay);
}

/** pongPlayer_IsServeLocked @ 0x82198A48 | size: 0x78 */
void pongPlayer_IsServeLocked(pongPlayer* player, uint32_t* result) {
    if (result == nullptr) {
        return;
    }
    const bool hasInput = static_cast<uint8_t>(io_Input_poll_9D68(g_pGameData)) != 0;
    *result = hasInput && Field<int32_t>(player, 0x17EC) != 0 ? 1 : 0;
}

/** pongPlayer_StartRemoteServe @ 0x82195728 | size: 0xD4 */
void pongPlayer_StartRemoteServe(pongPlayer* player, float time, const vec3& position,
                                 const vec3& target) {
    if (!GetRemotePlayer(player)->IsActive()) {
        return;
    }
    pongnet::LockServe(player, 2);
    pongRemotePlayer* remotePlayer = GetRemotePlayer(player);
    remotePlayer->m_unk16A = true;
    remotePlayer->StopAt(position, true);

    serveCallback onServe = {ToGuest(remotePlayer),
                             ToGuest(reinterpret_cast<void*>(&pongRemotePlayer::ServeCallback)), 0, 1};
    pongPlayer* owner = remotePlayer->m_pPlayer;
    serveCallback isLocked = {ToGuest(owner), ToGuest(reinterpret_cast<void*>(&pongPlayer_IsServeLocked)), 0, 4};
    owner->m_pOpponent->SetupRecoverySlots(reinterpret_cast<const vec3*>(&onServe),
                                           reinterpret_cast<const vec3*>(&isLocked));
    void* bound = owner->m_pOpponent->m_pPhysicsBound;
    Field<float>(bound, 0x10) = target.x;
    Field<float>(bound, 0x14) = target.z;
}

// ── Movement ────────────────────────────────────────────────────────────────

/**
 * pongPlayer_MoveRemotePlayer @ 0x821954B0 | size: 0xE4
 *
 * Moves a remote player. Its counterpart for PlayerStopMessage is 0x82195598,
 * pongPlayer::SendServeOrMovementMessage.
 */
void pongPlayer_MoveRemotePlayer(pongPlayer* player, const vec3& position, const vec3& velocity,
                                 bool placeMarker) {
    pongRemotePlayer* remotePlayer = GetRemotePlayer(player);
    if (!remotePlayer->m_unk16B) {
        if (placeMarker) {
            remotePlayer->PlaceMarker(position.x, position.z);
        }
        return;
    }
    pongPlayer* creature = player->m_pOpponent;
    if (creature->m_pPlayerState->IsCreatureState2Active()) {
        return;
    }
    Field<float>(creature->m_pPhysicsBound, 0x20) = 0.0f;
    Field<float>(creature->m_pPhysicsBound, 0x24) = 0.0f;
    Field<uint8_t>(creature->m_pPhysicsBound, 0x40) |= 0x10;
    GetRemotePlayer(player)->MoveTo(position, velocity);
}

/**
 * pongCreature_MoveTo @ 0x820C7DB8 | size: 0x1A0
 *
 * Places a character at once, together with the points of its cloth.
 */
void pongCreature_MoveTo(pongPlayer* creature, const vec3* position) {
    constexpr int kUpdateBody = 11;
    const int32_t slot = creature->m_swingInputSlot;
    const auto& oldPosition = FieldAt<vec3>(g_pGameData->GetPlayerMatrix(slot), 0x30);
    const vec3 move = {position->x - oldPosition.x, position->y - oldPosition.y,
                       position->z - oldPosition.z, position->_pad - oldPosition._pad};

    const auto moveCloth = [&move](void* cloth) {
        void* points = &FieldAt<uint8_t>(cloth, 0x0C);
        const int count = FieldAt<uint16_t>(points, 0x14);
        for (int index = 0; index < count; ++index) {
            for (const int array : {0x10, 0x18}) {   // current and previous positions
                vec3& point = ReadGuestPtr<vec3>(points, array)[index];
                point = {point.x + move.x, point.y + move.y, point.z + move.z,
                         point._pad + move._pad};
            }
        }
    };
    void* clothes = ReadGuestPtr<void>(ReadGuestPtr<void>(creature, 0xA0), 0x14);
    void* first = ReadGuestPtr<void>(clothes, 0xD8);
    void* second = ReadGuestPtr<void>(clothes, 0xDC);
    if (first != nullptr) {
        moveCloth(ReadGuestPtr<void>(first, 0x24));
    }
    if (second != nullptr) {
        moveCloth(ReadGuestPtr<void>(second, 0x24));
    }
    const int32_t character = FieldAt<int32_t>(g_pPlayerMgr, (slot + 33) * 4);
    void* player = ReadGuestPtr<void>(g_pPlayerMgr, (character + 29) * 4);
    if (void* third = ReadGuestPtr<void>(player, 0x1800)) {
        void* parts = ReadGuestPtr<void>(third, 0x24);
        moveCloth(ReadGuestPtr<void>(ReadGuestPtr<void>(parts, 0), 0x140));
    }

    void* body = creature->m_pPhysicsBody;
    FieldAt<vec3>(body, 0x40) = *position;
    CallVirtual(pongnet::FromGuest(g_pPhLevel), kUpdateBody,
                static_cast<uint32_t>(FieldAt<uint16_t>(body, 0x08)));
}

// ── State that both machines keep equal ─────────────────────────────────────

namespace {

/** Callback of a synced value. The thunks are at 0x82199188 to 0x821991E8. */
template <void (pongPlayer::*Mark)()>
void MarkDirty(void* player) {
    (static_cast<pongPlayer*>(player)->*Mark)();
}

template <void (pongPlayer::*Mark)()>
void SetCallback(gdGameData::NotifiedFlag& flag, pongPlayer* player, bool isEnabled) {
    flag.m_pListener = isEnabled ? player : nullptr;
    flag.m_pOnChange = isEnabled ? &MarkDirty<Mark> : nullptr;
}

template <void (pongPlayer::*Mark)(), class Synced>
void SetCallback(Synced& value, pongPlayer* player, bool isEnabled) {
    value.m_pCallbackArg = isEnabled ? player : nullptr;
    value.m_pOnChange = isEnabled ? reinterpret_cast<void*>(&MarkDirty<Mark>) : nullptr;
}

gdGameData::NotifiedFlag& GetSyncByte(pongPlayer* player) {
    return FieldAt<gdGameData::NotifiedFlag>(player, 0x1978);
}

}  // namespace

/**
 * pongPlayer_SetNetDirtyTracking @ 0x82192950 | size: 0x190
 *
 * Whether a change of one of the seven synced values of the player sets its bit
 * in m_netDirtyFlags. Clears the bits.
 */
void pongPlayer_SetNetDirtyTracking(pongPlayer* player, bool isEnabled) {
    gdGameData::NotifiedFlag* columns = MatchSlots()->m_unkAC[player->m_inputSlotIdx];
    player->m_bNetDirtyEnabled = isEnabled;
    SetCallback<&pongPlayer::MarkNetDirtyPosition>(SwingLogic(player)->m_valueA, player, isEnabled);
    SetCallback<&pongPlayer::MarkNetDirtyRotation>(SwingLogic(player)->m_valueB, player, isEnabled);
    SetCallback<&pongPlayer::MarkNetDirtyVelocity>(SwingLogic(player)->m_word, player, isEnabled);
    SetCallback<&pongPlayer::MarkNetDirtyAnimation>(columns[0], player, isEnabled);
    SetCallback<&pongPlayer::MarkNetDirtyShotState>(columns[1], player, isEnabled);
    SetCallback<&pongPlayer::MarkNetDirtyStamina>(columns[2], player, isEnabled);
    SetCallback<&pongPlayer::MarkNetDirtyScore>(GetSyncByte(player), player, isEnabled);
    player->m_netDirtyFlags = 0;
}

/**
 * pongPlayer_ReadSyncedValues @ 0x821952C0 | size: 0x1F0
 *
 * Stores the values of a PlayerUpdateMessage. The tag of the block has one bit
 * for each value that follows.
 */
void pongPlayer_ReadSyncedValues(pongPlayer* player, netDataBlock& block) {
    const int present = block.m_tag;
    const bool wasTracking = player->m_bNetDirtyEnabled != 0;
    plrSwingLogic& record = *SwingLogic(player);
    block.m_readPosition = 0;
    pongPlayer_SetNetDirtyTracking(player, false);

    if (present & 0x01) {
        const float value = block.Take<float>();
        pongSync_SetFloat(&record.m_valueA, &value);
    }
    if (present & 0x02) {
        const float value = block.Take<float>();
        pongSync_SetFloat(&record.m_valueB, &value);
    }
    if (present & 0x04) {
        const auto value = static_cast<uint32_t>(static_cast<int32_t>(block.Take<int8_t>()));
        pongSync_SetWord(&record.m_word, &value);
    }
    for (int column = 0; column < 3; ++column) {
        if (present & (0x08 << column)) {
            const bool isTracked = block.Take<uint8_t>() != 0;
            if (isTracked) {
                pongMatchSlots_SetTrackedColumn(MatchSlots(), player->m_inputSlotIdx, column);
            } else {
                pongMatchSlots_ResetTrackedColumns(MatchSlots(), player->m_inputSlotIdx);
            }
        }
    }
    if (present & 0x40) {
        const uint8_t value = block.Take<uint8_t>();
        pongSync_SetByte(&GetSyncByte(player), &value);
    }
    pongPlayer_SetNetDirtyTracking(player, wasTracking);
    block.m_readPosition = -1;
}

// ── Time of the next hit ────────────────────────────────────────────────────

/** pongPlayer_GetSwingHitTime @ 0x82194CB0 | size: 0x80. Match time, -FLT_MAX without a swing. */
bool pongPlayer_GetSwingHitTime(pongPlayer* player, float* time) {
    const auto* hitTime = static_cast<const float*>(pongPlayerState_GetActiveSwing(player->m_pOpponent->m_pPlayerState));
    if (hitTime != nullptr && *hitTime > 0.0f) {
        *time = *hitTime;
        return true;
    }
    *time = -FLT_MAX;
    return false;
}

/**
 * pongPlayer_GetHitTime @ 0x82194D30 | size: 0x90
 *
 * The same, moved to the end of a frame while the match clock runs in steps.
 */
bool pongPlayer_GetHitTime(pongPlayer* player, float* time) {
    if (FieldAt<int32_t>(g_pongMatchTiming, 0x38) == 0) {
        return pongPlayer_GetSwingHitTime(player, time);
    }
    const bool hasSwing = pongPlayer_GetSwingHitTime(player, time);
    if (hasSwing) {
        const float now = FieldAt<float>(g_pongMatchTiming, 0x30);
        const float frames = std::ceil(g_cm_frameRate * (*time - now));
        *time = std::fma(frames, g_cm_frameTime, FieldAt<float>(g_pongMatchTiming, 0x30));
    }
    return hasSwing;
}

namespace {

struct statistic {
    FloatAverager<20> m_average;   // +0x00
    float             m_maximum;   // +0xC4
    float             m_minimum;   // +0xC8
};

}  // namespace

/**
 * pongPlayer_EstimateHitTime @ 0x821A6E40 | size: 0xE0
 *
 * Network time at which the other machine should learn of a hit at `hitTime`,
 * a match time. `statistics` is the object at +0x1F8 of a player. The last
 * argument is not used.
 */
float pongPlayer_EstimateHitTime(void* statistics, float hitTime, int32_t /*unused*/) {
    const auto record = [](statistic& values, float value) {
        values.m_average.AddSample(value);
        if (value > values.m_maximum) {
            values.m_maximum = value;
        }
        if (value < values.m_minimum) {
            values.m_minimum = value;
        }
    };
    float delay = Field<FloatAverager<20>>(statistics, 0x3E4).m_average;
    if (delay == 0.0f) {
        delay = Field<FloatAverager<20>>(statistics, 0x000).m_average;
    }
    const float timeLeft = hitTime - FieldAt<float>(g_pongMatchTiming, 0x30);
    const float frameRatio = pongnet::GetMainClock()->m_pFrameTime->m_frameTimeRatio;
    const float now = pongnet::GetClock()->GetTime();

    const float estimate = std::fma(frameRatio, timeLeft, now) + delay;
    record(Field<statistic>(statistics, 0xBAC), estimate);
    const float corrected = Field<FloatAverager<20>>(statistics, 0xD44).m_average + estimate;
    record(Field<statistic>(statistics, 0xC78), corrected);
    return corrected;
}

// ── Serve ───────────────────────────────────────────────────────────────────

namespace {

pongPhysInst* GetBall(pongPlayer* player) {
    return pongGuest::GuestPtr<pongPhysInst>(player->m_unk1C0);
}

pongPhysCollider* FindActiveBall(pongPlayer* player) {
    return ActiveCollider(ReadGuestPtr<void>(g_phSimulatorPtr, 0x04), GetBall(player)->m_levelIndex);
}

pongPhysCollider* ActivateBall(pongPlayer* player) {
    return phSimulator_ActivateInst(g_phSimulatorPtr, GetBall(player)->m_levelIndex, 0, 0, 0, 0);
}

}  // namespace

/** pongPlayer_GetBallCollider @ 0x821925C8 | size: 0xA0. Activates the ball if necessary. */
pongPhysCollider* pongPlayer_GetBallCollider(pongPlayer* player) {
    pongPhysCollider* collider = FindActiveBall(player);
    return collider != nullptr ? collider : ActivateBall(player);
}

/** pongPlayer_PlaceBallInHand @ 0x8218EAA8 | size: 0xF8 */
void pongPlayer_PlaceBallInHand(pongPlayer* player, pongPhysCollider* collider) {
    alignas(16) vec3 matrix[4];
    pongBlender_GetHeldBallMatrix(player->m_pOpponent->m_pPlayerState, reinterpret_cast<phMat44*>(matrix));
    pongPhysInst* ball = GetBall(player);
    CallVirtual(ball, 3, &ball->m_matrix[0]);

    for (int row = 0; row < 4; ++row) {
        GetBall(player)->m_matrix[row] = matrix[row];
    }
    ball = GetBall(player);
    FieldAt<vec3>(ball, 0xB0) = FieldAt<vec3>(ball, 0xA0);
    FieldAt<vec3>(ball, 0xA0) = {};
    if (collider != nullptr) {
        CallVirtual(collider, 1);
    }
    CallVirtual(pongnet::FromGuest(g_pPhLevel), 11,
                static_cast<uint32_t>(GetBall(player)->m_levelIndex));
}

/** pongPlayer_EnterServeMode @ 0x82192668 | size: 0x1B0 */
void pongPlayer_EnterServeMode(pongPlayer* player) {
    pongPhysCollider* collider = FindActiveBall(player);
    if (collider == nullptr) {
        if (FieldAt<int32_t>(ReadGuestPtr<void>(g_pBallPredictManager, 0x14), 0x25A8) > 0) {
            game_3860(g_pBallPredictManager, 1, "pongPlayer::EnterServeMode");
        }
        collider = ActivateBall(player);
    }
    const int32_t controlMode = MatchSlots()->m_controlModes[player->m_inputSlotIdx];
    if ((controlMode == 1 && !pongPlayer_5B60_gen(player)) || controlMode == 2) {
        pongPlayer_PlaceBallInHand(player, collider);
        pongPlayer_SetPlayMode(player, 2);
        return;
    }
    if (controlMode != 0 && !pongPlayer_5B60_gen(player)) {
        return;
    }
    const float unk = FieldAt<float>(ReadGuestPtr<void>(player->m_pActionState, 0x34), 0x04);
    if (unk <= 0.0f && (player->m_playMode == 2 || player->m_playMode == 4)) {
        return;
    }
    pongPlayer_SetPlayMode(player, 2);
}

/**
 * pongPlayer_ThrowBall @ 0x821934A0 | size: 0x114
 *
 * Gives the ball the velocity that takes it to the position of the serve hit in
 * `time` seconds.
 */
void pongPlayer_ThrowBall(pongPlayer* player, pongPhysCollider* collider, float time) {
    const float halfGravity = g_gravity[1] * 0.5f;
    const auto* serves = ReadGuestPtr<pcrServeBlender>(player->m_pOpponent->m_pPlayerState, 0x80);
    alignas(16) const vec3 target = serves->GetBallContactPosition();
    const vec3& position = FieldAt<vec3>(collider, 0xD0);
    const float mass = collider->m_unk064;

    const float scale = 1.0f / time;
    const float velocityY = (target.y - position.y) * scale - halfGravity * time;
    alignas(16) const vec3 impulse = {(target.x - position.x) * scale * mass, velocityY * mass,
                                      (target.z - position.z) * scale * mass, 0.0f};
    CallVirtual(collider, 1);
    reinterpret_cast<rage::phCollider*>(collider)->ApplyImpulseNow(reinterpret_cast<const phVec4*>(&impulse),
                                                            reinterpret_cast<const phVec4*>(&position));
}

/**
 * pongSwingTracker_CorrectServeTarget @ 0x8219FBD8 | size: 0x100
 *
 * A ball that is thrown behind the end of the table needs a target further
 * away from the net.
 */
void pongSwingTracker_CorrectServeTarget(pongSwingTracker* tracker, pongPhysCollider* collider) {
    constexpr float kMargin = 0.1f;
    const float ballZ = std::fabs(FieldAt<vec3>(collider, 0xD0).z);
    const float extentZ = TableDims()->m_extentZ;
    if (!(ballZ > extentZ - kMargin)) {
        return;
    }
    const int32_t slot = tracker->m_pOwner->m_inputSlotIdx;
    pongBallHitData* shot = ShotEntry(slot);
    float targetZ = ballZ - extentZ + kMargin;
    if (!(std::fabs(shot->m_worldTargetPos.z) < targetZ)) {
        return;
    }
    if (MatchSlots()->m_unk40[slot] != 0) {
        targetZ = -targetZ;
    }
    const float* zone = TableDims()->m_defaultZone;
    const float zoneLength = (zone[2] + zone[1]) * (extentZ * 0.5f);
    const float offset = (targetZ - shot->m_worldTargetPos.z) / zoneLength;
    shot->m_tableTargetPos[1] =
        pongGuest::ClampToRange(std::fma(offset, 2.0f, shot->m_tableTargetPos[1]), -1.0f, 1.0f);
}

/** pongPlayer_Serve @ 0x82193298 | size: 0x208 */
void pongPlayer_Serve(pongPlayer* player) {
    constexpr float kSecondsPerFrame = 1.0f / 30.0f;
    nop_8240E6D0("pongPlayer::Serve() %s", pongnet::FormatCurrentTime());
    pongPhysCollider* ball = pongPlayer_GetBallCollider(player);
    pongPlayer_PlaceBallInHand(player, ball);

    // Time until the racket hits the ball.
    void* recoveryState = ReadGuestPtr<void>(player->m_pOpponent->m_pPlayerState, 0x80);
    const int32_t frames = FieldAt<int32_t>(ReadGuestPtr<void>(recoveryState, 0x24), 0x1C);
    const float hitTime = FieldAt<float>(recoveryState, 0x30) + static_cast<float>(frames) * kSecondsPerFrame;
    const float timeLeft = hitTime - FieldAt<float>(g_pongMatchTiming, 0x30);
    FieldAt<float>(player, 0x18F0) = timeLeft;
    FieldAt<float>(player, 0x18F4) = FieldAt<float>(g_pongMatchTiming, 0x30);
    pongPlayer_SetPlayMode(player, 4);

    // Depth of the target on the side of the other player.
    const int32_t slot = player->m_inputSlotIdx;
    const float side = MatchSlots()->m_unk40[slot] != 0 ? 0.5f : -0.5f;
    const float halfLength = TableDims()->m_extentZ * 0.5f;
    const float quarterLength = halfLength * 0.5f;
    const float ballZ = std::fabs(FieldAt<vec3>(ball, 0xD0).z);
    float targetZ = -ShotEntry(slot)->m_worldTargetPos.z;
    if (std::fabs(targetZ) < quarterLength) {
        targetZ = halfLength * side;
    } else if (std::fabs(targetZ) > ballZ) {
        targetZ = (quarterLength + ballZ) * side;
    }
    FieldAt<float>(player, 0x1C8) = targetZ;

    pongPhysInst* instance = pongGuest::GuestPtr<pongPhysInst>(ball->m_pInstance);
    CallVirtual(pongGuest::GuestPtr<void>(instance->m_pArchetype), 15, 1.0f);
    pongPlayer_ThrowBall(player, ball, timeLeft);
    pongnet::PostEvent(0x820, pongnet::EventPlayer(player->m_inputSlotIdx));
    pongSwingTracker_CorrectServeTarget(static_cast<pongSwingTracker*>(player->m_pSwingTracker), ball);
    FieldAt<uint8_t>(player, 0x18BA) = 0;
}
