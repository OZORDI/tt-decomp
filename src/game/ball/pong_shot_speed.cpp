/**
 * pong_shot_speed.cpp — Speed, elasticity and spin power of a shot
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "game/player/pong_player_internal.hpp"
#include "game/player/player_char_data.hpp"
#include "game/camera/pong_camera.hpp"
#include "game/ball/pong_ball.hpp"
#include "rage/math/dot_product.hpp"
#include "rage/math/rounded_product.hpp"

#include <cmath>

using namespace pongGuest;

namespace {

/** Speeds of serves by the kind of swing. */
float ServeSpeed(int32_t swingType) {
    switch (swingType) {
    case pongBallHitData::SWING_ITZ_PARTIAL:
    case pongBallHitData::SWING_ITZ_FULL: return 3.5f;   // @ 0x825C75B0
    case pongBallHitData::SWING_ITZ_MAX:  return 3.2f;   // @ 0x825C75D0
    default: return 3.3f;   // @ 0x825C7560
    }
}
float FastServeSpeed(int32_t swingType) {
    switch (swingType) {
    case pongBallHitData::SWING_ITZ_PARTIAL:
    case pongBallHitData::SWING_ITZ_FULL:
    case pongBallHitData::SWING_ITZ_MAX: return 8.0f;
    default:                              return 8.3f;  // @ 0x825C7564
    }
}

/** Speeds of other shots: special ones and focus shots, focus shots at the limit, the rest. */
float ByKind(int32_t swingType, float specialOrFocus, float full, float other) {
    switch (swingType) {
    case pongBallHitData::SWING_SPECIAL:
    case pongBallHitData::SWING_ITZ_PARTIAL:
    case pongBallHitData::SWING_ITZ_FULL: return specialOrFocus;
    case pongBallHitData::SWING_ITZ_MAX:  return full;
    default: return other;
    }
}

float Mix(float from, float to, float amount) {
    return __builtin_fmaf(to - from, amount, from);
}

const gdPlyrAttr& CharacterStats(int32_t slot) {
    return *GetPlayerCharData(slot).m_pAttributes;
}

}  // namespace

/**
 * pongBallHit::LimitSpeed @ 0x82283458 | size: 0x270
 *
 * Works out how far the ball flies to the end of the table when it passes
 * over the target, and keeps the shot from getting there in less than
 * m_fastestBallTravelTime of the match slots. A shot that is too fast loses its force.
 */
void pongBallHit::LimitSpeed(float* speed, float* force) {
    pongBallHitData* const shot = &m_hit;
    const vec3 target = shot->m_worldTargetPos;
    const vec3 ball = shot->m_ballPos;
    const vec3 way = { target.x - ball.x, target.y - ball.y, target.z - ball.z, 0.0f };
    const vec3 direction = NormalizeOrZero(way);

    const float halfLength = TableDims()->m_extentZ * 0.5f;
    const float remaining = ClampToRange(halfLength - target.z, 0.0f, halfLength);
    const float cosine = target.z < 0.0f ? -direction.z : direction.z;
    const float angle = static_cast<float>(std::acos(static_cast<double>(cosine)));
    const float extra = static_cast<float>(std::tan(angle)) * remaining;

    const vec3 toEnd = { target.x + direction.x * extra - ball.x, target.y + direction.y * extra - ball.y,
                         target.z + direction.z * extra - ball.z, 0.0f };
    const float distance = rage::RefinedLength(rage::DotProduct3(toEnd, toEnd));

    const gdGameData* const slots = MatchSlots();
    const float shortestTime = slots->m_fastestBallTravelTime;
    float factor = (slots->m_gamePaceFactor - 1.0f) * std::fabs(*force) + 1.0f;
    if (g_pGameData->GetGamePaceBias() + *force < 0.0f)
        factor = factor > 0.0f ? 1.0f / factor : 1.0f;
    shot->m_pacedSpeed = factor * *speed;

    const float time = 1.0f / (shot->m_pacedSpeed > *speed ? shot->m_pacedSpeed : *speed) * distance;
    if (time < shortestTime) {
        *force = 0.0f;
        shot->m_postHitSpeed = distance / shortestTime;
    }
}

/**
 * pongBallHit::UpdateSpeed @ 0x822836C8 | size: 0x848
 *
 * Works out the speed after the hit from the kind of swing, the spin about X
 * and the way to the target: a slowest and a fastest speed, between which the
 * force of the hit chooses. For a serve the distance chooses.
 * `meter` and `level` are for UpdateElasticity.
 */
