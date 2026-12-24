/**
 * match_timing.cpp — The clock of a match and the speed of the game
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "match_timing.hpp"

#include <cmath>

#include "game/network/pong_net_events.hpp"
#include "pong_message_ids.hpp"
#include "rage/time_manager.hpp"

namespace {

constexpr int kSendNow = 0x40;
constexpr float kNormalSpeed = 1.0f;

/** rage::sysTimeManager is a plain structure here, its first two virtual functions are called by address. */
bool IsSame(float a, float b) {
    constexpr float kTolerance = 0.000001f;             // @ 0x82079B10
    return std::fabs(a - b) < kTolerance;
}
bool IsDifferent(float a, float b) {
    constexpr float kTolerance = 0.000001f;
    return std::fabs(a - b) > kTolerance;
}

}  // namespace

/** pongMatchTiming::Reset @ 0x821DFF48 | size: 0xAC */
void pongMatchTiming::Reset() {
    g_timeManager.Reset();
    for (SpeedRequest& request : m_requests) {
        request.Clear();
    }
    m_elapsedTime = 0.0f;
    m_realTime = 0.0f;
    m_isTimeWarp = false;
    m_time = 0.0f;
    m_lastTime = 0.0f;
}

/** pongMatchTiming::Update @ 0x821DFDF0 | size: 0x158 */
void pongMatchTiming::Update() {
    const float oldSpeed = g_timeManager.m_timeScale;
    bool isDone = false;
    for (SpeedRequest& request : m_requests) {
        if (!isDone && request.IsMade()) {
            g_timeManager.m_timeScale = request.m_speed;
            isDone = true;
            m_isTimeWarp = (request.m_flags & SpeedRequest::kIsTimeWarp) != 0;
            if (IsSame(oldSpeed, kNormalSpeed) && IsDifferent(request.m_speed, kNormalSpeed)) {
                PostGameMessage(msgGame::kEnterTimeWarp, kSendNow, 0, nullptr);
            } else if (IsDifferent(oldSpeed, kNormalSpeed) && IsSame(request.m_speed, kNormalSpeed)) {
                PostGameMessage(msgGame::kExitTimeWarp, kSendNow, 0, nullptr);
            }
        }
        request.m_priority = SpeedRequest::kNoPriority;
    }

    g_timeManager.Update();
    m_elapsedTime += g_timeManager.m_frameTime;
    m_realTime += g_timeManager.m_realFrameTime;
    m_lastTime = m_time;
    m_time += g_timeManager.m_frameTime;
}
