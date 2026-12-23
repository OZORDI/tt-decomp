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

/** What a scene shows. */
struct inlineCinematicRequest {
    uint8_t m_unk00[8];
    int32_t m_type;                                       // +0x08  see CMtoCSAdapter::kInlineTypeCount
    bool    m_isNear;                                     // +0x0C
    bool    m_isBack;                                     // +0x0D
    uint8_t m_unk0E[7];
    bool    m_isFlipped;                                  // +0x15
    uint8_t m_unk16[2];
    int32_t m_speed;                                      // +0x18  see CMtoCSAdapter::SelectTuning
};

/**
 * The time of a scene. It goes through six steps, whose tunables are named after the ends A to L of the steps: a
 * step before the scene, the transition into it, two within it, the transition out of it and a step after it.
 */
struct inlineCinematicClock {
    enum Step {
        kBefore = 0,
        kTransitionIn = 1,
        kTransitionOut = 4,
        kAfter = 5,
    };

    /** Takes the tunables of a scene. False if there is no such scene. @ 0x82172F00 */
    bool Load(const inlineCinematicRequest* pRequest);
    /**
     * Tells the game which steps begin and end. When it holds, the time stops where the transition out would begin.
     * False once the scene is over.
     * @ 0x82172C98
     */
    bool Advance(float timeStep, bool isHeld);
    /** Leaves a step out. An event after it comes earlier by its duration. @ 0x82173430 */
    void RemoveStep(int step);

    float          m_time;                                // +0x00  negative: the scene has not begun
    bool           m_isActive;                            // +0x04
    bool           m_isFinished;                          // +0x05
    float          m_eventShift;                          // +0x08  minus the time of the event, 0: there is none
    cameraTimewarp m_timewarp;                            // +0x0C
    float          m_lookAtValues[12];                    // +0x54  A to L, integers
    float          m_loadedDurations[cameraTimewarp::kStepCount];   // +0x84  as they were before steps were removed
    bool           m_hasTransitionIn;                     // +0x9C
    bool           m_hasTransitionOut;                    // +0x9D
    alignas(16) float m_lookAt[4];                        // +0xA0
    float          m_lookAtOffset[4];                     // +0xB0
    bool           m_isTVShotOfNearPlayer;                // +0xC0
    bool           m_isTVShotOfFarPlayer;                 // +0xC1
};

/** pongInlineCinematics — vtable @ 0x82036298, at *0x82606424. Only what is used here is declared. */
struct pongInlineCinematics {
    /** Whether the time is after the first and not after the fifth step. @ 0x8216EA00 */
    bool IsRunning() const;

    uint8_t                m_unk00[0x20];
    inlineCinematicClock   m_clock;                       // +0x20
    inlineCinematicRequest m_request;                     // +0xF0  the scene that is shown
    uint8_t                m_unk10C[0x14];
    bool                   m_isDone;                      // +0x120
};
