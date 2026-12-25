/**
 * pong_ball_flight.cpp — How the ball flies and the velocity that takes it to a target
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The table's middle is the origin, Z goes along the table and Y up. The ball
 * is moved by gravity, by drag and, across its spin, by the Magnus force. The
 * velocity for a shot is found by flying the ball again and again with two
 * unknowns (Newton's method with derivatives from small changes).
 */

#include "physics/ph_world.hpp"
#include "game/pong_lerp_queue.hpp"
#include "pong_ball_internal.hpp"
#include "game/pong_shell.hpp"
#include "game/match/match_timing.hpp"
#include "game/data/gd_game_data.hpp"
#include "game/data/gd_net_data.hpp"
#include "game/data/gd_unlock_mgr.hpp"
#include "game/table_dims.hpp"
#include "game/match/event_targets.hpp"
#include "rage/math/cross_product.hpp"
#include "rage/math/dot_product.hpp"
#include "rage/math/refined_estimate.hpp"
#include "rage/math/rounded_product.hpp"
#include "rage/math/scaled_sum.hpp"

#include <cfloat>
#include <cmath>
#include <new>

using namespace pongGuest;

extern gmBallNode* g_activeBallNodePtr;    // @ 0x82606570
extern float    g_lastBallHitTime;         // @ 0x82606574  time of the hit
extern float    g_ballHitTime;             // @ 0x8260657C
extern float    g_gravity[];               // @ 0x825CBCE0  gravity

extern "C" int32_t g_postHitVelocityCalls;  // @ 0x82606580  calls of ComputePostHitVelocity since this was cleared
float   g_ballSpinPower = 1.0f;             // @ 0x825C4940  result of GetSpinPower for the last hit
float   g_extraNetHeight = 0.0f;           // @ 0x826064B8

extern bool  IsOfflineMatch();                    // @ 0x822823E0
extern float ph_Atan2fSafe(float y, float x);                                        // @ 0x820D0550
extern void  ph_SinCos(float* outCos, float* outSin, float angle);                   // @ 0x820D04F0

