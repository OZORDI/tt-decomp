/**
 * pong_mover_steering.cpp - how a mover steers to its target and slows down
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The step of the mover, 0x820CA080, mixes these velocities with that of the
 * stick. A function that returns a vector gets the hidden result pointer as its
 * first argument.
 */

#include "platform/host_address.h"
#include "game/player/pong_player_internal.hpp"
#include "pong_creature.hpp"
#include "pong_creature_inst.hpp"
#include "pong_mover.hpp"
#include "game/data/gd_game_data.hpp"

#include <cmath>

using namespace pongGuest;

extern "C" float g_cm_frameRate;                                  // @ 0x825CAEC4  60, 1 / g_cm_frameTime
extern float pongMover_GetMaxSpeed(const pongMover* mover);         // @ 0x820CB4D0
extern float pongMover_GetMaxAcceleration(const pongMover* mover);  // @ 0x820CB368

float g_moverSpeedUpTime = 1.75f;  // @ 0x825C9D60  seconds; also read by the replays at 0x82284BB0

namespace {

constexpr uint8_t kFlagArrived = 1 << 3;  // of pongMover
constexpr float kStandingTime = 0.05f;    // @ 0x820290F0  seconds without a stick after which the mover counts as standing
constexpr float kMinDistanceSquared = 1e-6f;
constexpr int32_t kBoundToPlace = 2;      // pongCreature::m_playMode

// Distances below which the creature slows down.
constexpr float kInverseSideDistance = 1.44927537f;  // @ 0x8207A1BC  1 / 0.69
constexpr float kInverseDistance = 0.724637687f;     // @ 0x8207A1B8  1 / 1.38

/** Other ways to get to the target. `object` is m_steeringObject. */
using SteeringFunction = vec3* (*)(vec3* outVelocity, void* object, float maxSpeed);

template <typename T>
T FromGuest(uint32_t address) {
    return reinterpret_cast<T>(HostPointer(address));
}

float ClampTo(float value, float lower, float upper) {
    const float raised = value - lower >= 0.0f ? value : lower;
    return raised - upper >= 0.0f ? upper : raised;
}

const vec3& GetPosition(const pongMover* mover) {
    return reinterpret_cast<const vec3&>(mover->m_creature->m_instance->m_matrix.row[3]);
}

}  // namespace

/**
 * pongMover_GetTargetShare @ 0x820CB598 | size: 0x58 (was ph_GetCapsuleRadius)
 *
 * Share of the way to the target in the movement; the stick has the rest. It is
 * 1 while the target is held or a callback steers.
 */
float pongMover_GetTargetShare(const pongMover* mover) {
    constexpr uint8_t kFlagHoldsTarget  = 1 << 1;
    constexpr uint8_t kFlagUsesCallback = 1 << 4;
    if (mover->m_flags & (kFlagHoldsTarget | kFlagUsesCallback))
        return 1.0f;
    return mover->m_unk1C;
}

/**
 * pongMover_CalcVelocityTo @ 0x820CA9A0 | size: 0x1A8 (was phBoundCapsule_A9A0_g)
 *
 * Velocity from one point to another: the highest speed far away, less near
 * the target.
 */
vec3* pongMover_CalcVelocityTo(vec3* out, const pongMover* mover, const vec3* from, const vec3* to) {
    const vec3 way = { to->x - from->x, to->y - from->y, to->z - from->z, to->_pad - from->_pad };
    const float sideDistance = std::fabs(to->x - from->x);
    out->x = out->y = out->z = 0.0f;
    const float distance = sqrtf(way.x * way.x + way.z * way.z);
    const float timeLeft = mover->m_timeLeft;
    // With the step of refinement of the original: a way too long for its square gives NaN and not 0.
    const float lengthSquared = way.x * way.x + way.y * way.y + way.z * way.z;
    float inverseLength = 0.0f;
    if (lengthSquared != 0.0f) {
        const float estimate = 1.0f / sqrtf(lengthSquared);
        inverseLength = estimate + estimate * 0.5f * (1.0f - lengthSquared * estimate * estimate);
    }
    *out = { way.x * inverseLength, way.y * inverseLength, way.z * inverseLength, way._pad * inverseLength };

    float share;
    if (distance / timeLeft > pongMover_GetMaxSpeed(mover)) {
        share = 1.0f;
    } else {
        const float nearness = ClampTo(sideDistance > 0.0f ? sideDistance * kInverseSideDistance
                                                           : distance * kInverseDistance, 0.0f, 1.0f);
        share = nearness * nearness;
    }
    const float speed = std::fabs(pongMover_GetMaxSpeed(mover)) * share;
    out->x *= speed;
    out->y *= speed;
    out->z *= speed;
    out->_pad *= speed;
    return out;
}

/**
 * pongMover_GetTargetVelocity @ 0x820CA640 | size: 0x14C (was phBoundCapsule_A640_g)
 *
 * Velocity to m_posX and m_posZ. The mover keeps its movement while the target
 * has no share, and stops when it has arrived.
 */
