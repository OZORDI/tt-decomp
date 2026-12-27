/**
 * flick_detector.cpp — finds flicks in the movement of a controller
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game, see flick_detector.hpp.
 *
 * A flick turns the controller and pushes it, so both count. Up and right are those of the player, however the controller is
 * held: the turning rate carries them along through a flick, and gravity corrects them while the hand is calm. So tilting the
 * controller slowly is no push, and one that stands on its side still has a right.
 *
 * A flick counts while it still gets faster, long before its peak. That is early enough to take a backswing for it; when a much
 * faster movement in another direction follows at once, that one is meant and takes its place.
 */
#include "platform/platform.h"

#if TT_PLATFORM_APPLE

#include "platform/apple/flick_detector.hpp"

#include <algorithm>
#include <cmath>

namespace motion {

namespace {

// Together 1 is a flick. A flick of the wrist turns by 30 to 50 degrees and peaks at 5 to 12 radians per second, a swing of the
// arm at 15 to 28. Drawing the wrist back before it stays below 4 most of the time, and so does moving in the seat.
constexpr float kFlickRotation = 4.2f;        // radians per second
constexpr float kFlickAcceleration = 2.2f;    // g
constexpr float kQuiet = 0.5f;                // the hand has come to rest
constexpr float kAhead = 0.015f;              // seconds. A movement that gets faster counts as it will be then
constexpr float kLeastStrength = 0.6f;        // it has to have by itself

constexpr float kShortestStep = 0.004f;       // two readings that were held up together arrive at once
constexpr float kRecentTime = 0.02f;          // seconds, over which the direction is chosen
constexpr float kLongestStep = 0.25f;         // after a longer one everything starts anew

// The directions
constexpr float kCalmRotation = 1.5f;         // radians per second
constexpr float kCalmAcceleration = 0.2f;     // g, apart from gravity
constexpr float kCalmTime = 0.3f;             // seconds, in which gravity corrects them
constexpr float kMovingTime = 4.0f;
constexpr float kRightTime = 0.15f;           // in which the player's right follows the controller's
constexpr float kLeastLevel = 0.35f;          // part of an axis that is level, to take a direction from it

// A backswing
constexpr float kBackswingTime = 0.5f;        // seconds from its start, in which the real flick follows
constexpr float kMuchFaster = 1.3f;           // than the backswing
constexpr float kRealStrength = 1.6f;

// The game takes a stick that is let go within three pictures of the console for a soft shot.
constexpr float kShortestHold = 0.2f;
constexpr float kLongestHold = 0.7f;
constexpr float kSmallTurn = 0.12f;           // radians. Pushed rather than turned: nothing shows when it comes back
constexpr float kReturned = 0.5f;             // of the largest angle
constexpr float kQuietTime = 0.025f;
constexpr float kLongestReturn = 0.35f;

float Dot(const float* a, const float* b) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

float GetLength(const float* v) {
    return std::sqrt(Dot(v, v));
}

/** Only for one that has a length. */
void Normalize(float* v) {
    const float length = GetLength(v);
    for (int i = 0; i < 3; ++i) {
        v[i] /= length;
    }
}

/** A direction of the room, as the controller sees it after it has turned by the angles. */
void TurnBack(float* v, const float* angles) {
    const float angle = GetLength(angles);
    if (angle < 1e-5f) {
        return;
    }
    const float axis[3] = {-angles[0] / angle, -angles[1] / angle, -angles[2] / angle};
    const float cross[3] = {axis[1] * v[2] - axis[2] * v[1], axis[2] * v[0] - axis[0] * v[2], axis[0] * v[1] - axis[1] * v[0]};
    const float along = Dot(axis, v) * (1.0f - std::cos(angle));
    for (int i = 0; i < 3; ++i) {
        v[i] = v[i] * std::cos(angle) + cross[i] * std::sin(angle) + axis[i] * along;
    }
}

/** Part of the way to target, so that it takes about so much time. */
void Approach(float* v, const float* target, float seconds, float time) {
    const float part = seconds / (time + seconds);
    float result[3];
    for (int i = 0; i < 3; ++i) {
        result[i] = v[i] + (target[i] - v[i]) * part;
    }
    if (GetLength(result) > 0.1f) {    // not when they are opposite
        Normalize(result);
        std::copy(result, result + 3, v);
    }
}

/** What the player calls right when the controller is held like this. */
void FindRight(const float* up, float* right) {
    right[0] = up[2];    // level and at right angles to y, which points away from the player
    right[1] = 0.0f;
    right[2] = -up[0];
    if (GetLength(right) < kLeastLevel) {    // y points up or down: x without its part along up
        right[0] = 1.0f - up[0] * up[0];
        right[1] = -up[0] * up[1];
        right[2] = -up[0] * up[2];
    }
    Normalize(right);
}

}  // namespace

/** Keeps up and right in place while the controller turns. */
void FlickDetector::Follow(const Sample& sample, float seconds) {
    const float acceleration = GetLength(sample.m_acceleration);
    float measuredUp[3] = {0.0f, 0.0f, 1.0f};    // no acceleration: held flat
    if (acceleration > 0.2f) {
        for (int i = 0; i < 3; ++i) {
            measuredUp[i] = -sample.m_acceleration[i] / acceleration;
        }
    }
    float right[3];
    if (!m_isStarted) {
        m_isStarted = true;
        std::copy(measuredUp, measuredUp + 3, m_up);
        FindRight(m_up, m_right);
    } else {
        float angles[3];
        for (int i = 0; i < 3; ++i) {
            angles[i] = (m_lastRotation[i] + sample.m_rotation[i]) * 0.5f * seconds;
        }
        TurnBack(m_up, angles);
        TurnBack(m_right, angles);
        const bool isSlow = GetLength(sample.m_rotation) < kCalmRotation;
        const bool isCalm = isSlow && std::fabs(acceleration - 1.0f) < kCalmAcceleration;
        Approach(m_up, measuredUp, seconds, isCalm ? kCalmTime : kMovingTime);
        if (isSlow) {
            FindRight(m_up, right);
            Approach(m_right, right, seconds, kRightTime);
        }
    }
    std::copy(sample.m_rotation, sample.m_rotation + 3, m_lastRotation);
}

void FlickDetector::Begin(Movement movement, float strength) {
    const bool isSideways = std::fabs(movement.m_right) > std::fabs(movement.m_up);
    m_stick.m_x = isSideways ? (movement.m_right > 0.0f ? 1 : -1) : 0;
    m_stick.m_y = isSideways ? 0 : (movement.m_up > 0.0f ? 1 : -1);
    m_state = kHeld;
    m_time = m_flickTime = 0.0f;
    m_angle = m_largestAngle = 0.0f;
    m_direction = m_stick;
    m_largestStrength = strength;
}

/** The last flick was only the backswing of this one. A hand that just comes back is not faster than it was before. */
bool FlickDetector::IsBackswing(Movement movement, float strength) const {
    const float along = movement.m_right * static_cast<float>(m_direction.m_x) + movement.m_up * static_cast<float>(m_direction.m_y);
    return m_flickTime < kBackswingTime && strength > std::max(kRealStrength, m_largestStrength * kMuchFaster) && along < strength * 0.5f;
}

Stick FlickDetector::Update(const Sample& sample, float seconds) {
    if (!(seconds > 0.0f)) {
        return m_stick;
    }
    if (seconds > kLongestStep) {
        Reset();
    }
    Follow(sample, seconds);

    // The sensor shows gravity minus the acceleration of the hand.
    const float push[3] = {-m_up[0] - sample.m_acceleration[0], -m_up[1] - sample.m_acceleration[1],
                           -m_up[2] - sample.m_acceleration[2]};
    const Movement turn = {-Dot(sample.m_rotation, m_up), Dot(sample.m_rotation, m_right)};    // up: the front edge
    const Movement movement = {turn.m_right / kFlickRotation + Dot(push, m_right) / kFlickAcceleration,
                               turn.m_up / kFlickRotation + Dot(push, m_up) / kFlickAcceleration};
    const float keep = std::exp(-seconds / kRecentTime);
    m_recent.m_right = m_recent.m_right * keep + movement.m_right * (1.0f - keep);
    m_recent.m_up = m_recent.m_up * keep + movement.m_up * (1.0f - keep);
    const float strength = std::hypot(movement.m_right, movement.m_up);
    const float ahead = strength + std::max(strength - m_lastStrength, 0.0f) * kAhead / std::max(seconds, kShortestStep);
    m_lastStrength = strength;
    m_time += seconds;
    m_flickTime += seconds;
    if (m_state != kWaiting && IsBackswing(movement, strength)) {
        Begin(movement, strength);
        return m_stick;
    }

    switch (m_state) {
    case kWaiting:
        if (strength >= kLeastStrength && ahead >= 1.0f && std::hypot(m_recent.m_right, m_recent.m_up) >= 0.3f) {
            Begin(m_recent, strength);
        }
        break;
    case kHeld: {
        const float along = turn.m_right * static_cast<float>(m_stick.m_x) + turn.m_up * static_cast<float>(m_stick.m_y);
        m_largestStrength = std::max(m_largestStrength, strength);
        m_angle += along * seconds;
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
            m_recent = {};
        }
        break;
    }
    return m_stick;
}

}  // namespace motion

#endif  // TT_PLATFORM_APPLE
