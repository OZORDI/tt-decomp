/**
 * match_timing.hpp — The clock of a match and the speed of the game
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

/** The class name is not known. 0x3C bytes, object at *0x8271A2E8. */
class pongMatchTiming {
public:
    /** Who may set the speed of the game. The first one that asks for it wins. */
    enum { kSpeedRequestCount = 3 };

    struct SpeedRequest {
        static constexpr uint8_t kStays = 0x80;         // for more than one frame
        static constexpr uint8_t kIsTimeWarp = 0x40;
        static constexpr int32_t kNoPriority = 3;

        SpeedRequest() { Clear(); }
        /** The other bits of m_flags are never set. */
        void Clear() {
            m_speed = 0.0f;
            m_priority = kNoPriority;
            m_flags &= static_cast<uint8_t>(~(kStays | kIsTimeWarp));
        }
        bool IsMade() const { return (m_flags & kStays) != 0 || m_priority < kNoPriority; }

        float   m_speed;                // +0x00  1 is normal
        int32_t m_priority;             // +0x04  cleared each frame; only compared with kNoPriority here
        uint8_t m_flags;                // +0x08
    };

    pongMatchTiming() : m_usesFixedFrames(0) { Clear(); }     // expanded inline in 0x821CA188
    /** Takes back all requests and sets all times to 0. Expanded inline in the original. */
    void Clear() {
        for (SpeedRequest& request : m_requests) {
            request.Clear();
        }
        m_elapsedTime = 0.0f;
        m_realTime = 0.0f;
        m_isTimeWarp = false;
        m_time = 0.0f;
        m_lastTime = 0.0f;
    }
    /** Also resets the clock of the frames. */
    void Reset();                       // @ 0x821DFF48
    /** Sets the speed of the game, and advances all clocks. */
    void Update();                      // @ 0x821DFDF0

    SpeedRequest m_requests[kSpeedRequestCount];    // +0x00
    bool  m_isTimeWarp;                 // +0x24
    float m_elapsedTime;                // +0x28  seconds since Reset
    float m_realTime;                   // +0x2C  the same, at normal speed
    float m_time;                       // +0x30  the time of the match
    float m_lastTime;                   // +0x34  m_time one frame ago
    int32_t m_usesFixedFrames;          // +0x38  not 0: pongPlayer_GetHitTime rounds up to whole frames
};

extern pongMatchTiming* g_pongMatchTiming;      // @ 0x8271A2E8

inline pongMatchTiming* GetMatchTiming() {
    return g_pongMatchTiming;
}