namespace {

constexpr float kPi            = 3.1415927f;
constexpr float kTinyNumber    = 1e-6f;
constexpr float kMaxFlightTime = 24.0f;        // seconds
constexpr float kPitchStep     = 0.09817477f;  // pi / 32
constexpr float kSmallMargin   = 0.01f;        // @ 0x825C8078
constexpr int32_t kMaxCalls    = 128;
constexpr int32_t kMaxTries    = 64;

const pongBallInstance* Ball() {
    return *g_gameBallStatePtr;
}

/** Rounded before anything is added to it, as in the original. */
vec3 Scaled(const vec3& v, float scale) {
    return { rage::RoundedProduct(v.x, scale), rage::RoundedProduct(v.y, scale), rage::RoundedProduct(v.z, scale),
             rage::RoundedProduct(v.w, scale) };
}

bool HasSameSign(float a, float b) {
    return std::signbit(a) == std::signbit(b);
}

float WrapAngle(float angle) {
    if (angle > kPi)
        return angle - 2.0f * kPi;
    return angle < -kPi ? angle + 2.0f * kPi : angle;
}

/** The height above which the ball clears the net: more for the big ball. */
float NetTop() {
    const bool isBigBall = g_cheatStates[CHEAT_BIG_BALL].m_bEntered && IsOfflineMatch();
    const pongTableDims* const table = TableDims();
    return table->m_surfaceY + (isBigBall ? table->m_pNet->m_bigBallClearance : table->m_pNet->m_clearance)
         + g_extraNetHeight;
}

/** The ball has crossed the net's plane below its top. */
void CheckNet(pongShotFlight* flight, const vec3& now, const vec3& before, float netTop) {
    if (HasSameSign(before.z, now.z) || !(now.y < netTop || before.y < netTop))
        return;
    flight->m_netHeight = now.y;
    flight->m_hitsNet   = 1;
}

/** Moves the ball by one step and returns its acceleration. */
vec3 Step(const pongBallHit* shot, vec3* position, vec3* velocity, const vec3* spin, float time) {
    const vec3 acceleration = shot->GetAcceleration(velocity, spin);
    *velocity = rage::AddScaled(*velocity, acceleration, time);
    *position = rage::AddScaled(*position, *velocity, time);
    return acceleration;
}

/** How the end of a flight moves when an unknown grows. */
struct Slope {
    float x, z;
};

/** How far the end moves for a step of 0.1. */
Slope GetSlope(const vec3& changedEnd, const vec3& end) {
    return { rage::RoundedProduct(changedEnd.x - end.x, 10.0f), rage::RoundedProduct(changedEnd.z - end.z, 10.0f) };
}

/**
 * Solves a * outA + b * outB = error. When both slopes point the same way each
 * coordinate is taken for itself. False when there is nothing left to gain.
 */
bool SolveSteps(const Slope& a, const Slope& b, float errorX, float errorZ, float* outA, float* outB) {
    const float determinant = fmaf(b.z, a.x, -(b.x * a.z));
    if (std::fabs(determinant) > kTinyNumber) {
        const float inverse = 1.0f / determinant;
        *outA = fmaf(b.z, errorX, -(b.x * errorZ)) * inverse;
        *outB = fmaf(a.x, errorZ, -(a.z * errorX)) * inverse;
        return true;
    }
    const float sumX = b.x + a.x;
    const float sumZ = b.z + a.z;
    *outA = std::fabs(sumX) > 1e-12f ? errorX / sumX : 0.0f;
    *outB = std::fabs(sumZ) > 1e-12f ? errorZ / sumZ : 0.0f;
    // The original takes the absolute value of the second comparison, not of the step.
    return !(std::fabs(*outA) < 1e-12f && *outB < 1e-12f);
}

/** Moves a coordinate that is off the table a bit further off. */
float PushOut(float value, float edge) {
    if (value >= edge)
        return edge + 0.002f;
    return value <= -edge ? -(edge + 0.002f) : value;
}

}  // namespace

// ── The shot table ──────────────────────────────────────────────────────────

pongBallHit::pongBallHit() = default;

/** pongBallHit::~pongBallHit @ 0x822824A8 | size: 0x60 (the deleting destructor; it destroys the hit data) */
pongBallHit::~pongBallHit() = default;

namespace {

/** Constructs and destroys g_playerShots, whose memory is defined in globals_shared.c. */
struct ShotTableLifetime {
    /** @ 0x8257EB80 | size: 0x8C, part of the static initialisers */
    ShotTableLifetime() {
        for (pongBallHit& shot : g_playerShots)
            new (&shot) pongBallHit;
    }
    /** @ 0x82583EC0 | size: 0x48, called at exit */
    ~ShotTableLifetime() {
        // Not through the table, as in the original.
        g_playerShots[1].pongBallHit::~pongBallHit();
        g_playerShots[0].pongBallHit::~pongBallHit();
    }
} s_shotTableLifetime;

}  // namespace

// ── Steps of the flight ─────────────────────────────────────────────────────

/** pongBallHit::GetAcceleration @ 0x822832D0 | size: 0x188 */
vec3 pongBallHit::GetAcceleration(const vec3* velocity, const vec3* spin) const {
    vec3 result = rage::CrossProduct(*spin, *velocity);
    // A ball that flies more across the table than along it is not bent.
    if (std::fabs(velocity->x) >= std::fabs(velocity->z) * static_cast<float>(tan(1.0471975430846214))) {
        result.x = 0.0f;
        result.z = 0.0f;
    }
    result = Scaled(result, 0.004f);  // @ 0x825C75F0

    const rage::phArchetype* const archetype = Ball()->Archetype();
    const float speedSquared = rage::DotProduct3(*velocity, *velocity);
    if (speedSquared > kTinyNumber) {
        const float drag =  // @ 0x825C75FC, 0x825C8078
            m_hit.m_swingType == pongBallHitData::SWING_ITZ_FULL ? 0.011f : 0.01f;
        result = rage::SubtractScaled(result, *velocity, sqrtf(speedSquared) * drag);
    }
    const float gravityFactor = archetype->GetGravityFactor();
    return rage::AddScaled(result, *reinterpret_cast<const vec3*>(g_gravity), gravityFactor);
}

