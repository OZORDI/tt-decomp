/**
 * ai_player_move.cpp — Where the computer walks
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "ai_player.hpp"

#include "anim/pcr_swing.hpp"
#include "game/creature/pong_mover.hpp"
#include "game/data/gd_character_data.hpp"
#include "game/data/player_slots.hpp"
#include "game/pong_lerp_queue.hpp"
#include "game/data/gd_game_data.hpp"

#include <cmath>

using namespace pongGuest;

extern void* g_pCharDataMgr;                // @ 0x8271A2E4
extern "C" void nop_8240E6D0(const char* format, ...);

namespace {

constexpr float kWalkUnk18 = 10.0f;     // @ 0x825C8A50, see aiPlayer::WalkTo

vec3 RestPosition(const pongPlayer* player) {
    alignas(16) float matrix[16];
    pongMover::CalcInitMatrix(matrix, static_cast<pongMover*>(player->m_pOpponent->m_pPhysicsBound), false);
    return *reinterpret_cast<const vec3*>(matrix + 12);
}

float FloorDistanceSquared(const vec3& a, const vec3& b) {
    const float x = a.x - b.x;
    const float z = a.z - b.z;
    return __builtin_fmaf(z, z, x * x);
}

/** SkelScale of the character of a player. */
float SkeletonScale(int32_t slot) {
    int character = 0;
    if (g_pPlayerMgr)
        character = GetSlotCharacter(slot);
    else
        nop_8240E6D0("PLAYERMANAGER does not exist yet, there is no loaded character!");
    const uint32_t* characters = ReadGuestPtr<const uint32_t>(g_pCharDataMgr, 0x18);
    return FieldAt<float>(ReadGuestPtr<void>(GuestPtr<void>(characters[character]), 0x2C), 0xF8);
}

bool IsReachableHeight(float y) {
    return !(y < 0.25f) && !(y > 3.0f);
}

}  // namespace

/**
 * aiPlayer::WalkTo @ 0x821A5DF8 | size: 0x1D0 (was pongPlayer_5DF8_g)
 *
 * Keeps the target inside the area of the player. During a swing the player
 * stays where it is and Update tries again later; the result is false then.
 * `radius` goes to the mover.
 */
bool aiPlayer::WalkTo(vec3* target, float unk18, float radius) {
    vec3 lower;
    vec3 upper;
    g_pGameData->GetPlayerArea(m_pPlayer->m_inputSlotIdx, &lower.x, &upper.x);
    target->x = ClampToRange(target->x, lower.x, upper.x);
    target->z = ClampToRange(target->z, lower.z, upper.z);

    const pongPlayerState* state = m_pPlayer->m_pOpponent->m_pPlayerState;
    const bool isSwinging = state->IsSwingTimerActive() || state->IsRecovering();
    const float speed = pongPlayer_GetTopSpeed(m_pPlayer);
    m_walkUnk18 = unk18;
    m_walkTarget = *target;
    m_walkTarget.y = 1.0f;
    if (isSwinging && !m_pPlayer->m_unk19E0) {
        const vec3 position = PlayerPosition(m_pPlayer->m_inputSlotIdx);
        pongPlayer_MoveTo(m_pPlayer, position.x, position.z, unk18, speed);
        m_mustRepeatWalk = 1;
        return false;
    }
    pongMover* mover = static_cast<pongMover*>(m_pPlayer->m_pOpponent->m_pPhysicsBound);
    mover->m_unk48[2] = radius;
    mover->m_unk48[3] = radius * radius;
    pongPlayer_MoveTo(m_pPlayer, target->x, target->z, unk18, speed);
    m_mustRepeatWalk = 0;
    return true;
}

/**
 * aiPlayer::AddPositionError @ 0x821A4580 | size: 0x180 (was pongPlayer_4580_g)
 *
 * The same distance, to a random side, on both axes.
 */
void aiPlayer::AddPositionError(vec3* position) const {
    const gdaiDataMgr* data = AiData();
    const gdaiSkillStats* stats = AiSkillStats(data);
    const float worst = stats ? stats->m_worstPositioning : 0.0f;
    const float range = (1.0f - data->GetPositioning()) * worst;
    const uint64_t next = static_cast<uint64_t>(g_prngState[0]) * 0x5CDCFAA7u + g_prngState[1];
    g_prngState[0] = static_cast<uint32_t>(next);
    g_prngState[1] = static_cast<uint32_t>(next >> 32);
    const float error = range * static_cast<float>(g_prngState[0] & 0x7FFFFF) * 1.1920929e-07f;
    if (NextRandomFraction() < 0.5f)
        position->x += error;
    else
        position->x -= error;
    if (NextRandomFraction() < 0.5f)
        position->z += error;
    else
        position->z -= error;
}

