/**
 * pong_remote_player.cpp — moves the player that the other machine controls
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/player/pong_blender.hpp"
#include "game/network/pong_remote_player.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>

#include "game/creature/locomotion_controller.hpp"
#include "game/creature/pong_creature.hpp"
#include "game/creature/pong_creature_inst.hpp"
#include "game/creature/pong_mover.hpp"
#include "game/data/gd_game_data.hpp"
#include "game/network/pong_net.hpp"
#include "game/network/pong_net_client.hpp"
#include "game/network/pong_net_game_access.hpp"
#include "game/network/pong_net_singles_client.hpp"
#include "physics/ph_level.hpp"
#include "rage/misc/rage_cm_types.hpp"

void pongPlayer_SetPlayMode(pongPlayer* player, int32_t playMode);   // @ 0x82195C00
extern "C" float g_cm_frameRate;          // @ 0x825CAEC4

using pongnet::ToGuest;

namespace {

constexpr float kMinMoveSquared = 1e-6f;

pongMover& GetMover(pongPlayer* player) {
    return *pongnet::GetCreature(player)->m_mover;
}

vec3& InstancePosition(pongPlayer* player) {
    return *reinterpret_cast<vec3*>(&pongnet::GetCreature(player)->m_instance->m_matrix.row[3]);
}

void SetMoverTarget(pongPlayer* player, const vec3& position) {
    pongMover& mover = GetMover(player);
    mover.m_posX = position.x;
    mover.m_posZ = position.z;
}

bool IsIdleInput(pongPlayer* player) {
    return player->m_creature->m_playMode == PLAY_MODE_SERVE;
}

pongLocomotionController* GetLocomotion(pongPlayer* player) {
    return player->m_creature->m_blender->m_locomotion;
}

bool HasSameSign(float a, float b) {
    return std::signbit(a) == std::signbit(b);
}

}  // namespace

// ── pongnet::netMoveAverage ─────────────────────────────────────────────────

namespace pongnet {

int netMoveAverage::Count() {
    return std::clamp(GetNetworkTuning()->m_maxSamplesForHelperVelocity, 0, kMaxValues);
}

/** netMoveAverage::Add @ 0x8239C608 | size: 0x118 */
float netMoveAverage::Add(float value) {
    const int count = Count();
    m_scale = 1.0f / static_cast<float>(count);
    float sum = value;
    for (int index = 0; index < count - 1; ++index) {
        m_values[index] = m_values[index + 1];
        sum += m_values[index];
    }
    const float average = m_scale * sum;
    m_values[count - 1] = average;   // not the value: the average follows slowly
    return average;
}

void netMoveAverage::Clear() {
    std::fill(std::begin(m_values), std::end(m_values), 0.0f);
}

// ── pongnet::netRemoteMove ──────────────────────────────────────────────────

/** netRemoteMove::SetDirection @ 0x8239C720 | size: 0x108 */
void netRemoteMove::SetDirection(const vec3& direction) {
    vec3 newDirection = direction;
    if (std::fabs(newDirection.x) < kMinMoveSquared) {
        newDirection.x = 0.0f;
    }
    if (std::fabs(newDirection.z) < kMinMoveSquared) {
        newDirection.z = 0.0f;
    }
    if (!HasSameSign(newDirection.x, m_direction.x) && newDirection.x != 0.0f) {
        m_averageX.Clear();
    }
    if (!HasSameSign(newDirection.z, m_direction.z) && newDirection.z != 0.0f) {
        m_averageZ.Clear();
    }
    m_direction = newDirection;
}

/** netRemoteMove::Update @ 0x8239C828 | size: 0x134 */
bool netRemoteMove::Update(const vec3& position, bool average) {
    const float distanceX = m_target.x - position.x;
    const float distanceZ = m_target.z - position.z;
    if (!(distanceX * distanceX + distanceZ * distanceZ > kMinMoveSquared)) {
        return true;
    }
    float moveX = g_cm_frameRate * distanceX;
    float moveZ = g_cm_frameRate * distanceZ;

    // Never against the reported direction.
    if (m_direction.x != 0.0f && !HasSameSign(moveX, m_direction.x)) {
        moveX = 0.0f;
    }
    if (m_direction.z != 0.0f && !HasSameSign(moveZ, m_direction.z)) {
        moveZ = 0.0f;
    }
    m_move.x = average ? m_averageX.Add(moveX) : moveX;
    m_move.z = average ? m_averageZ.Add(moveZ) : moveZ;
    return false;
}

void netRemoteMove::Reset() {
    m_averageX.Clear();
    m_averageZ.Clear();
    m_target = {};
    m_move = {};
    m_direction = {};
    m_hasTarget = false;
}

// ── pongnet::netMoveMarkerPool ──────────────────────────────────────────────

