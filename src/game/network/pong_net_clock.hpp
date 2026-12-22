/**
 * pong_net_clock.hpp — clocks of the network code
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The class names come from the RTTI of the original.
 */
#pragma once

#include <cstdint>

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

    int32_t m_seconds = 0;                // +0x04
    float   m_fraction = 0.0f;            // +0x08
    float   m_formattedTime = 0.0f;       // +0x0C  time shown by m_text
    char    m_text[kTimeTextSize];        // +0x10
};

/**
 * Part of NetTimer, 0x3C bytes. The values with a name are what the other machine
 * sends with the match time messages; the others are only known from the
 * constructor.
 */
struct NetPeerTiming {
    int32_t m_unk00 = 0;                  // +0x00
    float   m_unk04 = 0.0f;               // +0x04
    int32_t m_unk08 = -1;                 // +0x08
    int32_t m_unk0C = -1;                 // +0x0C
    float   m_unk10 = 60.0f;              // +0x10
    float   m_frameRatio = 60.0f;         // +0x14  see MatchTimeSyncMessage::m_unk18
    float   m_unk18 = 0.0f;               // +0x18  subtracted from the length of a frame
    int32_t m_unk1C = 0;                  // +0x1C
    float   m_unk20 = 0.0f;               // +0x20
    float   m_unk24 = 0.0f;               // +0x24
    float   m_latency = 0.001f;           // +0x28  seconds one way, see MatchTimeSyncRequestMessageEx
    float   m_unk2C = 0.0f;               // +0x2C
    int32_t m_unk30 = 0;                  // +0x30
    bool    m_unk34 = false;              // +0x34
    void*   m_hEvent = nullptr;           // +0x38  kernel event, manual reset, set at first
};

/**
 * NetTimer — vtable @ 0x8206C49C
 * Real time since the start. Both machines have their own.
 */
struct NetTimer : NetTimerBase {
    NetTimer();                                // @ 0x8239BFC0
    ~NetTimer() override;                      // [0] @ 0x8239C128
    void Reset() override;                     // [1] @ 0x8239C1D8
    float GetTime() override;                  // [2] @ 0x8239C270
    netClockTime GetClockTime() override;      // [3] @ 0x8239C2C0

    void AddReference() { ++m_referenceCount; }   // inlined in the original
    void Release();                               // inlined in the original
    float SecondsSinceFrameStart() const;         // inlined in the original

    uint64_t           m_frameStart;           // +0x48  in ticks of the processor clock
    FrameTimeEstimate* m_pFrameTime;           // +0x50
    float              m_frameLength;          // +0x54  seconds
    float              m_frameRate;            // +0x58  the inverse
    FrameTimeEstimate* m_pUnkFrameTime;        // +0x5C  gets m_frameLength minus m_peer.m_unk18
    NetPeerTiming      m_peer;                 // +0x60
    float              m_unk9C;                // +0x9C  starts as m_frameLength
    float              m_unkA0;                // +0xA0  starts as m_frameRate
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

    void SetTime(const netClockTime& time);    // @ 0x8239C478, unless the clock is locked

    /** Sets the clock this one follows. Inlined in the original. */
    void SetSource(NetTimer* source) {
        m_pSource = source;
        source->AddReference();
    }

    NetTimer*    m_pSource = nullptr;             // +0x44  may be null: the time stands still
    netClockTime m_setTime;                       // +0x48  time of m_pSource when this one was set
    float        m_unk50 = 0.0f;                  // +0x50  grows with the time, cleared when a sync is sent
    float        m_smallestDifference = 1000.0f;  // +0x54  see SyncMatchTimer
    bool         m_isLocked = true;               // +0x58  SetTime does nothing
};

} // namespace pongnet
