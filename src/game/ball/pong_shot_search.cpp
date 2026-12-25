/**
 * pong_shot_search.cpp — Choosing the velocity of a shot and of a serve
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Both try many pitches with pongShot::ComputePostHitVelocity. For a serve the
 * value of the serve meter then chooses between good serves and faults.
 */

#include "pong_ball_internal.hpp"
#include "game/data/gd_game_data.hpp"
#include "rage/math/refined_estimate.hpp"

#include <cmath>
#include <utility>

using namespace pongGuest;

extern int32_t g_postHitVelocityCalls;     // @ 0x82606580  calls of ComputePostHitVelocity since this was cleared
extern float   g_extraNetHeight;           // @ 0x826064B8

namespace {

constexpr int32_t kMaxCandidates = 32;
constexpr float kPerStep       = 0.032258064f;  // 1 / 31
constexpr float kServeSpeed    = 5.0f;          // where the search for the speed begins

float LengthSquared(const vec3& v) {
    return v.x * v.x + v.y * v.y + v.z * v.z;
}
float InverseLength(const vec3& v) {
    return rage::RefinedInverseRoot(LengthSquared(v));
}
float Length(const vec3& v) {
    return LengthSquared(v) * InverseLength(v);
}

float BaseOfNetTop() {
    return TableDims()->m_surfaceY + g_extraNetHeight;
}

/** Puts a candidate before the first one with a score that is not higher. */
void InsertByScore(pongShotCandidate* candidate, int32_t count, pongShotCandidate** sorted) {
    int32_t place = 0;
    while (place < count && !(candidate->m_score >= sorted[place]->m_score))
        ++place;

    // The candidate that is taken out of each place goes to the next one.
    for (int32_t i = place; i < count + 1; ++i)
        std::swap(candidate, sorted[i]);
}

/** Picks from the good serves: the further `value` is in its range, the later. */
pongShotCandidate* PickServe(const pongServeSearch& search, float value, float perUnit, int32_t goodCount) {
    int32_t index = static_cast<int32_t>(value * perUnit * static_cast<float>(goodCount - 1));
    if (index < 0)
        index = 0;
    else if (index > 32)
        index = 32;  // the first of the faults; the original goes that far
    return (&search.m_sorted[0][0])[index];
}

}  // namespace

// ── Shots ───────────────────────────────────────────────────────────────────

/** pongShot::SweepPitch @ 0x82285A70 | size: 0x218 */
void pongShot::SweepPitch(const vec3* ball, const vec3* target, float speed, const vec3* spin, pongPitchSweep* sweep,
                          bool goesUp) const {
    int32_t count = 0;
    if (goesUp) {
        for (float pitch = sweep->m_from; pitch < sweep->m_to && count < kMaxCandidates; pitch += sweep->m_step) {
            pongShotCandidate* const candidate = &sweep->m_candidates[count++];
            candidate->m_pitch = pitch;
            g_postHitVelocityCalls = 0;
            ComputePostHitVelocity(ball, target, speed, spin, false, &candidate->m_velocity, false, false, pitch,
                                   candidate);
        }
    } else {
        for (float pitch = sweep->m_to; pitch > sweep->m_from && count < kMaxCandidates; pitch -= sweep->m_step) {
            pongShotCandidate* const candidate = &sweep->m_candidates[count++];
            candidate->m_pitch = pitch;
            g_postHitVelocityCalls = 0;
            ComputePostHitVelocity(ball, target, speed, spin, false, &candidate->m_velocity, false, false, pitch,
                                   candidate);
            vec3& velocity = candidate->m_velocity;
            const float length = Length(velocity);
            const float most   = m_hit.m_postHitSpeed;
            if (length > 0.0f && length > most) {
                const float scale = InverseLength(velocity);
                velocity = { velocity.x * scale * most, velocity.y * scale * most, velocity.z * scale * most,
                             velocity.w * scale * most };
            }
        }
    }
    sweep->m_count = count;
}

