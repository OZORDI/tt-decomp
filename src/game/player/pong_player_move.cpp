/**
 * pong_player_move.cpp — Walking to a place, and how fast
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "ai_player.hpp"

#include "game/network/pong_net_tuning.hpp"
#include "game/network/pong_net.hpp"
#include "anim/pcr_swing.hpp"
#include "game/creature/pong_creature.hpp"
#include "game/creature/pong_mover.hpp"
#include "game/data/gd_char_data.hpp"
#include "game/pong_lerp_queue.hpp"

#include <cmath>

using namespace pongGuest;


/**
 * pongPlayer_MoveTo @ 0x82195DF0 | size: 0xE8 (was io_5DF0)
 *
 * For a player of the computer, or one that it has taken over. The mover does
 * not take a new target while its flag 2 is set.
 */
void pongPlayer_MoveTo(pongPlayer* player, float x, float z, float timeLeft, float topSpeed) {
    if (MatchSlots()->m_controlModes[player->m_inputSlotIdx] != gdGameData::CONTROL_CPU && !pongPlayer_IsInAIBattle(player))
        return;
    pongMover* mover = player->m_creature->m_mover;
    mover->m_targetShare = 1.0f;
    mover->m_topSpeed = topSpeed;
    mover->m_topSpeedSquared = topSpeed * topSpeed;
    if (mover->m_flags & 2)
        return;
    mover->m_posZ = z;
    mover->m_timeLeft = timeLeft;
    mover->m_posX = x;
    mover->m_flags &= static_cast<uint8_t>(~8);
}

/**
 * A place where the ball is between the height of the table and half a unit
 * above it, starting beside the player. Not found within half a unit: the last
 * one that was tried.
 */
static vec3 FindBallNear(gdBallPredictData* path, float playerZ, bool isFarSide) {
    constexpr float kStep = 0.05f;
    const float low = TableDims()->m_surfaceY;
    const float high = low + 0.5f;
    vec3 ball{};
    float offset = 0.0f;
    for (int i = 0; i < 10; ++i) {
        ball = gdBallPredictData_FindNearestDepth(path, playerZ + offset)->m_position;
        if (ball.y >= low && ball.y <= high)
            break;
        if (ball.y < low)
            offset += isFarSide ? -kStep : kStep;
        else if (ball.y > high)
            offset += isFarSide ? kStep : -kStep;
    }
    return ball;
}

/**
 * pongPlayer_GetTopSpeed @ 0x8218C7A8 | size: 0x5A0 (was pongPlayer_C7A8_g)
 *
 * A person is slowed down while running away from the ball that comes, and has
 * its own speeds while m_isStickRemembered is set. The computer runs as fast as its
 * settings say.
 */
float pongPlayer_GetTopSpeed(pongPlayer* player) {
    const float topSpeed = g_pCharDataMgr->m_pLimits->m_maxMoveSpeed;
    const int32_t slot = player->m_inputSlotIdx;
    gdGameData* const slots = MatchSlots();
    const int32_t controlMode = slots->m_controlModes[slot];

    if (controlMode == gdGameData::CONTROL_REMOTE) {
        if (!player->CanWalk())
            return 0.0f;
        return pongnet::PongNet::Get()->m_pTuning->m_remotePlayerMaxVelocity;
    }

    if (controlMode != gdGameData::CONTROL_CPU && !pongPlayer_IsInAIBattle(player)) {
        const vec3 position = PlayerPosition(slot);
        const pongCreature* creature = player->m_creature;
        const float phase = creature->m_blender->m_movementWeight;
        const bool isBusy = phase > 0.0f && phase < 1.0f;
        float factor = 1.0f;

        gdBallPredictData* const path = g_pBallPredictManager->GetCorrectedPath();
        if (controlMode == gdGameData::CONTROL_HUMAN && path->m_queue.m_ring.m_count > 0
                && player->m_playMode == PLAY_MODE_RALLY) {
            const bool isFarSide = slots->m_bFarSide[slot] != 0;
            const vec3 ball = FindBallNear(path, position.z, isFarSide);
            if (ball.z * position.z > 0.0f) {
                const vec3 way = { ball.x - position.x, 0.0f, ball.z - position.z, 0.0f };
                const float distanceSquared = __builtin_fmaf(way.z, way.z, way.x * way.x);
                const pongMover* mover = static_cast<const pongMover*>(creature->m_mover);
                const bool isMoverFar = slots->m_bFarSide[mover->m_creature->m_playerIndex] != 0;
                vec3 stick;
                stick.x = isMoverFar ? mover->m_inputX : -mover->m_inputX;
                stick.y = 0.0f;
                stick.z = isMoverFar ? mover->m_inputZ : -mover->m_inputZ;
                if (!isFarSide) {
                    stick.x *= -1.0f;
                    stick.z *= -1.0f;
                }
                const vec3 a = NormalizeOrZero(stick);
                const vec3 b = NormalizeOrZero(way);
                if (!player->m_hasReachedBall && distanceSquared < 0.05f)
                    player->m_hasReachedBall = 1;
                if (a.x * b.x + a.y * b.y + a.z * b.z < 0.0f)
                    factor = 0.2f;
            }
        }

        if (!player->CanWalk() || player->m_playMode == PLAY_MODE_RESTING)
            return 0.0f;
        if (player->CanWalk() && isBusy && player->m_isStickRemembered)
            return 0.0f;
        if (player->m_isStickRemembered) {
            const bool isServe = (ShotEntry(player->m_inputSlotIdx)->m_flags & pongBallHitData::kFlagServe) != 0;
            return isServe ? player->m_rememberedServeSpeed : player->m_rememberedRallySpeed;
        }
        return factor * topSpeed;
    }

    if (!player->CanWalk())
        return 0.0f;
    const gdaiDataMgr* data = AiData();
    const gdaiSkillStats* stats = AiSkillStats(data);
    const float minimum = stats ? stats->m_minTopSpeed : 0.0f;
    return ClampToRange(__builtin_fmaf(data->GetTopSpeed(), topSpeed - minimum, minimum), 0.0f, topSpeed);
}
