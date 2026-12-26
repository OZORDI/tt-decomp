/**
 * flick_detector.cpp — finds flicks in the movement of a controller
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game, see flick_detector.hpp.
 *
 * A flick turns the controller and pushes it, so both count. Up and right are taken against gravity, so it does not matter how
 * far the controller is tilted towards the player. The first direction wins: what follows is the hand that stops and comes back.
 */
#include "platform/platform.h"

#if TT_PLATFORM_APPLE

#include "platform/apple/flick_detector.hpp"

#include <algorithm>
#include <cmath>

namespace motion {

namespace {

// Together 1 is a flick. Moving in the seat while playing stays below 2 radians per second and 0.3 g.
constexpr float kFlickRotation = 4.5f;        // radians per second
constexpr float kFlickAcceleration = 1.1f;    // g
constexpr float kQuiet = 0.45f;               // the hand has come to rest

constexpr float kRecentTime = 0.04f;          // seconds, over which the direction is chosen
constexpr float kGravityTime = 0.5f;
constexpr float kLongestStep = 0.1f;          // after a longer one everything starts anew

// The game takes a stick that is let go within three pictures of the console for a soft shot.
constexpr float kShortestHold = 0.2f;
constexpr float kLongestHold = 0.7f;
constexpr float kSmallTurn = 0.12f;           // radians. Pushed rather than turned: nothing shows when it comes back
constexpr float kReturned = 0.5f;             // of the largest angle
constexpr float kQuietTime = 0.05f;
constexpr float kLongestReturn = 0.6f;

float Dot(const float* a, const float* b) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

/** False: too short to have a direction. */
bool Normalize(float* v) {
    const float length = std::sqrt(Dot(v, v));
    if (!(length > 0.2f)) {
        return false;
    }
    for (int i = 0; i < 3; ++i) {
        v[i] /= length;
    }
    return true;
}

}  // namespace

Stick FlickDetector::Update(const Sample& sample, float seconds) {
    if (!(seconds > 0.0f)) {
        return m_stick;
    }
    if (seconds > kLongestStep) {
        Reset();
    }
    if (!m_hasGravity) {
        std::copy(sample.m_acceleration, sample.m_acceleration + 3, m_gravity);
        m_hasGravity = true;
    }

    float up[3] = {-m_gravity[0], -m_gravity[1], -m_gravity[2]};
    if (!Normalize(up)) {
        up[0] = up[1] = 0.0f;    // no acceleration: held flat
        up[2] = 1.0f;
    }
    float right[3] = {1.0f - up[0] * up[0], -up[0] * up[1], -up[0] * up[2]};    // x without its part along up
    if (!Normalize(right)) {
        return m_stick;    // stands on its side
    }

    // The sensor shows gravity minus the acceleration of the hand.
    float push[3];
    for (int i = 0; i < 3; ++i) {
        push[i] = m_gravity[i] - sample.m_acceleration[i];
    }
    const float follow = seconds / (kGravityTime + seconds);
    for (int i = 0; i < 3; ++i) {
        m_gravity[i] += (sample.m_acceleration[i] - m_gravity[i]) * follow;
    }

    const float turn[2] = {-Dot(sample.m_rotation, up), Dot(sample.m_rotation, right)};    // to the right, front edge up
    const float movement[2] = {turn[0] / kFlickRotation + Dot(push, right) / kFlickAcceleration,
                               turn[1] / kFlickRotation + Dot(push, up) / kFlickAcceleration};
    const float keep = std::exp(-seconds / kRecentTime);
    for (int i = 0; i < 2; ++i) {
        m_recent[i] = m_recent[i] * keep + movement[i] * (1.0f - keep);
    }
    const float strength = std::hypot(movement[0], movement[1]);
    m_time += seconds;

    switch (m_state) {
    case kWaiting: {
        if (strength < 1.0f || std::hypot(m_recent[0], m_recent[1]) < 0.3f) {
            break;
        }
        const bool isSideways = std::fabs(m_recent[0]) > std::fabs(m_recent[1]);
        m_stick.m_x = isSideways ? (m_recent[0] > 0.0f ? 1 : -1) : 0;
        m_stick.m_y = isSideways ? 0 : (m_recent[1] > 0.0f ? 1 : -1);
        m_state = kHeld;
        m_time = 0.0f;
        m_angle = m_largestAngle = 0.0f;
        break;
    }
    case kHeld: {
        m_angle += (turn[0] * static_cast<float>(m_stick.m_x) + turn[1] * static_cast<float>(m_stick.m_y)) * seconds;
        m_largestAngle = std::max(m_largestAngle, m_angle);
        const bool isBack = m_largestAngle < kSmallTurn || m_angle < m_largestAngle * kReturned;
        if ((m_time >= kShortestHold && isBack) || m_time >= kLongestHold) {
            m_stick = {};
            m_state = kReturning;
            m_time = m_quietTime = 0.0f;
        }
        break;
    }
    case kReturning:
        m_quietTime = strength < kQuiet ? m_quietTime + seconds : 0.0f;
        if (m_quietTime >= kQuietTime || m_time >= kLongestReturn) {
            m_state = kWaiting;
            m_recent[0] = m_recent[1] = 0.0f;
        }
        break;
    }
    return m_stick;
}

}  // namespace motion

#endif  // TT_PLATFORM_APPLE