/** netMoveMarkerPool::netMoveMarkerPool @ 0x8239D9E8 | size: 0x68 */
netMoveMarkerPool::netMoveMarkerPool() : m_freeCount(kSize), m_capacity(kSize), m_firstFree(0) {
    m_markers[0].m_previousFree = kNone;
    m_markers[kSize - 1].m_nextFree = kNone;
    for (uint16_t index = 0; index < m_capacity - 1; ++index) {
        m_markers[index + 1].m_previousFree = index;
        m_markers[index].m_nextFree = static_cast<uint16_t>(index + 1);
    }
}

netMoveMarker* netMoveMarkerPool::Allocate() {
    if (m_firstFree == kNone) {
        return nullptr;
    }
    netMoveMarker* marker = &m_markers[m_firstFree];
    m_firstFree = marker->m_nextFree;
    if (m_firstFree != kNone) {
        m_markers[m_firstFree].m_previousFree = kNone;
    }
    marker->m_nextFree = kNone;
    --m_freeCount;
    return marker;
}

void netMoveMarkerPool::Free(netMoveMarker* marker) {
    const auto index = static_cast<uint16_t>(marker - m_markers);
    m_markers[index].m_nextFree = m_firstFree;
    if (m_firstFree != kNone) {
        m_markers[m_firstFree].m_previousFree = index;
    }
    m_firstFree = index;
    ++m_freeCount;
}

void netRemoteServe::Reset() {
    m_isPreparing = false;
    if (m_pMessage != nullptr) {
        m_pMessage->ReturnToPool();
        m_pMessage = nullptr;
    }
}

/** ComputePercentage @ 0x8239DA90 | size: 0x70 */
uint32_t ComputePercentage(float part, float rest) {
    const float sum = part + rest;
    if (!(sum > 0.0f)) {
        return 0;
    }
    const float percentage = part / sum * 100.0f;
    const auto rounded =
        static_cast<int32_t>(percentage < 0.0f ? percentage - 0.5f : percentage + 0.5f);
    return std::min(static_cast<uint32_t>(rounded), 100u);
}

}  // namespace pongnet

// ── pongRemotePlayer ────────────────────────────────────────────────────────

/** pongRemotePlayer::pongRemotePlayer @ 0x8239D940 | size: 0xA4 */
pongRemotePlayer::pongRemotePlayer() {
    m_move.m_averageX.Clear();
    m_move.m_averageZ.Clear();
    m_move.m_target.x = m_move.m_target.y = m_move.m_target.z = 0.0f;
    m_move.m_move.x = m_move.m_move.y = m_move.m_move.z = 0.0f;
    m_move.m_hasTarget = false;
}

/** pongRemotePlayer::~pongRemotePlayer @ 0x8239C9B0 | size: 0x78 */
pongRemotePlayer::~pongRemotePlayer() {
    if (m_pMarker != nullptr) {
        m_markers.Free(m_pMarker);
        m_pMarker = nullptr;
    }
}

void pongRemotePlayer::SetPlayer(pongPlayer* player) {
    m_pPlayer = player;
}

bool pongRemotePlayer::IsPreparingServe() const {
    return m_pPlayer->m_playMode == PLAY_MODE_SERVE &&
           (GetMover(m_pPlayer).m_flags & pongMover::kHasTarget) != 0;
}

/** pongRemotePlayer::Update @ 0x8239CA30 | size: 0x194 */
void pongRemotePlayer::Update() {
    if (!IsActive()) {
        return;
    }
    if (m_serve.m_pMessage != nullptr && m_pPlayer->m_playMode == PLAY_MODE_RESTING) {
        m_serve.m_pMessage->Use();
        m_serve.m_pMessage->ReturnToPool();
        m_serve.m_pMessage = nullptr;
    }
    const int32_t playMode = m_pPlayer->m_playMode;
    if (playMode != PLAY_MODE_EMOTE && playMode != PLAY_MODE_RESTING && m_move.m_hasTarget) {
        const vec3& position = InstancePosition(m_pPlayer);
        const bool isReached = m_move.Update(position, !IsPreparingServe());
        if (isReached && GetLocomotion(m_pPlayer)->m_action == 0) {
            EndMove();
        }
    }
    if (m_waitsForEstimate && pongnet::HitTimingOf(m_pPlayer).m_receivedEstimates.m_average.m_average < pongnet::GetClock()->GetTime()) {
        m_waitsForEstimate = false;
    }
}

/** pongRemotePlayer::Reset @ 0x8239CBC8 | size: 0xE0 */
void pongRemotePlayer::Reset() {
    SetActive(pongnet::PlayerRemoteFlag(m_pPlayer) == 1);
    m_move.Reset();
    m_serve.Reset();
    m_isServeResponseSuppressed = false;
    m_waitsForEstimate = false;
    m_isSwingStarted = false;
}