/**
 * pongShot::FindVelocity @ 0x822851D0 | size: 0x51C
 *
 * Swings 6 and 11 take the first velocity that is found. For the others the
 * kick moves the pitch up or down from there; up only as far as the distance
 * from the table allows.
 */
bool pongShot::FindVelocity(const vec3* ball, const vec3* target, const vec3* spin, vec3* outVelocity,
                            float speed) {
    // All three coordinates are compared, not the distances. The lane masks at 0x82619BE0 and 0x82619BD0
    // are set at run time; that they leave out the fourth lane is an assumption.
    const bool isBehindTarget = m_hit.m_ballPos.x > m_hit.m_worldTargetPos.x
                             && m_hit.m_ballPos.y > m_hit.m_worldTargetPos.y
                             && m_hit.m_ballPos.z > m_hit.m_worldTargetPos.z;
    alignas(16) vec3 aim = *target;
    aim.y = BallRestHeight();
    g_postHitVelocityCalls = 0;
    ComputePostHitVelocity(ball, &aim, speed, spin, false, outVelocity, false, false,
                           isBehindTarget ? -0.09817477f : 1.5707964f, nullptr);
    if (m_hit.m_swingType == pongBallHitData::SWING_SPECIAL || m_hit.m_swingType == pongBallHitData::SWING_ITZ_MAX)
        return true;

    const vec3  flat = { outVelocity->x, 0.0f, outVelocity->z, outVelocity->w };
    const float flatScale = InverseLength(flat);
    const float scale     = InverseLength(*outVelocity);
    const float pitch = static_cast<float>(acos(flat.x * flatScale * (outVelocity->x * scale)
                                              + flat.y * flatScale * (outVelocity->y * scale)
                                              + flat.z * flatScale * (outVelocity->z * scale)));
    alignas(16) pongPitchSweep up;
    up.m_from = pitch;
    up.m_to   = m_hit.m_maxPitch;
    up.m_step = (up.m_to - pitch) * kPerStep - 1e-6f;
    SweepPitch(ball, &aim, speed, spin, &up, true);

    alignas(16) pongPitchSweep down;
    down.m_from = ball->y > BallRestHeight() ? 0.0f : 0.01f;  // @ 0x825C8078
    down.m_to   = pitch;
    down.m_step = (pitch - down.m_from) * kPerStep - 1e-6f;
    SweepPitch(ball, &aim, speed, spin, &down, false);

    const float halfZ   = TableDims()->m_extentZ * 0.5f;
    const float nearest = halfZ + 0.2f;  // @ 0x825C8084
    const float farthest = TableDims()->m_extentZ * 0.5f + g_pGameData->m_areaDistance
                         + g_pGameData->m_areaLength + halfZ;
    const float place   = ClampToRange(std::fabs(m_hit.m_ballPos.z), nearest, farthest);
    const float share   = ClampToRange((place - nearest) / (farthest - nearest), 0.0f, 1.0f);
    const float maxDegrees = 62.0f - share * 30.0f;

    const int32_t kick  = ShotEntry(g_currentInputSlot)->m_kickPitchOffset;
    const int32_t steps = kick < 0 ? -kick : kick;
    const pongShotCandidate* chosen;
    if (kick >= 0) {
        if (up.m_count <= 0) {
            m_hit.m_pitch = pitch;
            return true;
        }
        chosen = &up.m_candidates[steps];
        for (int32_t i = steps; i >= 0; --i) {
            chosen = &up.m_candidates[i];
            if (chosen->m_pitch < maxDegrees * 0.017453292f)
                break;
        }
    } else {
        if (down.m_count <= 0) {
            m_hit.m_pitch = pitch;
            return true;
        }
        chosen = &down.m_candidates[steps];
    }
    m_hit.m_pitch = chosen->m_pitch;
    outVelocity->x = chosen->m_velocity.x;
    outVelocity->y = chosen->m_velocity.y;
    outVelocity->z = chosen->m_velocity.z;
    return true;
}

