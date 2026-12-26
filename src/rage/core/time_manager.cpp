/**
 * time_manager.cpp — the clock of the game
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage/time_manager.hpp"

#include "rage/math/rounded_product.hpp"
#include "rage/time_base.h"

rage::sysTimeManager g_timeManager = {  // @ 0x825CAEB8
    .m_vtable = 0x82038CA8,
    .m_frameTime = 1.0f / 60.0f,
    .m_frameRate = 60.0f,
    .m_fixedFrameRate = 60.0f,
    .m_fixedFrameTime = 1.0f / 60.0f,
    .m_maxFrameTime = 0.1f,
    .m_minFrameTime = 0.0001f,
    .m_wasFasterThanFixed = 1,
    .m_isFirstFrame = true,
    .m_measuredFrameTime = 1.0f / 60.0f,
    .m_timeScale = 1.0f,
    .m_realFrameTime = 1.0f / 60.0f,
    .m_realMeasuredFrameTime = 1.0f / 60.0f,
};

namespace rage {

static constexpr float kSecondsPerTick = 2.00501251e-08f;    // @ 0x8202D998
static constexpr float kStartFrameTime = 1.0f / 60.0f;       // @ 0x82079AE0
static constexpr float kStartFrameRate = 60.0f;              // @ 0x825C4948, a writable global in the original

/** sysTimeManager::Reset @ 0x82187BA0 | size: 0x48  [vtable slot 0] */
void sysTimeManager::Reset() {
    m_frameTime = kStartFrameTime;
    m_isFirstFrame = true;
    m_frame = 0;
    m_frameRate = kStartFrameRate;
    m_time = 0.0f;
    m_lastTime = 0.0f;
    m_timeScale = 1.0f;
}

/** sysTimeManager::Update @ 0x82187BE8 | size: 0x1A8  [vtable slot 1] — once per frame. */
void sysTimeManager::Update() {
    const uint64_t ticks = ReadTimeBase();
    const float realTime = static_cast<float>(static_cast<int64_t>(ticks - m_lastTicks)) * kSecondsPerTick;
    m_lastTicks = ticks;
    m_realFrameTime = realTime;
    m_realMeasuredFrameTime = realTime;
    const float frameTime = RoundedProduct(m_timeScale, realTime);

    bool isMeasured = true;
    if (m_isFirstFrame) {
        // There is no earlier frame to measure from.
        m_measuredFrameTime = frameTime;
        if (!m_addsLimitedTime) {
            m_time += frameTime;
        }
        m_frameTime = m_fixedFrameTime;
        if (m_fixedStepCount == 0 && m_fixedFrameTime == 0.0f) {
            m_frameTime = 1.0f / m_fixedFrameRate;
        }
        m_realFrameTime = m_frameTime;
        m_isFirstFrame = false;
    } else {
        m_lastTime = m_time;
        if (!m_isFixedStep && m_fixedStepCount == 0) {
            m_measuredFrameTime = frameTime;
            if (!m_addsLimitedTime) {
                m_time += frameTime;
            }
            m_frameTime = frameTime;
            if (m_fixedFrameTime != 0.0f) {
                if (frameTime < m_fixedFrameTime) {
                    m_wasFasterThanFixed = 1;
                } else {
                    m_frameTime = m_fixedFrameTime;
                }
            }
        } else {
            isMeasured = false;
            m_realFrameTime = m_fixedFrameTime;
            m_frameTime = RoundedProduct(m_fixedFrameTime, m_timeScale);
            m_measuredFrameTime = m_frameTime;
            m_time += m_frameTime;
        }
    }

    ++m_frame;
    if (m_frameTime < m_minFrameTime) {
        m_frameTime = m_minFrameTime;
    } else if (m_frameTime > m_maxFrameTime) {
        m_frameTime = m_maxFrameTime;
    }
    if (isMeasured && m_addsLimitedTime) {
        m_time += m_frameTime;
    }
    m_frameRate = 1.0f / m_frameTime;
}

}  // namespace rage