/**
 * pongBallHit::Bounce @ 0x822830E0 | size: 0x1F0
 *
 * Changes the velocity and the spin if the surface of the ball moves into the
 * other one. Friction either stops the sliding, which takes 2/5 of it from the
 * way of a ball, or is limited by the strength of the impact.
 */
void pongBallHit::Bounce(const vec3* normal, vec3* position, vec3* velocity, vec3* spin, float radius,
                      float friction, float restitution) const {
    vec3 impulse = {};
    vec3 spinChange = {};
    const vec3  turning  = Scaled(rage::CrossProduct(*spin, *normal), -radius);
    const vec3  contact  = { velocity->x + turning.x, velocity->y + turning.y, velocity->z + turning.z,
                             velocity->w + turning.w };
    const float approach = -rage::DotProduct3(contact, *normal);
    if (approach > 0.0f) {
        const vec3  into        = Scaled(*normal, -approach);
        const vec3  sliding     = rage::AddScaled(contact, into, -1.0f);
        const float slideSquared = rage::DotProduct3(sliding, sliding);
        const float limit       = approach * friction * (approach * friction);
        impulse = Scaled(into, -(restitution + 1.0f));
        if (slideSquared * 0.16f <= limit && limit > kTinyNumber) {
            impulse = rage::SubtractScaled(impulse, sliding, (restitution + 1.0f) * 0.4f);  // @ 0x825C9A40
        } else {
            const float inverse = slideSquared == 0.0f ? 0.0f : 1.0f / sqrtf(slideSquared);
            impulse = rage::AddScaled(impulse, sliding, inverse * approach * friction * -2.0f);
        }
        spinChange = rage::CrossProduct(Scaled(*normal, -(1.5f / radius)), impulse);  // @ 0x825C9C8C
    }
    *velocity = rage::AddScaled(*velocity, impulse, 1.0f);
    *spin     = rage::AddScaled(*spin, spinChange, 1.0f);
    *position = rage::AddScaled(*position, *normal, 0.002f);
}

/** CheckNet, for a flight that may be missing. phBoundCapsule_4010_2h @ 0x82284010 | size: 0x68 */
void pongBallHit_CheckNet(pongShotFlight* flight, const vec3* now, const vec3* before, float netTop) {
    if (flight != nullptr)
        CheckNet(flight, *now, *before, netTop);
}

/**
 * pongBallHit::Simulate @ 0x82284078 | size: 0x740
 *
 * With `checksTarget` a target behind the table ends the flight as soon as the
 * ball is above the table's height.
 */
