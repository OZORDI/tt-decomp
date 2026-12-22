/**
 * pong_player_move.cpp — Walking to a place, and how fast
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "ai_player.hpp"

#include "anim/pcr_swing.hpp"
#include "game/creature/pong_creature.hpp"
#include "game/creature/pong_mover.hpp"
#include "game/pong_lerp_queue.hpp"

#include <cmath>

using namespace pongGuest;

extern void* g_pCharDataMgr;                // @ 0x8271A2E4
extern void* g_pPongNet;                    // @ 0x8271A328

/**
 * pongPlayer_MoveTo @ 0x82195DF0 | size: 0xE8 (was io_5DF0)
 *
 * For a player of the computer, or one that it has taken over. The mover does
 * not take a new target while its flag 2 is set.
 */
void pongPlayer_MoveTo(pongPlayer* player, float x, float z, float unk18, float topSpeed) {
    if (MatchSlots()->m_controlMode[player->m_inputSlotIdx] != 0 && !pongPlayer_5B60_gen(player))
        return;
    pongMover* mover = static_cast<pongMover*>(player->m_pOpponent->m_pPhysicsBound);
    mover->m_unk18[1] = 1.0f;
    mover->m_unk48[0] = topSpeed;
    mover->m_unk48[1] = topSpeed * topSpeed;
    if (mover->m_flags & 2)
        return;
    mover->m_posZ = z;
    mover->m_unk18[0] = unk18;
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
        ball = BallPath_FindNearestDepth(path, playerZ + offset)->m_position;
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
 * its own speeds while m_unk1989 is set. The computer runs as fast as its
 * settings say.
 */
float pongPlayer_GetTopSpeed(pongPlayer* player) {
    const float topSpeed = FieldAt<float>(ReadGuestPtr<void>(g_pCharDataMgr, 0x14), 0x58);
    const int32_t slot = player->m_inputSlotIdx;
    pongMatchSlots* const slots = MatchSlots();
    const int32_t controlMode = slots->m_controlMode[slot];

    if (controlMode == 2) {
        if (!player->CheckOpponentSwingApex())
            return 0.0f;
        return FieldAt<float>(ReadGuestPtr<void>(g_pPongNet, 4), 0x154);
    }

    if (controlMode != 0 && !pongPlayer_5B60_gen(player)) {
        const vec3 position = PlayerPosition(slot);
        const pongPlayer* creature = player->m_pOpponent;
        const float phase = FieldAt<float>(creature->m_pPlayerState, 0xA8);     // of pongBlender
        const bool isBusy = phase > 0.0f && phase < 1.0f;
        float factor = 1.0f;

        gdBallPredictData* const path = ReadGuestPtr<gdBallPredictData>(g_pBallPredictManager, 0x14);
        if (controlMode == 1 && path->m_queue.m_ring.m_count > 0 && player->m_playMode == 1) {
            const bool isFarSide = slots->m_side[slot] != 0;
            const vec3 ball = FindBallNear(path, position.z, isFarSide);
            if (ball.z * position.z > 0.0f) {
                const vec3 way = { ball.x - position.x, 0.0f, ball.z - position.z, 0.0f };
                const float distanceSquared = __builtin_fmaf(way.z, way.z, way.x * way.x);
                const pongMover* mover = static_cast<const pongMover*>(creature->m_pPhysicsBound);
                const bool isMoverFar = slots->m_side[mover->m_creature->m_playerIndex] != 0;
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
                if (!player->m_unk18EC && distanceSquared < 0.05f)
                    player->m_unk18EC = 1;
                if (a.x * b.x + a.y * b.y + a.z * b.z < 0.0f)
                    factor = 0.2f;
            }
        }

        if (!player->CheckOpponentSwingApex() || player->m_playMode == 3)
            return 0.0f;
        if (player->CheckOpponentSwingApex() && isBusy && player->m_unk1989)
            return 0.0f;
        if (player->m_unk1989) {
            const bool isServe = (ShotEntry(player->m_inputSlotIdx)->m_flags & pongBallHitData::kFlagServe) != 0;
            return isServe ? player->m_unk19E8 : player->m_unk19E4;
        }
        return factor * topSpeed;
    }

    if (!player->CheckOpponentSwingApex())
        return 0.0f;
    const gdaiDataMgr* data = AiData();
    const gdaiSkillStats* stats = AiSkillStats(data);
    const float minimum = stats ? stats->m_minTopSpeed : 0.0f;
    return ClampToRange(__builtin_fmaf(data->GetTopSpeed(), topSpeed - minimum, minimum), 0.0f, topSpeed);
}