// ── Serves ──────────────────────────────────────────────────────────────────

/** Not far over the net and low. pongShotCandidate::IsNearMiss @ 0x82285170 | size: 0x5C */
bool pongShotCandidate::IsNearMiss() const {
    return m_netHeight < 0.89f && m_netHeight >= 0.8f && m_peakHeight >= 0.99f && m_peakHeight < 1.25f;
}

/** pongShot::RateServe @ 0x82285C88 | size: 0xD0 */
bool pongShot::RateServe(pongShotCandidate* candidate) const {
    const float netTop = BaseOfNetTop();
    candidate->m_score = netTop;
    if (!candidate->m_isGood || candidate->m_netHeight < netTop * 1.01f) {
        candidate->m_score  = netTop - 5.0f;
        candidate->m_isGood = 0;
        if (candidate->m_peakHeight > 1.2f)  // @ 0x825C5834
            candidate->m_score -= 10.0f;     // @ 0x825C8A50
        if (!candidate->m_hitsNet)
            return false;
        candidate->m_score += 2.0f;
    }
    if (candidate->m_peakHeight > 1.8f)
        candidate->m_score -= 50.0f;
    return true;
}

/** pongShot::RateFault @ 0x82285D58 | size: 0x140 */
bool pongShot::RateFault(pongShotCandidate* candidate) const {
    const float peak = candidate->m_peakHeight;
    const float net  = candidate->m_netHeight;
    candidate->m_score = 0.0f;
    if (!candidate->m_isGood) {
        candidate->m_score = 1.0f;
        if (candidate->m_hitsNet && net < 0.89f && net >= 0.8f && peak >= 0.99f && peak < 2.5f) {
            candidate->m_score = 3.0f;      // @ 0x825C2EA0
            if (peak < 1.75f)               // @ 0x825C9D60
                candidate->m_score = 3.5f;  // @ 0x825C75B0
            if (candidate->IsNearMiss())
                candidate->m_score += 2.0f;
        } else if (candidate->m_hitsNet) {
            candidate->m_score = net + 2.0f;
        }
    }
    return !(peak > 2.5f);
}

/** pongShot::InsertServe @ 0x82285E98 | size: 0x11C */
void pongShot::InsertServe(pongShotCandidate* candidate, int32_t count, pongServeSearch* search) const {
    InsertByScore(candidate, count, search->m_sorted[0]);
}

/** pongShot::InsertFault @ 0x82285FB8 | size: 0x11C */
void pongShot::InsertFault(pongShotCandidate* candidate, int32_t count, pongServeSearch* search) const {
    InsertByScore(candidate, count, search->m_sorted[1]);
}

/**
 * pongShot::SweepServes @ 0x822856F0 | size: 0x1DC
 *
 * Fills the first half of the search and returns how many serves are good and
 * low. `followsTarget` aims at the target that each candidate got before.
 */
int32_t pongShot::SweepServes(const vec3* ball, const vec3* target, const vec3* spin, pongServeSearch* search,
                              bool isForFault, bool followsTarget) const {
    int32_t goodCount = 0;
    int32_t count = 0;
    for (float pitch = search->m_from; pitch < search->m_to && count < kMaxCandidates; pitch += search->m_step) {
        pongShotCandidate* const candidate = &search->m_candidates[0][count];
        g_postHitVelocityCalls = 0;
        ComputePostHitVelocity(ball, followsTarget ? &candidate->m_target : target, kServeSpeed, spin, true,
                               &candidate->m_velocity, false, false, pitch, candidate);
        if (isForFault) {
            RateServe(candidate);
        } else {
            const float netTop = BaseOfNetTop();
            candidate->m_score = netTop / candidate->m_peakHeight;
            if (candidate->m_peakHeight > 1.25f)
                candidate->m_score -= 2.5f;
            if (!candidate->m_isGood) {
                candidate->m_score = candidate->m_netHeight / netTop + (candidate->m_score - 5.0f);
                if (candidate->m_hitsNet)
                    candidate->m_score += 2.0f;
            }
        }
        candidate->m_pitch = pitch;
        InsertServe(candidate, count, search);
        if (candidate->m_isGood && candidate->m_peakHeight <= 1.25f)
            ++goodCount;
        ++count;
    }
    search->m_count = count;
    return goodCount;
}

