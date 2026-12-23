/**
 * replay_data.hpp — the end of the replay manager's object, as far as the cameras use it
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "rage/misc/rage_cm_types.hpp"

class gdPatternBank;

/** Attack, decay, hold, release curve. clip_player.cpp has the function that evaluates it (0x821CCBD0). */
struct replaySpeedEnvelope {
    float m_level;                  // +0x00
    float m_time;                   // +0x04
    float m_attackRate;             // +0x08
    float m_decayRate;              // +0x0C
    float m_holdTime;               // +0x10
    float m_releaseRate;            // +0x14
    float m_overshoot;              // +0x18
};

/** The object at *0x8271A2EC. What records and plays the match is in front of these fields. */
struct replayData {
    uint8_t             m_unk00000[0xE900];
    rage::cmVec4        m_ballPosition;     // +0x0E900
    uint8_t             m_unk0E910[0x5A3D4];
    float               m_time;             // +0x68CE4
    uint8_t             m_unk68CE8[4];
    float               m_speed;            // +0x68CEC
    uint8_t             m_unk68CF0[8];
    bool                m_isTrimRequested;  // +0x68CF8
    uint8_t             m_unk68CF9[0xB];
    float               m_speedFactor;      // +0x68D04  not used if negative
    uint8_t             m_unk68D08[0x10];
    void*               m_pTimeline;        // +0x68D18  the events, see pong_camera_helpers.cpp
    void*               m_pEventProperties; // +0x68D1C
    gdPatternBank*      m_pPatterns;        // +0x68D20
    replaySpeedEnvelope m_envelope;         // +0x68D24
};

/** The time at which the recording starts. @ 0x821CDCE8, not decompiled. */
float pongReplay_GetStartTime(const replayData* pReplay);
