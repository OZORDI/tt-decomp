/**
 * inline_cinematics.hpp — short scenes between two rallies, shown without a change of the game's state
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "inline_camera.hpp"

/** pongInlineCinematics — vtable @ 0x82036298, at *0x82606424. Only what is used here is declared. */
struct pongInlineCinematics {
    /** Whether the time is after the first and not after the fifth step. @ 0x8216EA00 */
    bool IsRunning() const;

    uint8_t         m_unk00[0x20];
    inlineCameraMgr m_camera;                             // +0x0020  the scene that is shown
    inlineCameraMgr m_nextCamera;                         // +0x1840  the one that waits
    bool            m_isPlayerNear[2];                    // +0x3060  by player, when something happened to it last
    int32_t         m_lastPlayer;                         // +0x3064  who hit the ball last
    bool            m_unk3068;                            // +0x3068
    float           m_pointEndTime;                       // +0x306C  or when a scene was cut to
    float           m_unk3070;                            // +0x3070
    float           m_missHeight;                         // +0x3074  m_height for a player who will miss the ball
    float           m_unk3078;                            // +0x3078
    uint8_t         m_miniEmote[0x18];                    // +0x307C
    float           m_time;                               // +0x3094  of the game
    int32_t         m_resetCountdown;                     // +0x3098  frames
    float           m_lastTimes[14];                      // +0x309C  by type of scene
};
static_assert(offsetof(pongInlineCinematics, m_time) == 0x3094 && sizeof(pongInlineCinematics) == 0x30E0,
              "pongInlineCinematics layout");