void pongBallHit::UpdateSpeed(float meter, int32_t level) {
    pongBallHitData* const shot = &m_hit;
    alignas(16) const vec3 target = shot->GetTargetPosition(0);
    const vec3& ball = shot->m_ballPos;
    const float spin = shot->m_spinAxis.x;
    float slowest, fastest, amount;

    if (shot->m_flags & pongBallHitData::kFlagServe) {
        const vec3 way = { ball.x - target.x, ball.y - target.y, ball.z - target.z, 0.0f };
        const float squared = rage::DotProduct3(way, way);
        const float distance = ClampToRange(squared * 0.05f * (squared * 0.05f), 0.0f, 1.0f);
        const float height = __builtin_fmaf(ClampToRange(ball.y - 1.0f, 0.0f, 1.0f), 0.100000024f, 0.9f);

        const int32_t type = shot->m_swingType;
        const bool isFixed = shot->m_isServeMeterLeft != 0;
        float slow, fast;
        if (isFixed) {
            slow = 7.7f;    // @ 0x825C757C
            fast = 9.0f;    // @ 0x825C7578
        } else {
            slow = __builtin_fmaf(ServeSpeed(type), 0.1f, ServeSpeed(type));
            fast = __builtin_fmaf(ServeSpeed(type), -0.5f, FastServeSpeed(type));
        }
        const float scale = __builtin_fmaf(shot->m_hitForce, 0.200000048f, 1.0f) * height;
        slow = rage::RoundedProduct(scale, slow);
        fast = rage::RoundedProduct(scale, fast);

        if (spin > 0.0f) {
            const float spinAmount = std::fabs(spin > 0.0f ? spin : 0.0f);
            if (isFixed) {
                slowest = Mix(7.0f, slow, spinAmount);
                fastest = Mix(7.5f, fast, spinAmount);
            } else {
                const float limit = FastServeSpeed(type);
                slowest = Mix(ServeSpeed(type), slow, spinAmount);
                fastest = Mix(__builtin_fmaf(limit, -0.25f, limit), fast, spinAmount);
            }
        } else {
            const float spinAmount = std::fabs(spin < 0.0f ? -spin : 0.0f);
            if (isFixed) {
                slowest = Mix(slow, 6.0f, spinAmount);
                fastest = Mix(fast, 10.0f, spinAmount);
            } else {
                const float limit = FastServeSpeed(type);
                slowest = Mix(slow, __builtin_fmaf(limit, -0.4f, limit), spinAmount);
                fastest = Mix(fast, limit, spinAmount);
            }
        }
        amount = __builtin_fmaf(distance, 0.9f, 0.1f);
    } else {
        const vec3& aim = shot->m_worldTargetPos;
        const vec3 way = { ball.x - aim.x, ball.y - aim.y, ball.z - aim.z, 0.0f };
        const float squared = rage::DotProduct3(way, way);
        const int32_t type = shot->m_swingType;
        if (type == pongBallHitData::SWING_SOFT) {
            const float distance = ClampToRange(squared * 0.1f * (squared * 0.1f), 0.0f, 1.0f);
            const float scale = __builtin_fmaf(distance, 0.475000024f, 0.524999976f);
            slowest = rage::RoundedProduct(scale, 5.5f);    // @ 0x825C758C
            fastest = rage::RoundedProduct(scale, 7.5f);    // @ 0x825C75E8
            MatchSlots()->m_gamePace[0] = 0.0f;
            MatchSlots()->m_gamePace[1] = 0.0f;
        } else if (type == pongBallHitData::SWING_SLAM) {
            slowest = 16.0f;           // @ 0x825C75A0
            fastest = 19.0f;           // @ 0x825C75A4
        } else if (type == pongBallHitData::SWING_ITZ_SLAM) {
            slowest = 19.0f;
            fastest = 22.0f;           // @ 0x825C75AC
        } else if (spin > 0.0f) {
            const float scale = ClampToRange(squared * 0.0625f * (squared * 0.0625f), 0.6f, 1.0f);
            const float slow = rage::RoundedProduct(ByKind(type, 7.8f, 5.7f, 7.7f), scale);
            fastest = ByKind(type, 8.5f, 8.7f, 9.0f) * scale;
            const float withSpin = rage::RoundedProduct(ByKind(type, 8.0f, 6.5f, 8.0f), scale);
            slowest = Mix(slow, withSpin,
                          std::fabs(ClampToRange(std::fabs(shot->m_spinAxis.y) + spin, 0.0f, 1.0f)));
        } else {
            const float farness = squared * 0.0666666701f * (squared * 0.0666666701f);
            const float backspin = std::fabs(spin < 0.0f ? -spin : 0.0f);
            const float surface = TableDims()->m_surfaceY;
            float below = surface - ball.y;
            if (below < 0.0f)
                below = 0.0f;
            const float lowness = ClampToRange(surface * below * 2.0f, 0.0f, 1.0f);
            const float scale = __builtin_fmaf(std::fabs(shot->m_spinAxis.y), -0.120000005f, 1.0f)
                              * __builtin_fmaf(lowness, -0.25f, 1.0f) * __builtin_fmaf(farness, 0.25f, 0.75f);
            const float slowWithSpin = rage::RoundedProduct(ByKind(type, 13.0f, 9.5f, 10.0f), scale);
            const float fastWithSpin = rage::RoundedProduct(ByKind(type, 15.0f, 15.0f, 11.0f), scale);
            const float slow = rage::RoundedProduct(ByKind(type, 8.0f, 6.5f, 8.0f), scale);
            const float fast = rage::RoundedProduct(shot->GetFastestSpeed(), scale);
            slowest = Mix(slow, slowWithSpin, backspin);
            fastest = Mix(fast, fastWithSpin, backspin);
        }
        amount = shot->m_hitForce * shot->m_hitForce;
    }

    shot->m_postHitSpeed = Mix(slowest, fastest, amount);
    UpdateElasticity(meter, level);
}

