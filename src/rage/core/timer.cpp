/**
 * timer.cpp — A clock that runs backwards and tells others about it
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage/timer.hpp"

#include "rage/time_manager.hpp"

extern "C" void rage_DebugLog(const char* format, ...);
void PostGameMessage(int messageId, int targets, int count, void* arguments);       // @ 0x8225E6E0

namespace {
constexpr int kSendLater = 0x80;
}  // namespace

/** TimerCallback::InvokePlain @ 0x823999E0 | size: 0x18 */
void TimerCallback::InvokePlain(TimerCallback* callback) {
    callback->m_function(callback->m_object);
}

/** TimerAlert::Reset @ 0x821DC708 | size: 0x48 */
void TimerAlert::Reset() {
    m_time = 0.0f;
    m_callback = TimerCallback();
    m_message = 0;
}

void TimerAlert::Fire() {
    if (m_callback.IsSet()) {
        m_callback.Invoke();
    }
    if (m_message != 0) {
        PostGameMessage(m_message, kSendLater, 0, nullptr);
    }
}

void Timer::Clear() {
    m_isEnabled = false;
    m_mode = 0;
    m_alertCount = 0;
    m_end.Reset();
    m_startTime = 0.0f;
    m_remaining = 0.0f;
}

void Timer::Rewind() {
    m_remaining = m_startTime;
    for (int32_t i = 0; i < m_alertCount; ++i) {
        m_alerts[i].m_hasFired = false;
    }
}

/** Timer::SetAlert @ 0x821DC7A0 | size: 0xE0 */
void Timer::SetAlert(const TimerAlert* pAlert) {
    if (m_alertCount == kMaxAlerts) {
        rage_DebugLog("Timer::SetAlert - could not set alert as the alert queue is full!");
        return;
    }
    sAlerts& alert = m_alerts[m_alertCount++];
    alert.m_time = pAlert->m_time;
    alert.m_callback = pAlert->m_callback;
    alert.m_message = pAlert->m_message;
    alert.m_hasFired = false;
}

/** Timer::Update @ 0x821DC880 | size: 0x248 */
float Timer::Update() {
    if (!m_isEnabled) {
        return 0.0f;
    }

    m_remaining -= g_timeManager.m_realMeasuredFrameTime;
    if (m_remaining < 0.0f) {
        m_remaining = 0.0f;
        if ((m_mode & kHasAlerts) != 0) {
            m_end.Fire();
        }
        if ((m_mode & kRepeats) != 0) {
            Rewind();
        }
        if ((m_mode & kStops) != 0) {
            m_isEnabled = false;
        }
    }

    if ((m_mode & kHasAlerts) != 0) {
        for (int32_t i = 0; i < m_alertCount; ++i) {
            sAlerts& alert = m_alerts[i];
            if (!alert.m_hasFired && m_remaining < alert.m_time) {
                alert.Fire();
                alert.m_hasFired = true;
            }
        }
    }
    return m_remaining;
}
