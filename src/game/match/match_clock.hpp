/**
 * match_clock.hpp — the time of the match, which may go slower or stop
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

/** Object at *0x8271A2E8, 0x3C bytes. */
struct pongMatchClock {
    /** One of the speeds that parts of the game ask for. */
    struct Speed {
        float   m_speed = 0.0f;         // +0x00
        int32_t m_priority = 3;         // +0x04
        uint8_t m_flags;                // +0x08  two flags, 0x40 is set when a speed is asked for

        Speed() { m_flags &= 0x3F; }    // the rest is not initialised
        void Reset() {
            m_speed = 0.0f;
            m_priority = 3;
            m_flags &= 0x3F;
        }
    };

    Speed   m_speeds[3];                // +0x00
    bool    m_isTimeWarp;               // +0x24
    float   m_elapsedTime;              // +0x28
    float   m_realTime;                 // +0x2C
    float   m_time;                     // +0x30
    float   m_lastTime;                 // +0x34  another time
    int32_t m_unk38 = 0;                // +0x38

    pongMatchClock() { Reset(); }

    /** Expanded inline in the original. */
    void Reset() {
        m_speeds[1].Reset();
        m_speeds[0].Reset();
        m_speeds[2].Reset();
        m_elapsedTime = m_realTime = 0.0f;
        m_isTimeWarp = false;
        m_time = m_lastTime = 0.0f;
    }
};