/**
 * pongShot::SweepFaults @ 0x822858D0 | size: 0x19C
 *
 * Fills the second half of the search with serves that aim 1.5 further than
 * `target`, which is moved. Returns how many of them are low enough.
 */
int32_t pongShot::SweepFaults(const vec3* ball, vec3* target, const vec3* spin, pongServeSearch* search,
                              bool /*unused*/) const {
    const vec3  way   = { target->x - ball->x, target->y - ball->y, target->z - ball->z, target->w - ball->w };
    const float scale = InverseLength(way);
    target->x    += way.x * scale * 1.5f;  // @ 0x825C9C8C
    target->y    += way.y * scale * 1.5f;
    target->z    += way.z * scale * 1.5f;
    target->w += way.w * scale * 1.5f;

    int32_t lowCount = 0;
    int32_t count = 0;
    for (float pitch = search->m_from; pitch < search->m_to && count < kMaxCandidates; pitch += search->m_step) {
        pongShotCandidate* const candidate = &search->m_candidates[1][count];
        g_postHitVelocityCalls = 0;
        ComputePostHitVelocity(ball, target, kServeSpeed, spin, true, &candidate->m_velocity, true, false, pitch,
                               candidate);
        candidate->m_pitch = pitch;
        const bool isLow = RateFault(candidate);
        if (count == 0)
            search->m_sorted[1][0] = candidate;
        else
            InsertFault(candidate, count, search);
        if (isLow)
            ++lowCount;
        ++count;
    }
    search->m_count = count;
    return lowCount;
}

/**
 * pongShot::FindServe @ 0x822847B8 | size: 0x9B4
 *
 * Velocity for a serve from the given contact point. A good value of the meter
 * takes one of the good serves; a bad one takes a serve that goes too short or
 * just touches the net. Returns whether there is any good serve from here.
 */
