/**
 * pong_player_helpers.cpp — Small functions on other objects
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The symbol map files these functions under pongPlayer, but the object each
 * works on is some other type, described in its comment where it is known.
 */

#include "pong_player_internal.hpp"

#include "game/network/pong_net.hpp"
#include "game/network/pong_net_game_access.hpp"
#include "game/network/pong_net_message_queue.hpp"
#include "game/pong_lerp_queue.hpp"
#include "game/ball/pong_ball.hpp"
#include "anim/pcr_swing.hpp"

using namespace pongGuest;



namespace {

pongBallInstance* BallObject() {
    return *g_gameBallStatePtr;
}

}  // namespace

/**
 * pongNet_GetTimeText @ 0x82391510 | size: 0x5C
 *
 * The time of the match clock as text, for log lines.
 */
const char* pongNet_GetTimeText(void* self) {
    NetTimedMessageSortedQueue* const clock = static_cast<PongNet*>(self)->m_pClocks[kMatchClock];
    clock->m_formattedTime = clock->GetTime();
    FormatTime(clock->m_text, clock->m_formattedTime);
    return clock->m_text;
}

/**
 * IsStretchedHit @ 0x821D6050 | size: 0xB0
 *
 * True for lunges, scoops, hits at the side of the table and hits just in time.
 */
bool IsStretchedHit(int32_t hitZone) {
    switch (hitZone) {
    case HIT_ZONE_FH_LUNGE: case HIT_ZONE_FH_LUNGE_FAR: case HIT_ZONE_FH_SCOOP: case HIT_ZONE_FH_SOT: case HIT_ZONE_FH_JIT:
    case HIT_ZONE_BH_LUNGE: case HIT_ZONE_BH_LUNGE_FAR: case HIT_ZONE_BH_SCOOP: case HIT_ZONE_BH_SOT: case HIT_ZONE_BH_JIT:
        return true;
    default:
        return false;
    }
}

/**
 * pongBall_GetSample @ 0x820D9420 | size: 0xD4
 *
 * Fills a snapshot of the ball: the match clock, its position and its velocity
 * (slot 4), with no angular velocity. The rotation is left alone.
 */
bool pongBall_GetSample(void* /*unused*/, void* outSnapshot) {
    vec3 velocity = {};
    BallObject()->GetVelocity(reinterpret_cast<phVec4*>(&velocity));

    gdBallPredictSample* snapshot = static_cast<gdBallPredictSample*>(outSnapshot);
    snapshot->m_time            = GetMatchTiming()->m_time;
    snapshot->m_position        = BallObject()->Position();
    snapshot->m_velocity        = velocity;
    snapshot->m_angularVelocity = {};
    snapshot->m_isTableBounce = 0;
    snapshot->m_isNetHit = 0;
    snapshot->m_isInReach = 0;
    return true;
}

/**
 * TimedBitSet_Copy @ 0x821D6D90 | size: 0x88
 *
 * Copies as many bits as `to` has, and the time.
 */
void TimedBitSet_Copy(TimedBitSet* to, const TimedBitSet* from) {
    for (int bit = 0; bit < to->m_bitCount; ++bit) {
        const uint32_t mask = 1u << (bit & 31);
        const int      word = bit >> 5;
        to->m_pWords[word] = (to->m_pWords[word] & ~mask) | (from->m_pWords[word] & mask);
    }
    to->m_time = from->m_time;
}
