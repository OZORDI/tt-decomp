/**
 * locomotion_controller.cpp - picks locomotion states and keeps a creature in bounds
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Angles are movement directions on the floor: 0 is towards +X and PI/2
 * towards +Z.
 */

#include "locomotion_controller.hpp"

#include "creature_slots.hpp"
#include "pong_creature_inst.hpp"
#include "rage/animation/anim_math.hpp"

#include <cfloat>
#include <cmath>

/** Two corners of a player's half of the court. */
extern "C" void gdGameData_GetPlayerArea(void* slots, int playerIndex, void* lower, void* upper);  // @ 0x821C9CD0 (was pongPlayer_9CD0_g)

namespace {

constexpr float kPi = 3.1415927410125732f;            // @ 0x82079B30
constexpr float kTwoPi = 6.2831854820251465f;         // @ 0x8202C02C
constexpr float kHalfPi = 1.5707963705062866f;        // @ 0x8202CFF0
constexpr float kQuarterPi = 0.7853981852531433f;     // @ 0x82079EF8
constexpr float kThreeQuarterPi = 2.356194496154785f;  // @ 0x82079EF4
constexpr float kAlmostHalfPi = 1.5707789659500122f;  // @ 0x82079F08

/** Limits value to [low, high]; the upper limit wins. */
float Clamp(float value, float low, float high) {
    const float raised = value - low >= 0.0f ? value : low;
    return raised - high >= 0.0f ? high : raised;
}

/** 0 at or below near, 1 at far. */
float EdgeBlend(float distance, float nearDistance, float farDistance) {
    const float t = (distance - nearDistance) / (farDistance - nearDistance);
    return -t >= 0.0f ? 0.0f : t;
}

const CreatureSlots& Slots() {
    return *(const CreatureSlots*)g_pGameData;
}

}  // namespace

// ---------------------------------------------------------------------------
// LocomotionController
// ---------------------------------------------------------------------------

/** LocomotionController::vfn_10 @ 0x820DF5C8 | size: 0x50. True unless the source matrix has moved along +X. */
bool LocomotionController::vfn_10() {
    alignas(16) float matrix[16];
    m_matrixSource->GetMatrix(matrix);
    return !(matrix[12] > 0.0f);
}

/** LocomotionController::GetBounds @ 0x820DF618 | size: 0x20. No bounds by default. */
bool LocomotionController::GetBounds(float* lower, float* upper) {
    for (int i = 0; i < 4; i++) {
        upper[i] = 0.0f;  // the original copies the zero vector @ 0x82606740
        lower[i] = upper[i];
    }
    return false;
}

/**
 * LocomotionController::GetDistanceToEdge @ 0x820E6C48 | size: 0x18C
 *
 * Distance the creature can move at this angle before it leaves the bounds,
 * or FLT_MAX without bounds.
 */
float LocomotionController::GetDistanceToEdge(float angle) {
    alignas(16) float lower[4];
    alignas(16) float upper[4];
    if (!GetBounds(lower, upper)) {
        return FLT_MAX;
    }

    const rage::cmVec4 position = GetPosition();
    const float x = Clamp(position.x, lower[0], upper[0]);
    const float z = Clamp(position.z, lower[2], upper[2]);

    const float size = std::fabs(angle);
    float distance = FLT_MAX;

    const float fromXAxis = size < kHalfPi ? size : kPi - size;
    if (fromXAxis < kAlmostHalfPi) {
        const float gap = size > kHalfPi ? x - lower[0] : upper[0] - x;
        const float reach = gap / (float)std::cos((double)fromXAxis);
        distance = reach - FLT_MAX >= 0.0f ? FLT_MAX : reach;
    }

    const float fromZAxis = std::fabs(size - kHalfPi);
    if (fromZAxis < kAlmostHalfPi) {
        const float gap = angle < 0.0f ? z - lower[2] : upper[2] - z;
        const float reach = gap / (float)std::cos((double)fromZAxis);
        distance = reach - distance >= 0.0f ? distance : reach;
    }
    return distance;
}

