/**
 * replay_data.hpp — what the replay manager has recorded, as far as the cameras use it
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "game/pong_lerp_queue.hpp"
#include "rage/animation/anim_frame.hpp"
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

/** Where a player was at one time, and in which frame of which animation. */
struct replayPlayerSample {
    float        m_time;            // +0x00
    int32_t      m_side;            // +0x04
    uint16_t     m_frame;           // +0x08
    uint16_t     m_clip;            // +0x0A
    rage::cmVec4 m_position;        // +0x10
    float        m_heading;         // +0x20
};
static_assert(sizeof(replayPlayerSample) == 0x30, "replayPlayerSample size");

/** The recorded samples of a player and the one that is shown. */
struct replayPlayerTrack {
    /** False if there is no room. @ 0x821CEE38 */
    bool Push(const replayPlayerSample& sample);
    /** Computes m_sample for a time and returns it. It stays as it is without any samples. @ 0x821CED20 */
    replayPlayerSample* Sample(float time);

    pongRing<replayPlayerSample, 900> m_ring;   // +0x0000
    replayPlayerSample                m_sample; // +0xA8D0
};
static_assert(sizeof(replayPlayerTrack) == 0xA900, "replayPlayerTrack size");

/** gdReplayMgr, the object at *0x8271A2EC. */
struct replayData {
    static constexpr int kClipCount = 46;

    /** Drops the samples of the ball after a time. @ 0x821CD168 */
    void PurgeReplaySampleBallAfterTime(float time);
    /** Where the player of a side is some time after the moment that is shown. @ 0x821CDAA8 */
    void GetPlayerPosition(rage::cmVec4* pPosition, int32_t side, float timeOffset);
    /** Whether there are samples of the ball and of both players. @ 0x821CDC88 */
    bool HasSamples() const;
    /** Whether a replay is running and can be asked for positions. Expanded inline in the original. */
    bool IsReady() const { return m_unk68CD4 != 0.0f && m_unk68CD8 != 0.0f && m_isPlaying != 0 && HasSamples(); }

    uint8_t             m_unk00000[0x4020];
    pongLerpPointRing   m_ballPoints;       // +0x04020
    uint8_t             m_unk0E8EC[0x14];
    rage::cmVec4        m_ballPosition;     // +0x0E900
    uint8_t             m_unk0E910[0x2A60];
    replayPlayerTrack   m_players[2];       // +0x11370
    uint8_t             m_unk26570[0x4258C];
    AnimClip*           m_pClips[2][kClipCount];  // +0x68AFC  by side of the table
    /** The pose that is shown and the two it is mixed from. */
    AnimFrame           m_poses[2][3];      // +0x68C6C
    uint8_t             m_unk68CCC[8];
    float               m_unk68CD4;         // +0x68CD4  times
    float               m_unk68CD8;         // +0x68CD8
    uint8_t             m_unk68CDC[8];
    float               m_time;             // +0x68CE4
    uint8_t             m_unk68CE8[4];
    float               m_speed;            // +0x68CEC
    uint32_t            m_isPlaying;        // +0x68CF0
    uint8_t             m_unk68CF4[4];
    bool                m_isTrimRequested;  // +0x68CF8
    uint8_t             m_unk68CF9[5];
    bool                m_isSpeedCurveSkipped;  // +0x68CFE
    uint8_t             m_unk68CFF[5];
    float               m_speedFactor;      // +0x68D04  not used if negative
    uint8_t             m_unk68D08[8];
    void*               m_pSpeedCurves;     // +0x68D10  an array of them, see pong_match.cpp
    uint8_t             m_unk68D14[4];
    void*               m_pTimeline;        // +0x68D18  the events, see pong_camera_helpers.cpp
    void*               m_pEventProperties; // +0x68D1C
    gdPatternBank*      m_pPatterns;        // +0x68D20
    replaySpeedEnvelope m_envelope;         // +0x68D24
};

/** The time at which the recording starts. @ 0x821CDCE8, not decompiled. */
float pongReplay_GetStartTime(const replayData* pReplay);