void pongBallHit::Simulate(const vec3* ball, const vec3* velocity, const vec3* spin, const vec3* target, bool isServe,
                        vec3* outEnd, bool checksTarget, pongShotFlight* flight) const {
    alignas(16) vec3 turning  = *spin;
    alignas(16) vec3 moving   = *velocity;
    alignas(16) vec3 position = *ball;
    alignas(16) vec3 before   = {};  // not set in the original
    vec3 acceleration = {};
    float time = 0.0f;

    const float stepTime = 1.0f / static_cast<float>(static_cast<int32_t>(static_cast<const pongShell*>(g_pShell)->m_fRefreshRate + 0.5f));
    const pongTableDims* const table = TableDims();
    const float halfX  = table->m_extentX * 0.5f;
    const float halfZ  = table->m_extentZ * 0.5f;
    const float radius = BallRadius();
    const float netTop = NetTop();
    const bool  isTargetBehind = checksTarget && std::fabs(target->z) > halfZ;
    const float restHeight = BallRestHeight();

    bool isBesideTable = flight != nullptr && ball->y < restHeight && !isTargetBehind
                      && (std::fabs(ball->z) > halfZ || std::fabs(ball->x) > halfX);
    while ((position.y > restHeight || moving.y > 0.0f) && time < kMaxFlightTime
           && (!isTargetBehind || position.y < restHeight)) {
        before = position;
        acceleration = Step(this, &position, &moving, &turning, stepTime);
        time += stepTime;
        if (flight != nullptr) {
            CheckNet(flight, position, before, netTop);
            flight->m_peakHeight = flight->m_peakHeight - position.y >= 0.0f ? flight->m_peakHeight : position.y;
        }
        if (!isBesideTable)
            continue;
        if (before.y < restHeight) {
            const bool wasOutX = std::fabs(before.x) > halfX;
            const bool wasOutZ = std::fabs(before.z) > halfZ;
            const bool isInX   = std::fabs(position.x) < halfX;
            const bool isInZ   = std::fabs(position.z) < halfZ;
            if ((wasOutX && isInX && (!wasOutZ || isInZ)) || (wasOutZ && isInZ && (!wasOutX || isInX))) {
                flight->m_isUnderTable = 1;
                flight->m_edgeEntry    = before;
                isBesideTable = false;
                continue;
            }
        }
        if (position.y >= restHeight) {
            flight->m_isUnderTable = 0;
            isBesideTable = false;
        }
    }

    if (!(position.y <= restHeight && before.y > restHeight)) {
        *outEnd = position;
        return;
    }
    // Back to the moment when the ball touched the table.
    const float late = moving.y < -1e-6f ? (position.y - restHeight) / moving.y : 0.0f;
    position = rage::SubtractScaled(position, moving, late);
    if (!isServe) {
        *outEnd = position;
        return;
    }

    if (flight != nullptr) {
        flight->m_bounce = position;
        const pongTableDims* const now = TableDims();
        flight->m_isBounceGood = HasSameSign(position.z, ball->z)
                              && std::fabs(position.z) <= now->m_extentZ * 0.5f - kSmallMargin
                              && std::fabs(position.x) <= now->m_extentX * 0.5f - kSmallMargin;
    }
    moving = rage::SubtractScaled(moving, acceleration, late);
    const rage::phMaterial* const material = rage::phInst_GetBound(Ball())->GetMaterial(0);
    alignas(16) static const vec3 kUp = { 0.0f, 1.0f, 0.0f, 0.0f };  // @ 0x825CB7A0
    Bounce(&kUp, &position, &moving, &turning, radius,
           material->m_friction * TableDims()->m_friction, m_hit.m_elasticity);
    Step(this, &position, &moving, &turning, late);
    pongBallHit_CheckNet(flight, &position, &before, netTop);

    while ((position.y > restHeight || moving.y > 0.0f) && time < kMaxFlightTime) {
        before = position;
        Step(this, &position, &moving, &turning, stepTime);
        time += stepTime;
        if (flight != nullptr) {
            CheckNet(flight, position, before, netTop);
            flight->m_peakHeight = flight->m_peakHeight - position.y >= 0.0f ? flight->m_peakHeight : position.y;
        }
    }
    *outEnd = rage::SubtractScaled(position, moving, (position.y - restHeight) / moving.y);
}

// ── Velocity for a target ───────────────────────────────────────────────────

/**
 * pongBallHit::ComputePostHitVelocity @ 0x822860D8 | size: 0xF68
 *
 * Without a candidate and for no serve the speed is given and the two angles
 * are searched; otherwise the pitch is given and the speed is searched. When
 * the flight that was found is not allowed, either the candidate gets a better
 * target or the search starts again with another target or pitch.
 *
 * `isDirect` starts with a lower pitch and allows ways under the table's edge.
 */
