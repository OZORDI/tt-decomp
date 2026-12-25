/**
 * pong_net_clock.hpp — clocks of the network code
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The class names come from the RTTI of the original.
 */
#pragma once

#include <cstdint>
#if !defined(__PPC__)
#include <chrono>
#endif

#include "game/network/pong_net_averager.hpp"
#include "game/network/pong_net_message_data.hpp"

namespace pongnet {

constexpr int kTimeTextSize = 50;   // size of the buffer for a formatted time

/**
 * NetTimerBase — vtable @ 0x8206C484
 * The time is stored when the frame starts; GetTime() adds what has passed since.
 */
struct NetTimerBase {
    NetTimerBase();                            // @ 0x8239BD98
    virtual ~NetTimerBase() = default;         // [0] @ 0x8239BD50
    virtual void Reset();                      // [1] @ 0x8239BE00
    virtual float GetTime() = 0;               // [2]
    virtual netClockTime GetClockTime() = 0;   // [3]  GetTime() as whole and fractional seconds

    /** Time at the start of the frame. Inlined in the original. */
    float GetFrameTime() const { return m_fraction + static_cast<float>(m_seconds); }
    /** Moves the time by some seconds. Inlined in the original. */
    void Advance(float seconds) {
        netClockTime time{m_seconds, m_fraction};
        time.Add(seconds);
        m_seconds = time.m_seconds;
        m_fraction = time.m_fraction;
    }

    int32_t m_seconds = 0;                // +0x04
    float   m_fraction = 0.0f;            // +0x08
    float   m_formattedTime = 0.0f;       // +0x0C  time shown by m_text
    char    m_text[kTimeTextSize];        // +0x10
};

/**
 * Keeps this machine from running ahead of the other one. If its frame rate is
 * higher, or if the messages take long, it sleeps through a frame now and then. The
 * frame rate and the latency come with the match time messages.
 */
struct NetPeerTiming {
    void Reset();                         // @ 0x823CEB60
    /** Counts how many frames to drop and chooses the next one. @ 0x823CEBF8 */
    void Update(float frameLength);
    /** Sleeps if this frame is the chosen one. @ 0x823CEDE0 */
    void DropFrame();

    int32_t m_framesAhead = 0;            // +0x00  frames to drop because of the frame rate
    float   m_framesAheadFraction = 0.0f; // +0x04
    int32_t m_lastDroppedFrame = -1;      // +0x08
    int32_t m_nextDroppedFrame = -1;      // +0x0C
    float   m_frameRate = 60.0f;          // +0x10  of this machine
    float   m_otherFrameRate = 60.0f;     // +0x14  see MatchTimeSyncMessage::m_frameRate
    float   m_sleptTime = 0.0f;           // +0x18  seconds, subtracted from the length of the frame
    int32_t m_sleepMs = 0;                // +0x1C
    float   m_sleepMsFraction = 0.0f;     // +0x20
    float   m_sleepError = 0.0f;          // +0x24  ms that the last sleeps were too short
    float   m_latency = 0.001f;           // +0x28  seconds one way, see MatchTimeSyncRequestMessageEx
    float   m_latencyFraction = 0.0f;     // +0x2C
    int32_t m_latencyFrames = 0;          // +0x30  frames to drop because of the latency
    bool    m_isEnabled = false;          // +0x34
    void*   m_hEvent = nullptr;           // +0x38  kernel event, manual reset, guards the values
};

constexpr int64_t kTicksPerSecond = 49875000;
constexpr float kSecondsPerTick = 1.0f / static_cast<float>(kTicksPerSecond);   // @ 0x8202D998

/** Time base register of the processor. */
inline uint64_t ReadTicks() {
#if defined(__PPC__)
    uint64_t ticks = 0;
    __asm__ volatile("mftb %L0" : "+r"(ticks));   // one instruction reads all 64 bits on this processor
    return ticks;
#else
    using Ticks = std::chrono::duration<int64_t, std::ratio<1, kTicksPerSecond>>;
    const auto now = std::chrono::steady_clock::now().time_since_epoch();
    return static_cast<uint64_t>(std::chrono::duration_cast<Ticks>(now).count());
#endif
}

/**
 * NetTimer — vtable @ 0x8206C49C
 * Real time since the start. Both machines have their own.
 */
struct NetTimer : NetTimerBase {
    NetTimer();                                // @ 0x8239BFC0
    ~NetTimer() override;                      // [0] @ 0x8239C128
    void Reset() override;                     // [1] @ 0x8239C1D8
    void StartFrame();                         // inlined in the original
    float GetTime() override;                  // [2] @ 0x8239C270
    netClockTime GetClockTime() override;      // [3] @ 0x8239C2C0

    void AddReference() { ++m_referenceCount; }   // inlined in the original
    void Release();                               // inlined in the original
    // Inlined in the original.
    float SecondsSinceFrameStart() const {
        return static_cast<float>(static_cast<int64_t>(ReadTicks() - m_frameStart)) * kSecondsPerTick;
    }

    uint64_t           m_frameStart;           // +0x48  in ticks of the processor clock
    FrameTimeEstimate* m_pFrameTime;           // +0x50
    float              m_frameLength;          // +0x54  seconds
    float              m_frameRate;            // +0x58  the inverse
    FrameTimeEstimate* m_pUnsleptFrameTime;    // +0x5C  the same without the sleep of m_peer
    NetPeerTiming      m_peer;                 // +0x60
    float              m_unsleptFrameLength;   // +0x9C  without the sleep of m_peer
    float              m_unsleptFrameRate;     // +0xA0  the inverse
    int32_t            m_referenceCount = 0;   // +0xA4  match clocks that use this one

private:
    void ReadFrameRate();                      // inlined in the original
};

/**
 * NetMatchTimer — vtable @ 0x8206C4B4
 * Match time, kept equal on both machines.
 */
struct NetMatchTimer : NetTimerBase {
    ~NetMatchTimer() override;                 // [0] @ 0x8239C318, body @ 0x8239C360
    void Reset() override;                     // [1] @ 0x8239C3D0
    float GetTime() override;                  // [2] @ 0x8239C4E8
    netClockTime GetClockTime() override;      // [3] @ 0x8239C568

    void StartFrame();                         // inlined in the original
    void SetTime(const netClockTime& time);    // @ 0x8239C478, unless the clock is locked

    /** Sets the clock this one follows. Inlined in the original. */
    void SetSource(NetTimer* source) {
        m_pSource = source;
        source->AddReference();
    }

    NetTimer*    m_pSource = nullptr;             // +0x44  may be null: the time stands still
    netClockTime m_setTime;                       // +0x48  time of m_pSource when this one was set
    float        m_timeSinceSync = 0.0f;          // +0x50  grows with the time, cleared when a sync is sent
    float        m_smallestDifference = 1000.0f;  // +0x54  see SyncMatchTimer
    bool         m_isLocked = true;               // +0x58  SetTime does nothing
};

} // namespace pongnet
