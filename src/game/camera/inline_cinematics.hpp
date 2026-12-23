/**
 * inline_cinematics.hpp — short scenes between two rallies, shown without a change of the game's state
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

/** Speed of time in up to six steps, each of which goes evenly from one speed to another. 0x48 bytes */
struct cameraTimewarp {
    static constexpr int kStepCount = 6;

    struct Step {
        float m_startSpeed;
        float m_endSpeed;
    };

    /** The speed at a time, or 0 before the first and after the last step. @ 0x82172AE8 */
    float GetSpeed(float time) const;
    /** How far the scene has got by then: the integral of the speed. @ 0x82172B60 */
    float GetDistance(float time) const;
    /** The time at which a step ends. @ 0x82172C08 */
    float GetEndTime(int step) const;

    Step  m_steps[kStepCount];                            // +0x00
    float m_durations[kStepCount];                        // +0x30  0: the step is left out
};

/** pongInlineCinematics — vtable @ 0x82036298, at *0x82606424. Only what is used here is declared. */
struct pongInlineCinematics {
    /** Whether the time is after the first and not after the fifth step. @ 0x8216EA00 */
    bool IsRunning() const;

    uint8_t        m_unk00[0x20];
    float          m_time;                                // +0x20
    bool           m_isActive;                            // +0x24
    uint32_t       m_unk28;                               // +0x28
    cameraTimewarp m_timewarp;                            // +0x2C
};