/**
 * aiPlayer::UpdateWander @ 0x821A3E20 | size: 0x380 (was pongPlayer_3E20_g)
 *
 * Waiting for the serve of the opponent: a small step now and then.
 */
void aiPlayer::UpdateWander() {
    vec3 position = RestPosition(m_pPlayer);
    m_wanderTimeLeft -= g_cm_frameTime;
    const pongPlayer* opponent = GetOpponent(m_pPlayer);
    if (opponent && opponent->m_playMode == 4) {
        WalkTo(&position, kWalkUnk18, 0.25f);
        return;
    }
    if (!(m_wanderTimeLeft <= 0.0f))
        return;

    const float z = MatchSlots()->m_side[m_pPlayer->m_inputSlotIdx] ? m_extraDepth + position.z
                                                                    : position.z - m_extraDepth;
    m_wanderOffset = {};
    m_wanderOffset.x = NextRandomFrom(m_wanderOffset.x) + m_wanderDistance;
    m_wanderOffset.z = NextRandomFrom(m_wanderOffset.z) + m_wanderDistance;
    if (NextRandomFraction() > 0.5f)
        m_wanderOffset.x *= -1.0f;
    if (NextRandomFraction() > 0.5f)
        m_wanderOffset.z *= -1.0f;

    vec3 target;
    target.x = m_wanderOffset.x + position.x;
    target.y = 0.0f;
    target.z = m_wanderOffset.z + z;
    m_wanderTimeLeft = NextRandomFrom(m_wanderInterval);
    AddPositionError(&target);
    target.x = ClampToRange(target.x, -1.0f, 1.0f);
    WalkTo(&target, kWalkUnk18, 0.5f);
}

/**
 * aiPlayer::UpdateReadyPosition @ 0x821A41A0 | size: 0x3E0 (was pongPlayer_41A0_g)
 *
 * After its own shot the computer walks once to where it waits for the next one:
 * the rest position, further back after hard shots, or aside.
 */
void aiPlayer::UpdateReadyPosition() {
    const vec3 rest = RestPosition(m_pPlayer);
    pongMatchSlots* const slots = MatchSlots();
    const vec3 position = PlayerPosition(m_pPlayer->m_inputSlotIdx);
    const bool isFarSide = slots->m_side[m_pPlayer->m_inputSlotIdx] != 0;
    if (m_hasReadyPosition)
        return;
    if (m_reactionStart == 0.0f)
        m_reactionStart = FieldAt<float>(g_pongMatchTiming, 0x30);
    if (!HasReacted())
        return;

    m_readyPosition = rest;
    AddPositionError(&m_readyPosition);

    const gdaiDataMgr* data = AiData();
    const float random = std::fabs(NextRandomFraction());
    const float awareness = data->GetDefPosAwareness();
    const gdaiSkillStats* stats = AiSkillStats(data);
    const bool isOutside = std::fabs(position.x) > (stats ? stats->m_safeZoneX : 0.0f)
                        || std::fabs(position.z) > (stats ? stats->m_safeZoneZ : 0.0f);
    if (random <= awareness || isOutside) {
        m_readyPosition.x = 0.0f;
        if (slots->TrackedColumns(0)[2].m_value || slots->TrackedColumns(1)[2].m_value) {
            m_extraDepth += 0.2f;
        } else if (NextRandomFraction() <= data->GetDefendSlam()) {
            const pongBallHitData* shot = ShotEntry(m_pPlayer->m_inputSlotIdx);
            if (shot->m_kickPitchOffset > 5) {
                m_extraDepth += 0.2f;
                const float targetX = shot->m_worldTargetPos.x;
                if (std::fabs(targetX) > 0.25f)
                    m_sideOffset = targetX > 0.0f ? -0.25f : 0.25f;
                else
                    m_sideOffset = 0.0f;
            }
        }
        m_extraDepth = ClampToRange(m_extraDepth, 0.0f, 1.25f);
        if (isFarSide)
            m_readyPosition.z += m_extraDepth;
        else
            m_readyPosition.z -= m_extraDepth;
        m_readyPosition.x = m_sideOffset + m_readyPosition.x;
    } else {
        m_readyPosition = rest;
    }

    // A better computer walks at most 0.2 back or forth when nothing asks for more.
    vec3 target = m_readyPosition;
    float distance = 0.0f;
    if (m_extraDepth > 0.0f || data->GetIntelligence() < 0.5f)
        distance = ClampToRange(std::fabs(target.z - position.z), 0.0f, 0.2f);
    if (MatchSlots()->m_side[m_pPlayer->m_inputSlotIdx])
        target.z = distance + position.z;
    else
        target.z = position.z - distance;
    WalkTo(&target, kWalkUnk18, 0.25f);
    m_reactionStart = 0.0f;
    m_reactionTime = 0.0f;
    m_hasReadyPosition = 1;
    m_unk4E3 = 0;
}