bool pongBallHit::ComputePostHitVelocity(const vec3* ball, const vec3* target, float speed, const vec3* spin,
                                      bool isServe, vec3* outVelocity, bool isDirect, bool checksTarget, float pitch,
                                      pongShotCandidate* candidate) const {
    if (++g_postHitVelocityCalls > kMaxCalls) {
        rage_DebugLog("ComputePostHitVel called itself too many times.");
        outVelocity->z = ball->z > target->z ? -speed : speed;
        outVelocity->x = 0.0f;
        outVelocity->y = 0.0f;
        return false;
    }

    const float firstSpeed = speed;
    const float firstPitch = pitch;
    alignas(16) vec3 velocity = *target;
    const float wayX = ball->x - target->x;
    const float wayZ = ball->z - target->z;
    const float distance = sqrtf(fmaf(wayZ, wayZ, wayX * wayX));
    float heading = distance > kTinyNumber ? static_cast<float>(asin((target->x - ball->x) / distance)) : 0.0f;

    const float maxPitch = m_hit.m_maxPitch;
    if (!isServe && candidate == nullptr) {
        const float aimY = isDirect ? target->y : target->y + 1.0f;
        const vec3  way  = { ball->x - target->x, ball->y - aimY, ball->z - target->z, 0.0f };
        const float length = rage::RefinedLength(rage::DotProduct3(way, way));
        const float direct = static_cast<float>(asin((aimY - ball->y) / length));
        pitch = direct - maxPitch >= 0.0f ? maxPitch : direct;
    }
    const float restHeight = BallRestHeight();
    const float minPitch = !isServe && !(ball->y > restHeight) ? ph_Atan2fSafe(restHeight - ball->y, distance)
                                                               : -1.5707964f;

    alignas(16) pongShotFlight flight;
    flight.m_peakHeight = 0.0f;  // both are kept from one try to the next
    flight.m_netHeight  = 0.0f;
    alignas(16) vec3 end, changedEnd, changed;
    vec3    best = velocity;
    float   bestError = FLT_MAX, bestPeak = 0.0f, bestNetHeight = 0.0f;
    uint8_t isUnderTable = 0, hitsNet = 0, isBounceGood = 1;
    float   headingStep = 0.0f, pitchStep = 0.0f, speedStep = 0.0f;
    float   lastError = 1e8f;
    int32_t tries = 0, setbacks = 0, halvings = 0;

    while (tries < kMaxTries) {
        const float cosHeading = ball->z > 0.0f ? -static_cast<float>(cos(heading)) : static_cast<float>(cos(heading));
        const float sinHeading = static_cast<float>(sin(heading));
        const float cosPitch   = static_cast<float>(cos(pitch));
        const float sinPitch   = static_cast<float>(sin(pitch));
        flight.m_isBounceGood = 1;
        flight.m_isUnderTable = 0;
        flight.m_hitsNet      = 0;
        velocity.x = cosPitch * sinHeading * speed;
        velocity.y = sinPitch * speed;
        velocity.z = cosPitch * cosHeading * speed;
        Simulate(ball, &velocity, spin, target, isServe, &end, checksTarget, &flight);
        const float errorX = target->x - end.x;
        const float errorZ = target->z - end.z;
        const float error  = fmaf(errorZ, errorZ, errorX * errorX);

        if (!(error < lastError) && tries != 0) {  // worse: go back half of the last step
            headingStep *= 0.5f;
            pitchStep   *= 0.5f;
            speedStep   *= 0.5f;
            heading = WrapAngle(heading - headingStep);
            pitch   = WrapAngle(pitch - pitchStep);
            if ((halvings == 0 && ++setbacks > 4) || ++halvings > 4) {
                velocity = best;
                break;
            }
            continue;
        }
        if (error < bestError) {
            bestError     = error;
            bestPeak      = flight.m_peakHeight;
            bestNetHeight = flight.m_netHeight;
            isUnderTable  = flight.m_isUnderTable;
            hitsNet       = flight.m_hitsNet;
            isBounceGood  = flight.m_isBounceGood;
            best = velocity;
            if (error < 0.0001f)
                break;
        }

        const float changedHeading = WrapAngle(heading + 0.1f);
        float changedCos = static_cast<float>(cos(changedHeading));
        float changedSin = static_cast<float>(sin(changedHeading));
        if (ball->z > 0.0f)
            changedCos = -changedCos;
        changed.x = changedSin * cosPitch * speed;
        changed.y = sinPitch * speed;
        changed.z = changedCos * cosPitch * speed;
        Simulate(ball, &changed, spin, target, isServe, &changedEnd, checksTarget, nullptr);
        const Slope byHeading = GetSlope(changedEnd, end);

        float stepA, stepB;
        if (!isServe && candidate == nullptr) {
            ph_SinCos(&changedCos, &changedSin, WrapAngle(pitch + 0.1f));
            changed.x = changedCos * sinHeading * speed;
            changed.y = changedSin * speed;
            changed.z = changedCos * cosHeading * speed;
            Simulate(ball, &changed, spin, target, isServe, &changedEnd, checksTarget, nullptr);
            const Slope byPitch = GetSlope(changedEnd, end);
            if (!SolveSteps(byHeading, byPitch, errorX, errorZ, &stepA, &stepB)) {
                velocity = best;
                break;
            }
            const float least = minPitch - pitch + 0.5f >= 0.0f ? minPitch - pitch : -0.5f;
            const float most  = maxPitch - pitch - 0.5f >= 0.0f ? 0.5f : maxPitch - pitch;
            pitchStep   = ClampToRange(stepB, least, most);
            headingStep = ClampToRange(stepA, -0.5f, 0.5f);
            heading = WrapAngle(headingStep + heading);
            pitch   = WrapAngle(pitchStep + pitch);
        } else {
            changed.x = (speed + 0.1f) * cosPitch * sinHeading;
            changed.y = (speed + 0.1f) * sinPitch;
            changed.z = (speed + 0.1f) * cosPitch * cosHeading;
            Simulate(ball, &changed, spin, target, isServe, &changedEnd, checksTarget, nullptr);
            const Slope bySpeed = GetSlope(changedEnd, end);
            if (!SolveSteps(byHeading, bySpeed, errorX, errorZ, &stepA, &stepB)) {
                velocity = best;
                break;
            }
            const float least = -speed + 5.0f >= 0.0f ? -speed : -5.0f;
            speedStep   = ClampToRange(stepB, least, 5.0f);
            headingStep = ClampToRange(stepA, -0.5f, 0.5f);
            heading = WrapAngle(headingStep + heading);
            speed   = speedStep + speed;
        }
        lastError = error;
        halvings  = 0;
        ++tries;
    }

    alignas(16) vec3 newTarget = *target;
    const pongTableDims* const table = TableDims();
    if (isUnderTable && !isDirect) {
        // Aim beside the table where the ball came in under it, but not too close to the ball.
        const float radius = BallRadius();
        newTarget.x = PushOut(flight.m_edgeEntry.x, table->m_extentX * 0.5f + radius);
        newTarget.y = target->y;
        newTarget.z = PushOut(flight.m_edgeEntry.z, table->m_extentZ * 0.5f + radius);
        const float byHeight = (target->y - ball->y) * 0.5f;
        const float bySide   = std::fabs(ball->x - newTarget.x) * 2.0f;
        const float gap      = byHeight - bySide >= 0.0f ? byHeight : bySide;
        if (newTarget.z > 0.0f) {
            if (newTarget.z > ball->z - gap)
                newTarget.z = ball->z - gap;
        } else if (newTarget.z < 0.0f) {
            if (newTarget.z < ball->z + gap)
                newTarget.z = ball->z + gap;
        }
        if (candidate == nullptr)
            return ComputePostHitVelocity(ball, &newTarget, firstSpeed, spin, false, outVelocity, true, true,
                                          firstPitch, nullptr);
        candidate->m_isGood     = 0;
        candidate->m_peakHeight = bestPeak;
        candidate->m_hitsNet    = hitsNet;
        candidate->m_netHeight  = bestNetHeight;
        candidate->m_velocity   = velocity;
        candidate->m_target     = newTarget;
        *outVelocity = velocity;
        return true;
    }

    if (isServe) {
        if (firstPitch < 0.0f && candidate == nullptr && hitsNet) {
            const float lower = isBounceGood && firstPitch >= -1.0799224f ? firstPitch - kPitchStep : 0.0f;
            return ComputePostHitVelocity(ball, target, speed, spin, isServe, outVelocity, isDirect, checksTarget,
                                          lower, nullptr);
        }
        if (firstPitch < 0.0f ? !isBounceGood : firstPitch >= 0.0f && hitsNet) {
            if (candidate == nullptr && firstPitch <= maxPitch - kPitchStep) {
                const float higher = firstPitch + kPitchStep;
                return ComputePostHitVelocity(ball, target, speed, spin, isServe, outVelocity, isDirect,
                                              checksTarget, -higher >= 0.0f ? 0.0f : higher, nullptr);
            }
            if (hitsNet && std::fabs(target->z) > 0.2f) {  // @ 0x825C8084
                newTarget.x = target->x;
                newTarget.y = target->y;
                newTarget.z = rage::RoundedProduct(newTarget.z, 0.75f);
                if (candidate == nullptr)
                    return ComputePostHitVelocity(ball, &newTarget, speed, spin, isServe, outVelocity, isDirect,
                                                  checksTarget, -kPitchStep, nullptr);
            }
        }
        if (!isBounceGood) {  // move the target by what the first bounce missed
            bool isMoved = false;
            const vec3& bounce = flight.m_bounce;
            const float edgeX = table->m_extentX * 0.5f;
            const float edgeZ = table->m_extentZ * 0.5f;
            if (std::fabs(bounce.x) > edgeX) {
                newTarget.x -= bounce.x - (bounce.x > 0.0f ? edgeX - kSmallMargin : kSmallMargin - edgeX);
                isMoved = true;
            }
            if (std::fabs(bounce.z) > edgeZ) {
                newTarget.z -= bounce.z - (bounce.z > 0.0f ? edgeZ - kSmallMargin : kSmallMargin - edgeZ);
                isMoved = true;
            } else if (!HasSameSign(bounce.z, ball->z)) {
                newTarget.z -= bounce.z;
                isMoved = true;
            }
            if (isMoved && candidate == nullptr)
                return ComputePostHitVelocity(ball, &newTarget, firstSpeed, spin, isServe, outVelocity, isDirect,
                                              checksTarget, -kPitchStep, nullptr);
        }
    } else if (candidate != nullptr && hitsNet) {  // aim further by what is missing above the net
        const float missing = table->m_surfaceY + g_extraNetHeight + BallRadius() - bestNetHeight;
        newTarget.z = (ball->z > 0.0f ? -missing : missing) + newTarget.z;
    }

    *outVelocity = velocity;
    if (candidate == nullptr)
        return tries < kMaxTries;
    candidate->m_peakHeight = bestPeak;
    candidate->m_netHeight  = bestNetHeight;
    candidate->m_velocity   = velocity;
    candidate->m_target     = newTarget;
    candidate->m_isGood     = !isUnderTable && isServe == (isBounceGood != 0) && !(isServe && hitsNet);
    candidate->m_hitsNet    = hitsNet;
    return true;
}

