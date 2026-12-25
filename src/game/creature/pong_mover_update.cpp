/**
 * pong_mover_update.cpp - One step of pongMover
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "pong_mover.hpp"

#include "game/data/player_slots.hpp"
#include "game/player/pong_player_internal.hpp"
#include "pong_creature.hpp"
#include "pong_creature_inst.hpp"
#include "rage/math/scaled_sum.hpp"
#include "rage/time_manager.hpp"

#include <cmath>

using namespace pongGuest;

uint8_t g_moverStopsAtAreaEdge = 0;  // @ 0x82606326

extern float pongMover_GetTargetShare(const pongMover* mover);  // @ 0x820CB598
extern float pongMover_GetMaxSpeed(const pongMover* mover);     // @ 0x820CB4D0

namespace {

// Flags of pongMover; both make the target count alone.
constexpr uint8_t kFlagHoldsTarget   = 1 << 1;
constexpr uint8_t kFlagUsesCallback  = 1 << 4;
constexpr float   kLowSpeedSquared   = 25.0f;  // @ 0x825C9D64
constexpr float   kStandingResetTime         = 25.0f;  // @ 0x825C9D64  seconds

}  // namespace

/**
 * pongMover_UpdateVelocity @ 0x820CA080 | size: 0x30C
 *
 * Mixes the velocity that the stick asks for (+0x20, +0x24) with the one that
 * leads to the target, and keeps the result at +0x30 and +0x34. The same
 * velocity as the player sees it, from his side of the table, goes to +0x38.
 */
void pongMover_UpdateVelocity(void* moverPtr) {
    pongMover* const mover = static_cast<pongMover*>(moverPtr);
    const vec3 position = reinterpret_cast<const vec3&>(mover->m_creature->m_instance->m_matrix.row[3]);
    reinterpret_cast<vec3&>(mover->m_previousPosition) = position;

    if (mover->m_flags & kFlagHoldsTarget) {
        float& timeLeft = mover->m_timeLeft;
        timeLeft -= g_timeManager.m_frameTime;
        if (timeLeft <= 0.0f)
            mover->m_flags &= ~kFlagHoldsTarget;
    }

    vec3 velocity = {};
    const float stickShare = 1.0f - pongMover_GetTargetShare(mover);
    const float limit = mover->m_topSpeed;
    const float speed = ClampToRange(pongMover_GetMaxSpeed(mover), -limit, limit);
    alignas(16) vec3 part = {mover->m_stickX * speed, 0.0f, mover->m_stickZ * speed};
    velocity = rage::AddScaled(velocity, part, stickShare);

    const bool usesCallback = (mover->m_flags & kFlagUsesCallback) != 0;
    const float targetShare = pongMover_GetTargetShare(mover);
    const vec3* const toTarget = usesCallback ? pongMover_GetDirectTargetVelocity(&part, mover)
                                              : pongMover_GetTargetVelocity(&part, mover);
    velocity = rage::AddScaled(velocity, *toTarget, targetShare);

    pongMover_UpdateSpeedUp(mover);
    mover->m_inputX = velocity.x;
    mover->m_inputZ = velocity.z;
    if (g_moverStopsAtAreaEdge)
        pongMover_LimitAtAreaEdge(mover, &mover->m_inputX, &mover->m_inputZ);

    if (mover->m_isSpeedingUp && mover->m_inputX * mover->m_inputX + mover->m_inputZ * mover->m_inputZ <= kLowSpeedSquared)
        mover->m_usesSpeedUpAcceleration = !(std::fabs(mover->m_stickX) == 0.0f && std::fabs(mover->m_stickZ) == 0.0f);

    const bool isMirrored = !MatchSlots()->m_bFarSide[mover->m_creature->m_playerIndex];
    mover->m_velocityX = isMirrored ? -mover->m_inputX : mover->m_inputX;
    mover->m_velocityZ = isMirrored ? -mover->m_inputZ : mover->m_inputZ;

    if (mover->m_isStickIgnored && mover->m_inputX == 0.0f && mover->m_inputZ == 0.0f && mover->m_velocityX == 0.0f
        && mover->m_velocityZ == 0.0f) {
        mover->m_stickIgnoredTime += g_timeManager.m_frameTime;
        if (mover->m_stickIgnoredTime > kStandingResetTime) {
            mover->m_stickIgnoredTime = 0.0f;
            mover->m_isStickIgnored = 0;
        }
    }
}