/** LocomotionController::SteerAlongEdge @ 0x820E6E90 | size: 0x340 */
float LocomotionController::SteerAlongEdge(float angle) {
    alignas(16) float lower[4];
    alignas(16) float upper[4];
    if (!GetBounds(lower, upper)) {
        return angle;
    }

    const rage::cmVec4 position = GetPosition();
    const float x = Clamp(position.x, lower[0], upper[0]);
    const float z = Clamp(position.z, lower[2], upper[2]);

    const LocomotionSpeedSettings& settings = m_speedSettings[m_speedIndex];
    const float nearDistance = settings.m_nearDistance;
    const float farDistance = settings.m_farDistance;

    const float size = std::fabs(angle);
    const bool movesAlongX = size <= kQuarterPi || size >= kThreeQuarterPi;

    if (!movesAlongX) {
        const float toLower = std::fabs(x - lower[0]);
        const float toUpper = std::fabs(x - upper[0]);
        const bool nearerLower = toLower < toUpper;
        const bool headsLower = vfn_14() ? size < kHalfPi : size > kHalfPi;
        if (headsLower != nearerLower) {
            return angle;
        }
        const float distance = toLower - toUpper >= 0.0f ? toUpper : toLower;
        if (distance >= farDistance) {
            return angle;
        }
        const float t = EdgeBlend(distance, nearDistance, farDistance);
        if (angle > 0.0f) {
            return (angle - kHalfPi) * t + kHalfPi;
        }
        return (angle + kHalfPi) * t - kHalfPi;
    }

    const float toLower = std::fabs(z - lower[2]);
    const float toUpper = std::fabs(z - upper[2]);
    const bool nearerLower = toLower < toUpper;
    const bool headsLower = vfn_14() ? angle > 0.0f : angle < 0.0f;
    if (headsLower != nearerLower) {
        return angle;
    }
    const float distance = toLower - toUpper >= 0.0f ? toUpper : toLower;
    if (distance >= farDistance) {
        return angle;
    }
    const float t = EdgeBlend(distance, nearDistance, farDistance);
    if (size <= kQuarterPi) {
        return t * angle;
    }
    const float turned = angle < 0.0f ? angle + kTwoPi : angle;
    return Angle_Wrap((turned - kPi) * t + kPi);
}

/** LocomotionController::LimitWeightNearEdge @ 0x820E6DD8 | size: 0xB4 */
float LocomotionController::LimitWeightNearEdge(float maxWeight, float angle) {
    const float distance = GetDistanceToEdge(SteerAlongEdge(angle));
    const LocomotionSpeedSettings& settings = m_speedSettings[m_speedIndex];

    if (distance < settings.m_nearDistance) {
        return 0.0f;
    }
    if (distance < settings.m_farDistance) {
        const float fraction =
            (distance - settings.m_nearDistance) / (settings.m_farDistance - settings.m_nearDistance);
        const float weight = fraction * 0.99f + 0.01f;
        return weight - maxWeight >= 0.0f ? maxWeight : weight;
    }
    return maxWeight;
}

// ---------------------------------------------------------------------------
// pongLocomotionController
// ---------------------------------------------------------------------------

/**
 * pongLocomotionController::GetDistanceToEdge @ 0x820D3F18 | size: 0x4C
 *
 * A creature on side 0 faces the other way, so its angle is turned round.
 */
float pongLocomotionController::GetDistanceToEdge(float angle) {
    if (Slots().m_courtSide[m_creature->m_playerIndex] == 0) {
        angle += angle > 0.0f ? -kPi : kPi;
    }
    return LocomotionController::GetDistanceToEdge(angle);
}

/** pongLocomotionController::GetBounds @ 0x820D3F68 | size: 0x3C */
bool pongLocomotionController::GetBounds(float* lower, float* upper) {
    gdGameData_GetPlayerArea(g_pGameData, m_creature->m_playerIndex, lower, upper);
    return true;
}

/** pongLocomotionController::GetPosition @ 0x820D3FA8 | size: 0x18 */
rage::cmVec4 pongLocomotionController::GetPosition() const {
    const float* const translation = &m_creature->m_instance->m_matrix[12];
    return {translation[0], translation[1], translation[2], translation[3]};
}

/** pongLocomotionController::vfn_14 @ 0x820D3EF0 | size: 0x28 */
bool pongLocomotionController::vfn_14() {
    return Slots().m_courtSide[m_creature->m_playerIndex] == 0;
}

// ---------------------------------------------------------------------------
// TransitionTimeTable
// ---------------------------------------------------------------------------

/**
 * TransitionTimeTable::Find @ 0x820DF220 | size: 0x6C
 *
 * Returns 0 when nothing is set, not even for (any, any). The purpose of the
 * number is inferred from its use with pairs of locomotion states.
 */
float TransitionTimeTable::Find(int row, int column) const {
    float time = m_rows[row].m_cells[column].m_time;
    while (time < 0.0f) {
        if (column == kAny && row == kAny) {
            return 0.0f;
        }
        if (column == kAny) {
            row = kAny;
        }
        column = kAny;
        time = m_rows[row].m_cells[kAny].m_time;
    }
    return time;
}