// ── The hit ─────────────────────────────────────────────────────────────────

/** pongBallHit::OnHit @ 0x82282758 | size: 0x90 */
void pongBallHit::OnHit() {
    g_currentInputSlot = m_slot;
    g_lastBallHitTime = GetMatchTiming()->m_time;
    float time = -1.0f;  // @ 0x825C5938
    if (g_ballHitTime < 0.0f) {
        time = g_ballHitTime + g_lastBallHitTime;
        g_ballHitTime = 0.0f;
        g_lastBallHitTime = time;
    }
    Launch(time, true, true, true);
    PostSpinMessage();
}

/**
 * pongBallHit::Launch @ 0x822827E8 | size: 0x264
 *
 * Works out the velocity, colours the trails by the kind of swing and hands
 * the shot to the prediction, which moves the ball from then on. A serve has
 * its velocity already.
 */
bool pongBallHit::Launch(float time, bool /*unused*/, bool keepsQueue, bool isHit) {
    int32_t color = 0;
    switch (m_hit.m_swingType) {
    case 6:
    case 8:  color = 1; break;
    case 9:
    case 11: color = 2; break;
    case 10: color = 3; break;
    default: break;
    }
    g_activeBallNodePtr->SetTrails(color);

    alignas(16) vec3 spin, velocity;
    bool isFound = true;
    if (m_hit.m_flags & pongBallHitData::kFlagServe) {
        velocity = m_hit.m_serveHitVelocity;
        spin     = m_hit.m_serveHitAngularVelocity;
    } else {
        Ball()->Archetype()->SetGravityFactor(m_hit.m_gravity / g_gravity[1]);
        g_postHitVelocityCalls = 0;
        if (g_pGameData->m_controlModes[m_slot] == gdGameData::CONTROL_REMOTE)
            spin = m_hit.m_spinVelocity;
        else
            pongBallHitData::GetAngularVelocity(&m_hit.m_spinAxis, &spin, &m_hit, true);
        isFound = FindVelocity(&m_hit.m_ballPos, &m_hit.m_worldTargetPos, &spin, &velocity, m_hit.m_postHitSpeed);
    }
    g_ballSpinPower = pongBallHit_GetSpinPower(&spin, &velocity);

    const uint16_t levelIndex = Ball()->m_levelIndex;
    if (LevelState(levelIndex) == rage::PH_LEVEL_ACTIVE)
        rage::phSimulator_Current()->Deactivate(levelIndex);
    if (isHit) {
        g_pBallPredictManager->m_duration  = 0.0f;
        g_pBallPredictManager->m_rate      = 0.0f;
        g_pBallPredictManager->m_startTime = 0.0f;
        g_pBallPredictManager->m_otherSideBounces  = 0;
        g_pBallPredictManager->m_serverSideBounces = 0;
    }
    ballPredict::ProcessHit(&m_hit, &velocity, &spin, time, true, keepsQueue);
    Ball()->Archetype()->SetGravityFactor(1.0f);
    return isFound;
}