/** pongBallHit::UpdateElasticity @ 0x82283F10 | size: 0xFC */
void pongBallHit::UpdateElasticity(float meter, int32_t level) {
    pongBallHitData* const shot = &m_hit;
    if (shot->m_kickPitchOffset > 5) {
        shot->m_elasticity = 0.95f;
    } else if (shot->m_swingType == pongBallHitData::SWING_SOFT) {
        const float amount = ClampToRange(__builtin_fmaf(static_cast<float>(level), 0.3333f, meter), 0.0f, 1.0f);
        shot->m_elasticity = __builtin_fmaf(amount, -0.100000024f, 0.875f);
    } else if (shot->m_swingType == pongBallHitData::SWING_SLAM ||
               shot->m_swingType == pongBallHitData::SWING_ITZ_SLAM) {
        shot->m_elasticity = 0.85f;
    } else {
        shot->m_elasticity = shot->m_flags & pongBallHitData::kFlagServe ? 1.0f : 0.9f;
    }
}

/**
 * pongBallHit_GetSpinOctant @ 0x821D61A8 | size: 0x100
 *
 * Direction of a spin as seen along the way of the ball: 0 for +X, 1 to 7
 * going round over -Y, 8 for no spin.
 */
int32_t pongBallHit_GetSpinOctant(const vec3* spin, const vec3* velocity) {
    const float way = velocity->z > 0.0f ? 1.0f : -1.0f;
    const float x = spin->x * way;
    const float y = static_cast<int32_t>(g_pActiveCamera->m_isCameraPosZ) == (way < 0.0f) ? spin->y * -1.0f : spin->y;
    if (x > 0.0f)
        return y < 0.0f ? 1 : y > 0.0f ? 7 : 0;
    if (x < 0.0f)
        return y < 0.0f ? 3 : y > 0.0f ? 5 : 4;
    return y < 0.0f ? 2 : y > 0.0f ? 6 : 8;
}

/**
 * pongBallHit_GetSpinPower @ 0x82282508 | size: 0x250
 *
 * What the player of the current input slot can do with a spin of that
 * direction; between two directions it is the mean of both. 0 without spin.
 */
float pongBallHit_GetSpinPower(const vec3* spin, const vec3* velocity) {
    const int32_t slot = g_currentInputSlot;
    switch (pongBallHit_GetSpinOctant(spin, velocity)) {
    case 0: return CharacterStats(slot).m_topSpin;
    case 1: {
        const float up = CharacterStats(slot).m_topSpin;
        return (CharacterStats(slot).m_sidespin + up) * 0.5f;
    }
    case 2: return CharacterStats(slot).m_sidespin;
    case 3: {
        const float down = CharacterStats(slot).m_backSpin;
        return (CharacterStats(slot).m_sidespin + down) * 0.5f;
    }
    case 4: return CharacterStats(slot).m_backSpin;
    case 5: {
        const float down = CharacterStats(slot).m_backSpin;
        return (CharacterStats(slot).m_sidespin + down) * 0.5f;
    }
    case 6: return CharacterStats(slot).m_sidespin;
    case 7: {
        const float up = CharacterStats(slot).m_topSpin;
        return (CharacterStats(slot).m_sidespin + up) * 0.5f;
    }
    default: return 0.0f;
    }
}
