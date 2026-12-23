/**
 * inline_cinematics.cpp — short scenes between two rallies
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "inline_cinematics.hpp"

/** pongInlineCinematics::IsRunning @ 0x8216EA00 | size: 0x78 */
bool pongInlineCinematics::IsRunning() const {
    const cameraTimewarp& timewarp = m_camera.m_clock.m_timewarp;
    return m_camera.m_clock.m_isActive && m_camera.m_clock.m_time > timewarp.GetEndTime(0) && m_camera.m_clock.m_time <= timewarp.GetEndTime(4);
}
