/**
 * time_manager.hpp — the clock of the game
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstddef>
#include <cstdint>

namespace rage {

/**
 * Counts frames and seconds. The name comes from the RTTI.  [vtable @ 0x82038CA8]
 *
 * "Real" times do not follow the time scale, which the slow motion changes.
 */
struct sysTimeManager {
    uint32_t m_vtable;              // +0x00
    uint32_t m_reservedAfterVtable; // +0x04  purpose unknown
    float    m_frameTime;           // +0x08  seconds this frame advances the game by
    float    m_frameRate;           // +0x0C  1 / m_frameTime
    float    m_lastTime;            // +0x10
    float    m_time;                // +0x14  seconds since the start
    float    m_fixedFrameRate;      // +0x18  used if m_fixedFrameTime is 0
    float    m_fixedFrameTime;      // +0x1C  longest frame time, or the only one with a fixed step; 0 for none
    float    m_maxFrameTime;        // +0x20
    float    m_minFrameTime;        // +0x24
    uint32_t m_frame;               // +0x28
    uint32_t m_wasFasterThanFixed;  // +0x2C  1 once a frame took less than m_fixedFrameTime
    bool     m_isFirstFrame;        // +0x30
    uint8_t  m_reservedAfterFirstFrame;  // +0x31  phDemoWorld::InitPhysics sets it, purpose unknown
    bool     m_isFixedStep;         // +0x32
    int32_t  m_fixedStepCount;      // +0x34  not 0: fixed step as well
    uint64_t m_lastTicks;           // +0x38  time base
    bool     m_addsLimitedTime;     // +0x40  m_time grows by m_frameTime, not by the measured time
    uint32_t m_reservedAfterAddsLimitedTime[2];  // +0x44  purpose unknown
    float    m_measuredFrameTime;   // +0x4C  scaled, without limits
    float    m_timeScale;           // +0x50
    float    m_realFrameTime;       // +0x54
    float    m_realMeasuredFrameTime;  // +0x58  the same, even with a fixed step
    uint32_t m_reservedAtEnd;       // +0x5C  purpose unknown

    void Reset();                   // [0] @ 0x82187BA0
    void Update();                  // [1] @ 0x82187BE8
};
static_assert(offsetof(sysTimeManager, m_fixedStepCount) == 0x34, "sysTimeManager layout");
static_assert(offsetof(sysTimeManager, m_lastTicks) == 0x38, "sysTimeManager layout");
static_assert(offsetof(sysTimeManager, m_realFrameTime) == 0x54, "sysTimeManager layout");
static_assert(sizeof(sysTimeManager) == 0x60, "sysTimeManager size");

}  // namespace rage

extern "C" rage::sysTimeManager g_timeManager;  // @ 0x825CAEB8
