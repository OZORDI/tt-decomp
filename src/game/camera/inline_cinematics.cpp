/**
 * inline_cinematics.cpp — short scenes between two rallies
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "inline_cinematics.hpp"

#include <cmath>

/** cameraTimewarp::GetSpeed @ 0x82172AE8 | size: 0x78 */
float cameraTimewarp::GetSpeed(float time) const {
    if (time < 0.0f) {
        return 0.0f;
    }
    for (int i = 0; i < kStepCount; i++) {
        const float duration = m_durations[i];
        if (duration <= 0.0f) {
            continue;
        }
        if (time < duration) {
            const Step& step = m_steps[i];
            return std::fma(time / duration, step.m_endSpeed - step.m_startSpeed, step.m_startSpeed);
        }
        time -= duration;
    }
    return 0.0f;
}

/** cameraTimewarp::GetDistance @ 0x82172B60 | size: 0xA8 */
float cameraTimewarp::GetDistance(float time) const {
    if (time < 0.0f) {
        return 0.0f;
    }
    float distance = 0.0f;
    for (int i = 0; i < kStepCount; i++) {
        float duration = m_durations[i];
        if (duration <= 0.0f) {
            continue;
        }
        const float start = m_steps[i].m_startSpeed;
        float end = m_steps[i].m_endSpeed;
        if (time < duration) {
            end = std::fma(end - start, time / duration, start);
            duration = time;
        }
        // A rectangle and a triangle.
        const float low = start - end >= 0.0f ? end : start;
        const float high = start - end >= 0.0f ? start : end;
        distance = std::fma((high - low) * duration, 0.5f, distance);
        distance = std::fma(low, duration, distance);
        time -= duration;
        if (time <= 0.0f) {
            break;
        }
    }
    return distance;
}

/** cameraTimewarp::GetEndTime @ 0x82172C08 | size: 0x90 */
float cameraTimewarp::GetEndTime(int step) const {
    float time = 0.0f;
    for (int i = 0; i <= step; i++) {
        time += m_durations[i];
    }
    return time;
}

/** pongInlineCinematics::IsRunning @ 0x8216EA00 | size: 0x78 */
bool pongInlineCinematics::IsRunning() const {
    return m_isActive && m_time > m_timewarp.GetEndTime(0) && m_time <= m_timewarp.GetEndTime(4);
}