/** pongRemotePlayer::ServeCallback @ 0x8239CCA8 | size: 0x8 */
void pongRemotePlayer::ServeCallback(pongRemotePlayer* remotePlayer) {
    pongPlayer_Serve(remotePlayer->m_pPlayer);
}

/** pongRemotePlayer::StartSwing @ 0x8239CCB0 | size: 0x108 */
void pongRemotePlayer::StartSwing(const vec3& swingTarget, const vec3& moveTarget) {
    netPlayerHitRecord& record = pongnet::PlayerHitRecord(m_pPlayer);
    m_isSwingStarted = true;
    m_pPlayer->m_creature->m_isInRally = 1;
    if (record.m_isLockingEnabled) {
        record.m_isLocked = false;
    } else {
        rage_DebugLog("Cannot Lock when Unlock is not enabled");
    }
    record.m_hit.m_flags &= static_cast<uint16_t>(~netBallHitData::kUpdateCountMask);
    m_pPlayer->SetMoveInput(0.0f, 0.0f);

    const uint32_t swingFlags = 0;
    m_pPlayer->m_creature->ProcessSwingDecision(&swingFlags, false, true, &swingTarget);
    SetMoverTarget(m_pPlayer, moveTarget);
    m_pPlayer->m_hasQueuedSwing = 0;
    m_pPlayer->m_creature->SetSwingQueued(false);
    if (record.m_isLockingEnabled) {
        record.m_isLocked = true;
    } else {
        rage_DebugLog("Cannot Lock when Lock is not enabled");
    }
}

/** pongRemotePlayer::SetActive @ 0x8239CDB8 | size: 0xB0 */
void pongRemotePlayer::SetActive(bool active) {
    pongMover& mover = GetMover(m_pPlayer);
    if (active) {
        g_pGameData->m_controlModes[m_pPlayer->m_inputSlotIdx] = gdGameData::CONTROL_REMOTE;
        mover.m_flags |= pongMover::kUseRemoteRestMatrix;
        mover.m_steeringObject = ToGuest(this);
        mover.m_steeringCallback = ToGuest(reinterpret_cast<void*>(&pongRemotePlayer::GetMoveCallback));
        m_isActive = 1;
    } else {
        mover.m_flags &= static_cast<uint8_t>(~pongMover::kUseRemoteRestMatrix);
        mover.m_steeringObject = 0;
        mover.m_steeringCallback = 0;
        m_isActive = 0;
        RemoveMarker();
    }
}

/** pongRemotePlayer::MoveTo @ 0x8239CE68 | size: 0x180 */
void pongRemotePlayer::MoveTo(const vec3& position, const vec3& velocity) {
    if (m_serve.m_isPreparing) {
        return;
    }
    if (IsIdleInput(m_pPlayer)) {
        m_move.Reset();
        SetTarget(position, velocity);
        return;
    }
    float delay = 0.0f;
    if (pongnet::PongNet::Get()->m_clientIndex == pongnet::PongNet::kSingles) {
        const auto* client = static_cast<SinglesNetworkClient*>(pongnet::PongNet::Get()->GetClient());
        const int32_t connection = client->m_connection;
        const uint16_t ping = connection != NetworkClient::kNoConnection
                                  ? client->GetPing(connection) : 0;
        delay = static_cast<float>(ping) * 0.001f;
    }
    alignas(16) const vec3 advanced = {
        velocity.x * delay + position.x, velocity.y * delay + position.y,
        velocity.z * delay + position.z, velocity._pad * delay + position._pad};
    SetTarget(advanced, velocity);
}

/** pongRemotePlayer::StopAt @ 0x8239CFE8 | size: 0x128 */
void pongRemotePlayer::StopAt(const vec3& position, bool jumpIfFar) {
    alignas(16) const vec3 noDirection = {};
    if (IsIdleInput(m_pPlayer)) {
        m_move.Reset();
        SetTarget(position, noDirection);
        return;
    }
    SetTarget(position, noDirection);
    if (jumpIfFar) {
        JumpToTarget();
    }
}

/** pongRemotePlayer::SetTarget @ 0x8239D110 | size: 0x54 */
void pongRemotePlayer::SetTarget(const vec3& position, const vec3& direction) {
    SetMoverTarget(m_pPlayer, position);
    m_move.m_hasTarget = true;
    m_move.m_target = position;
    m_move.m_move = {};
    m_move.SetDirection(direction);
}