/**
 * aiPlayer::ReconsiderReadyPosition @ 0x821A06F0 | size: 0x320 (was pongPlayer_06F0_g)
 *
 * Every quarter of a second the decisiveness decides whether the computer
 * chooses its place again.
 */
void aiPlayer::ReconsiderReadyPosition() {
    const gdaiDataMgr* data = AiData();
    const vec3 position = PlayerPosition(m_pPlayer->m_inputSlotIdx);
    const bool mustMoveAside = NextRandomFraction() <= data->GetIntelligence()
                            && ShotEntry(g_currentInputSlot)->m_kickPitchOffset > 5;
    bool hasMoved = false;
    if (GetOpponent(m_pPlayer) && mustMoveAside) {
        const bool isInPlace = std::fabs(m_readyPosition.x - position.x) <= 0.2f;
        const float targetX = ShotEntry(m_pPlayer->m_inputSlotIdx)->m_worldTargetPos.x;
        float offset;
        if (std::fabs(targetX) >= 0.25f)
            offset = targetX < 0.0f ? 0.2f : -0.2f;
        else
            offset = targetX < 0.0f ? 0.05f : -0.05f;
        if (isInPlace) {
            if (NextRandomFraction() <= 0.75f)
                m_sideOffset = 0.0f;
            else if (offset > 0.0f)
                m_sideOffset = offset * -0.75f;
            else
                m_sideOffset = offset * 0.75f;
            m_sideOffset = offset + m_sideOffset;
            hasMoved = true;
        }
    }

    if (m_readyTimeLeft > 0.0f) {
        m_readyTimeLeft -= g_timeManager.m_realFrameTime;
        return;
    }
    const float random = NextRandomFraction();
    if (random < 1.0f - data->GetDecisiveness() || hasMoved)
        m_hasReadyPosition = 0;
    m_readyTimeLeft = 0.25f;
}

/**
 * aiPlayer::UpdateCatchPosition @ 0x821A4700 | size: 0x170 (was pongPlayer_4700_g)
 *
 * Chooses once per shot where the ball is going to be hit.
 */
void aiPlayer::UpdateCatchPosition() {
    if (m_unk4E2)
        return;
    if (m_reactionStart == 0.0f)
        m_reactionStart = FieldAt<float>(g_pongMatchTiming, 0x30);
    if (!HasReacted())
        return;

    for (vec3& position : m_catchPositions)
        position = {};
    FindPositionsBesideBall();
    const float choice = AiData()->GetChooseBestPosition();
    m_catchPosition = NextRandomFraction() <= choice ? *ChooseNearestPosition() : *ChooseOnFurtherSide();
    AddPositionError(&m_catchPosition);
    for (int32_t i = 0; i < m_catchPositionCount; ++i)
        AddPositionError(&m_catchPositions[i]);
    m_reactionStart = 0.0f;
    m_reactionTime = 0.0f;
    m_mustChooseCatchPosition = 0;
    m_unk4E3 = 0;
    m_unk4E2 = 1;
}

/**
 * aiPlayer::FindPositionsBesideBall @ 0x821A5758 | size: 0x260 (was pongPlayer_5758_g)
 *
 * An arm's length to both sides of the ball at 30 depths, where the ball is
 * neither too low nor too high.
 */