bool pongShot::FindServe(const vec3* ball, const vec3* target, const vec3* spin, vec3* outVelocity, float meter,
                         float spinFraction) {
    alignas(16) pongServeSearch serves;
    alignas(16) pongServeSearch shortServes;
    serves.m_from = -1.0471976f;
    serves.m_to   = 1.0471976f;
    serves.m_step = 0.06756014f;
    shortServes.m_from = -0.34906584f;
    shortServes.m_to   = 0.5235988f;
    shortServes.m_step = 0.028149473f;
    Vector_ClampLength(&m_hit.m_spinAxis, 0.1f, 1.0f);

    const float halfX = TableDims()->m_extentX * 0.5f;
    alignas(16) vec3 aim = *target;
    aim.y = BallRestHeight();
    alignas(16) vec3 shortAim = aim;
    vec3 reached = aim;

    float value = std::fabs(meter);
    if (value < 10.0f)  // @ 0x825C8A50
        value = 0.0f;
    float depth = ClampToRange(value * 0.03125f, 0.0f, 1.0f) * 0.475f + 0.025f;  // @ 0x825C493C, 0x825C8144
    if (value >= 27.5f && value < 37.0f)
        depth = 0.475f;
    if (ball->z > 0.0f)
        shortAim.z = -depth;
    else if (ball->z < 0.0f)
        shortAim.z = depth;
    shortAim.x = shortAim.x >= 0.0f ? ClampToRange(shortAim.x, 0.0f, halfX * 0.5f)
                                    : ClampToRange(shortAim.x, halfX * -0.5f, 0.0f);

    int32_t goodCount = SweepServes(ball, &aim, spin, &serves, false, false);
    SweepServes(ball, &shortAim, spin, &shortServes, true, false);
    for (int32_t i = 0; i < 2 && !serves.m_sorted[0][0]->m_isGood; ++i) {
        reached   = serves.m_sorted[0][0]->m_target;
        goodCount = SweepServes(ball, &aim, spin, &serves, false, true);
    }
    const vec3  miss     = { reached.x - aim.x, reached.y - aim.y, reached.z - aim.z, 0.0f };
    const float distance = Length(miss);
    const bool  isFound  = serves.m_sorted[0][0]->m_isGood != 0;

    serves.m_step = (serves.m_to - serves.m_from) * kPerStep - 1e-6f;
    alignas(16) vec3 faultAim = serves.m_sorted[0][0]->m_target;
    const int32_t faultCount = SweepFaults(ball, &faultAim, spin, &serves, false);

    if (std::fabs(ball->x) > halfX * 2.5f && std::fabs(m_hit.m_spinAxis.y) > 0.0f)
        Vector_ClampLength(&m_hit.m_spinAxis, 0.1f, 0.12f);

    value = std::fabs(value);
    const bool isNearMeter = value >= 70.0f && value <= 100.0f;
    const pongShotCandidate* chosen;
    bool isNearMiss = false;
    if (std::fabs(ball->z) < 2.25f && std::fabs(ball->x) < halfX * 1.75f && spinFraction >= 0.0f) {  // @ 0x825C9D60
        if (isNearMeter) {
            chosen = serves.m_sorted[0][0];
        } else if (value >= 37.0f && value < 70.0f && goodCount > 0) {
            chosen = PickServe(serves, value - 37.0f, 0.030303031f, goodCount);
        } else {
            chosen = shortServes.m_sorted[0][0];
            m_hit.m_fixedTarget = shortAim;
            m_hit.UpdateWorldTarget(0);
            m_hit.m_swingType = 2;
        }
        if (distance > 1.0f || !isFound) {
            for (int32_t i = 0; i < 2 * 32 && !isNearMiss; ++i) {
                chosen     = serves.m_sorted[i / 32][i % 32];
                isNearMiss = chosen->m_hitsNet && chosen->IsNearMiss();
            }
        }
    } else {
        if (isNearMeter && goodCount > 0)
            chosen = serves.m_sorted[0][0];
        else if (value > 25.0f && value < 70.0f && goodCount > 0)  // @ 0x825C9D64
            chosen = PickServe(serves, value - 25.0f, 0.022222223f, goodCount);
        else
            chosen = serves.m_sorted[1][0];
        if (distance > 1.0f || !isFound) {
            for (int32_t i = 0; i < 32 && !isNearMiss; ++i) {
                chosen     = serves.m_sorted[0][i];
                isNearMiss = chosen->m_hitsNet && chosen->IsNearMiss();
            }
            if (!isNearMiss) {
                chosen = serves.m_sorted[1][0];
                if (chosen == nullptr)
                    chosen = &serves.m_candidates[1][0];
            }
        }
    }

    if (!isFound)
        rage_DebugLog("Could not find a successful serve for %d iterations\n", 2);
    if (faultCount == 0)
        rage_DebugLog("Num valid bad serves was zero for %d iterations\n", 2);
    if (!isNearMiss)
        rage_DebugLog("Could not find a bad serve for %d iterations\n", 2);

    m_hit.m_pitch = chosen->m_pitch;
    outVelocity->x = chosen->m_velocity.x;
    outVelocity->y = chosen->m_velocity.y;
    outVelocity->z = chosen->m_velocity.z;
    if (isFound) {
        m_isServeReady  = 1;
        m_isServeWanted = 0;
        m_hit.m_postHitSpeed = ClampToRange(Length(*outVelocity), 0.0f, 50.0f);
    }
    return isFound;
}