vec3* pongMover_GetTargetVelocity(vec3* out, pongMover* mover) {
    out->x = mover->m_inputX;
    out->y = 0.0f;
    out->z = mover->m_inputZ;
    const vec3 position = GetPosition(mover);
    if (pongMover_GetTargetShare(mover) <= 0.0f)
        return out;

    const float wayX = mover->m_posX - position.x;
    const float wayZ = mover->m_posZ - position.z;
    if (sqrtf(wayX * wayX + wayZ * wayZ) <= mover->m_arrivalRadius) {
        *out = {};
        mover->m_flags |= kFlagArrived;
        return out;
    }

    const vec3 target = { mover->m_posX, position.y, mover->m_posZ };
    vec3 velocity;
    pongMover_CalcVelocityTo(&velocity, mover, &position, &target);
    const float limit = mover->m_topSpeed;
    out->x = ClampTo(velocity.x, -limit, limit);
    out->z = ClampTo(velocity.z, -limit, limit);
    return out;
}

/**
 * pongMover_GetDirectTargetVelocity @ 0x820CA790 | size: 0x20C (was phBoundCapsule_A790_g)
 *
 * Velocity that reaches m_posX and m_posZ in the next step, unless that is too
 * fast. m_steeringCallback can replace the calculation.
 */
vec3* pongMover_GetDirectTargetVelocity(vec3* out, pongMover* mover) {
    out->x = out->y = out->z = 0.0f;
    if (!(pongMover_GetTargetShare(mover) > 0.0f))
        return out;

    const vec3 position = GetPosition(mover);
    const vec3 way = { mover->m_posX - position.x, 0.0f, mover->m_posZ - position.z };
    const float distanceSquared = way.x * way.x + way.z * way.z;
    const bool isBound = mover->m_creature->m_playMode == kBoundToPlace && (mover->m_flags & pongMover::kHasTarget) != 0;
    if (!(distanceSquared > (isBound ? mover->m_arrivalRadiusSquared : kMinDistanceSquared))) {
        mover->m_flags |= kFlagArrived;
        return out;
    }

    const float limit = mover->m_topSpeed;
    if (mover->m_steeringCallback != 0) {
        vec3 velocity;
        *out = *FromGuest<SteeringFunction>(mover->m_steeringCallback)(&velocity, FromGuest<void*>(mover->m_steeringObject), limit);
        return out;
    }
    float speed = sqrtf(distanceSquared) * g_cm_frameRate;
    if (speed > limit)
        speed = limit;
    const vec3 direction = NormalizeOrZero(way);
    *out = { direction.x * speed, direction.y * speed, direction.z * speed };
    return out;
}

/**
 * pongMover_UpdateSpeedUp @ 0x820CA390 | size: 0xF4 (was game_A390)
 *
 * m_isSpeedingUp is set once the stick was let go for a moment. It ends, and
 * with it the acceleration of m_usesSpeedUpAcceleration, when the player has moved for
 * g_moverSpeedUpTime or turns round.
 */
void pongMover_UpdateSpeedUp(pongMover* mover) {
    const float stickX = mover->m_stickX;
    const float stickZ = mover->m_stickZ;
    float& previousX = mover->m_lastStickX;
    float& previousZ = mover->m_lastStickZ;

    if (std::fabs(stickX) == 0.0f && std::fabs(stickZ) == 0.0f) {
        if (mover->m_isSpeedingUp) {
            mover->m_usesSpeedUpAcceleration = 0;
            return;
        }
        mover->m_standingTime += g_cm_frameTime;
        if (mover->m_standingTime > kStandingTime) {
            mover->m_speedUpTime = 0.0f;
            previousX = 0.0f;
            previousZ = 0.0f;
            mover->m_standingTime = 0.0f;
            mover->m_isSpeedingUp = 1;
        }
        return;
    }

    bool isOver = previousX * stickX < 0.0f || previousZ * stickZ < 0.0f;
    if (!isOver && mover->m_isSpeedingUp) {
        mover->m_speedUpTime += g_cm_frameTime;
        isOver = mover->m_speedUpTime >= g_moverSpeedUpTime;
    }
    if (isOver) {
        mover->m_usesSpeedUpAcceleration = 0;
        mover->m_isSpeedingUp = 0;
    }
    mover->m_standingTime = 0.0f;
}

/**
 * pongMover_LimitAtAreaEdge @ 0x820CA488 | size: 0x1B4 (was phBoundCapsule_A488_g)
 *
 * Lowers a velocity so that the creature can still stop before it leaves the
 * area of its player.
 */
void pongMover_LimitAtAreaEdge(const pongMover* mover, float* velocityX, float* velocityZ) {
    vec3 lower;
    vec3 upper;
    g_pGameData->GetPlayerArea(static_cast<int>(mover->m_playerIndex), &lower.x, &upper.x);
    const vec3 position = GetPosition(mover);
    const float acceleration = pongMover_GetMaxAcceleration(mover);

    const auto limit = [acceleration](float* velocity, float place, float low, float high) {
        if (*velocity < 0.0f) {
            const float slowest = -sqrtf(std::fabs(place - low) * acceleration * 2.0f);
            const float raised = *velocity - slowest >= 0.0f ? *velocity : slowest;
            *velocity = raised >= 0.0f ? 0.0f : raised;
        } else if (*velocity > 0.0f) {
            *velocity = ClampTo(*velocity, 0.0f, sqrtf(std::fabs(place - high) * acceleration * 2.0f));
        }
    };
    limit(velocityX, position.x, lower.x, upper.x);
    limit(velocityZ, position.z, lower.z, upper.z);
}