void aiPlayer::FindPositionsBesideBall() {
    constexpr float kArmLength = 0.425f;
    const float step = m_positionRange * 0.033333335f;
    gdBallPredictData* const path = ReadGuestPtr<gdBallPredictData>(g_pBallPredictManager, 0x14);
    int32_t leftCount = 0;
    int32_t rightCount = 0;
    if (path->m_queue.m_ring.m_count > 0) {
        for (int32_t i = 0; i < kPositionCount; ++i) {
            const int32_t slot = m_pPlayer->m_inputSlotIdx;
            const float depth = MatchSlots()->m_side[slot] ? __builtin_fmaf(static_cast<float>(i), step, 0.5f)
                                                           : -(static_cast<float>(i) * step) - 0.5f;
            const vec3 ball = BallPath_FindNearestDepth(path, depth)->m_position;
            vec3 left = ball;
            left.x = -__builtin_fmaf(SkeletonScale(slot), kArmLength, -ball.x);
            vec3 right = ball;
            right.x = __builtin_fmaf(SkeletonScale(slot), kArmLength, ball.x);
            if (IsReachableHeight(left.y))
                m_leftPositions[leftCount++] = left;
            if (IsReachableHeight(right.y))
                m_rightPositions[rightCount++] = right;
        }
    }
    m_leftPositionCount = leftCount;
    m_rightPositionCount = rightCount;
}

/** aiPlayer::ChooseNearestPosition @ 0x821A59B8 | size: 0x218 (was pongPlayer_59B8_wrh). Fills m_catchPositions. */
const vec3* aiPlayer::ChooseNearestPosition() {
    static vec3 position;       // @ 0x8271B260
    position = {};
    m_catchPositionCount = 0;
    const vec3& player = PlayerPosition(m_pPlayer->m_inputSlotIdx);
    float nearest = 3.40282347e+38f;
    int32_t index = -1;
    bool isRight = false;
    for (int32_t i = 0; i < m_leftPositionCount; ++i) {
        const float distance = FloorDistanceSquared(m_leftPositions[i], player);
        if (nearest > distance) {
            nearest = distance;
            index = i;
        }
    }
    for (int32_t i = 0; i < m_rightPositionCount; ++i) {
        const float distance = FloorDistanceSquared(m_rightPositions[i], player);
        if (nearest > distance) {
            nearest = distance;
            isRight = true;
            index = i;
        }
    }
    if (index == -1)
        return &position;
    if (!isRight) {
        position = m_leftPositions[index];
        for (int32_t i = 0; i < m_leftPositionCount; ++i)
            m_catchPositions[m_catchPositionCount++] = m_leftPositions[i];
    } else {
        position = m_rightPositions[index];
        for (int32_t i = 0; i < m_rightPositionCount; ++i)
            m_catchPositions[m_catchPositionCount++] = m_rightPositions[i];
    }
    return &position;
}

/**
 * aiPlayer::ChooseOnFurtherSide @ 0x821A5BD0 | size: 0x228 (was pongPlayer_5BD0_wrh)
 *
 * The choice of a bad computer. It compares the sides the wrong way round: the
 * result is the nearest position on the side that is further away.
 */
const vec3* aiPlayer::ChooseOnFurtherSide() {
    static vec3 position;       // @ 0x8271B240
    position = {};
    m_catchPositionCount = 0;
    const vec3& player = PlayerPosition(m_pPlayer->m_inputSlotIdx);
    float nearestLeft = 3.40282347e+38f;
    float nearestRight = 3.40282347e+38f;
    int32_t left = -1;
    int32_t right = -1;
    for (int32_t i = 0; i < m_leftPositionCount; ++i) {
        const float distance = FloorDistanceSquared(m_leftPositions[i], player);
        if (distance < nearestLeft) {
            nearestLeft = distance;
            left = i;
        }
    }
    for (int32_t i = 0; i < m_rightPositionCount; ++i) {
        const float distance = FloorDistanceSquared(m_rightPositions[i], player);
        if (distance < nearestRight) {
            nearestRight = distance;
            right = i;
        }
    }
    if (nearestRight > nearestLeft && right >= 0) {
        position = m_rightPositions[right];
        for (int32_t i = 0; i < m_rightPositionCount; ++i)
            m_catchPositions[m_catchPositionCount++] = m_rightPositions[i];
    } else if (nearestLeft > nearestRight && left >= 0) {
        position = m_leftPositions[left];
        for (int32_t i = 0; i < m_leftPositionCount; ++i)
            m_catchPositions[m_catchPositionCount++] = m_leftPositions[i];
    }
    return &position;
}