/** pongRemotePlayer::JumpToTarget @ 0x8239D168 | size: 0xEC */
void pongRemotePlayer::JumpToTarget() {
    const float* position = pongnet::PlayerPosition(m_pPlayer);
    const float distanceX = m_move.m_target.x - position[0];
    const float distanceZ = m_move.m_target.z - position[2];
    const float distance = std::sqrt(distanceX * distanceX + distanceZ * distanceZ);
    if (std::fabs(distance) < pongnet::GetNetworkTuning()->m_maxMoveWithoutClothErr) {
        InstancePosition(m_pPlayer) = m_move.m_target;
        rage::phLevel_Current()->UpdateLocation(
            pongnet::GetCreature(m_pPlayer)->m_instance->m_levelIndex);
    } else {
        pongCreature_MoveTo(m_pPlayer->m_creature, &m_move.m_target);
    }
    EndMove();
}

/** pongRemotePlayer::PlaceMarker @ 0x8239D258 | size: 0x160 */
void pongRemotePlayer::PlaceMarker(float x, float z) {
    if (m_pMarker != nullptr) {
        m_markers.Free(m_pMarker);
        m_pMarker = nullptr;
    }
    m_pMarker = m_markers.Allocate();
    m_pMarker->m_position[0] = x;
    m_pMarker->m_position[1] = 0.0f;
    m_pMarker->m_position[2] = z;

    float* matrix = GetMover(m_pPlayer).m_remoteRestMatrix;
    std::memcpy(matrix, &g_identityMatrix, sizeof(g_identityMatrix));
    matrix[12] = x;
    matrix[14] = z;
}

/** pongRemotePlayer::RemoveMarker @ 0x8239D3B8 | size: 0xB0 */
void pongRemotePlayer::RemoveMarker() {
    if (m_pMarker == nullptr) {
        return;
    }
    m_markers.Free(m_pMarker);
    m_pMarker = nullptr;
    std::memcpy(GetMover(m_pPlayer).m_remoteRestMatrix, &g_identityMatrix, sizeof(g_identityMatrix));
}

/** pongRemotePlayer::PrepareServe @ 0x8239D468 | size: 0x11C */
void pongRemotePlayer::PrepareServe(const vec3& position) {
    m_serve.m_isPreparing = true;
    GetMover(m_pPlayer).m_flags |= pongMover::kHasTarget;
    m_move.Reset();
    alignas(16) const vec3 noDirection = {};
    SetTarget(position, noDirection);
}

/** pongRemotePlayer::AbortServe @ 0x8239D588 | size: 0x140 */
void pongRemotePlayer::AbortServe(const vec3& position) {
    GetMover(m_pPlayer).m_flags &= static_cast<uint8_t>(~pongMover::kHasTarget);
    pongPlayer_SetPlayMode(m_pPlayer, PLAY_MODE_SERVE);
    m_move.Reset();
    m_serve.Reset();
    alignas(16) const vec3 noDirection = {};
    SetTarget(position, noDirection);
}

/** pongRemotePlayer::EndMove @ 0x8239D6C8 | size: 0xDC */
void pongRemotePlayer::EndMove() {
    m_move.Reset();
    if (m_serve.m_isPreparing) {
        pongPlayer_SetPlayMode(m_pPlayer, PLAY_MODE_RESTING);
        GetMover(m_pPlayer).m_flags &= static_cast<uint8_t>(~pongMover::kHasTarget);
        m_serve.m_isPreparing = false;
    }
}

/** pongRemotePlayer::LimitMove @ 0x8239D7A8 | size: 0x194 */
vec3 pongRemotePlayer::LimitMove(float maxSpeed) {
    vec3 move = m_move.m_move;
    const float jumpSpeed = pongnet::GetNetworkTuning()->m_maxMoveWithoutClothErr * g_cm_frameRate;
    if (jumpSpeed < maxSpeed) {
        maxSpeed = jumpSpeed;
    }
    if (IsPreparingServe()) {
        const float serveLimit = pongnet::GetNetworkTuning()->m_remoteServeReadyVelocity;
        if (!(maxSpeed < serveLimit)) {
            maxSpeed = serveLimit;
        }
    }
    if (move.x * move.x + move.z * move.z > maxSpeed * maxSpeed) {
        const phVec4 limited = phNormalize3({move.x, move.y, move.z, move._pad}) * maxSpeed;
        move = {limited.x, limited.y, limited.z, limited.w};
        // The average continues from the limited move.
        const int newest = pongnet::netMoveAverage::Count() - 1;
        m_move.m_averageX.m_values[newest] = move.x;
        m_move.m_averageZ.m_values[newest] = move.z;
    }
    return move;
}

/** pongRemotePlayer::GetMoveCallback @ 0x8239DA50 | size: 0x40 */
vec3* pongRemotePlayer::GetMoveCallback(vec3* move, pongRemotePlayer* remotePlayer,
                                        float maxSpeed) {
    alignas(16) const vec3 limited = remotePlayer->LimitMove(maxSpeed);
    *move = limited;
    return move;
}