/**
 * pongBallHit::PostSpinMessage @ 0x82282C50 | size: 0x21C
 *
 * Tells the others how the ball was spun: 27 to 32 for the kinds of swing 8 to
 * 10, otherwise 26 for a strong side spin and 22 to 25 for the X axis. The
 * original takes the positive part of X twice, so 22 and 23 are never sent.
 */
void pongBallHit::PostSpinMessage() const {
    const int   flags = SlotMask(m_slot) | kEventSendNow;
    const float x = m_hit.m_spinAxis.x;
    const float y = m_hit.m_spinAxis.y;
    const float positiveX = x > 0.0f ? x : 0.0f;
    const float negativeX = x >= 0.0f ? 0.0f : -x;
    int message;
    switch (m_hit.m_swingType) {
    case pongBallHitData::SWING_ITZ_SLAM:    message = positiveX > negativeX ? 28 : 27; break;
    case pongBallHitData::SWING_ITZ_PARTIAL: message = positiveX > negativeX ? 30 : 29; break;
    case pongBallHitData::SWING_ITZ_FULL:    message = positiveX > negativeX ? 32 : 31; break;
    default: {
        if (m_hit.m_swingType == pongBallHitData::SWING_SOFT)
            PostGameMessage(21, flags, 0, nullptr);
        const float left  = y > 0.0f ? y : 0.0f;
        const float right = y >= 0.0f ? 0.0f : -y;
        const float side  = left - right >= 0.0f ? left : right;
        if (side > positiveX && side > 0.5f)
            message = 26;
        else if (positiveX > positiveX)
            message = positiveX > 0.5f ? 23 : 22;
        else
            message = positiveX > 0.5f ? 25 : 24;
        break;
    }
    }
    PostGameMessage(message, flags, 0, nullptr);
}
