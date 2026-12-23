/**
 * pong_net_game_access.hpp — what the network messages use of the game
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The messages reach into the players, the match and the session. Those objects
 * are not described completely yet, so they are read by offset here, in one
 * place, and the message code uses the names below.
 */
#pragma once

#include <cstdint>

#include "game/network/pong_net_averager.hpp"
#include "game/network/pong_net_message_data.hpp"

class PongNetMessage;

namespace pongnet {

constexpr int kTimeTextSize = 50;   // size of the buffer for a formatted time

template <class T>
T& Field(void* object, int offset) {
    return *reinterpret_cast<T*>(static_cast<uint8_t*>(object) + offset);
}

// Pointers inside these objects are 32-bit guest addresses.
inline void* FromGuest(uint32_t address) {
    return reinterpret_cast<void*>(static_cast<uintptr_t>(address));
}

inline void* Pointer(void* object, int offset) {
    return FromGuest(Field<uint32_t>(object, offset));
}

// ── game events ─────────────────────────────────────────────────────────────

/** Bits of the `targets` argument of the event functions. */
enum EventTarget : int {
    kEventPlayer0 = 0x01,
    kEventPlayer1 = 0x02,
    kEvent40 = 0x40,
    kEvent80 = 0x80,
};

inline int EventPlayer(int playerIndex) {
    return playerIndex != 0 ? kEventPlayer1 : kEventPlayer0;
}

void PostEvent(int eventId, int targets);                 // 0x8225E6E0 without arguments
void PostEvent(int eventId, int targets, int32_t argument);   // with one argument
void PostEvent(int eventId, int targets, float argument);
void PostEvent(int eventId, int targets, int argumentCount, int32_t* arguments);

// ── network game ────────────────────────────────────────────────────────────

/**
 * Clock of the network code, NetTimerBase in the RTTI (vtable @ 0x8206C484).
 * The time is stored when the frame starts; GetTime() adds what has passed since.
 * The two kinds of clock follow. Their functions are not decompiled here.
 */
struct Clock {
    virtual void Destroy(int flags) = 0;       // [0]
    virtual void Reset() = 0;                  // [1]
    virtual float GetTime() = 0;               // [2]
    virtual netClockTime GetClockTime() = 0;   // [3]  GetTime() as whole and fractional seconds

    int32_t m_seconds;                    // +0x04
    float   m_fraction;                   // +0x08
    float   m_formattedTime;              // +0x0C  time shown by m_text
    char    m_text[kTimeTextSize];        // +0x10
};

/**
 * NetTimer — vtable @ 0x8206C49C, slots 0x8239C128, 0x8239C1D8, 0x8239C270, 0x8239C2C0
 * Real time since the start. Both machines have their own.
 */
struct NetTimer : Clock {
    FrameTimeEstimate* m_pFrameTime;      // +0x50
    float              m_unk54;           // +0x54  length of the last frame
    float              m_unk58;           // +0x58  its inverse
    FrameTimeEstimate* m_pUnkFrameTime;   // +0x5C  gets +0x54 minus +0x78
    float              m_peerFrameRatio;  // +0x74  received, see MatchTimeSyncMessage::m_unk18
    float              m_peerLatency;     // +0x88  seconds one way, see MatchTimeSyncRequestMessageEx
};

/**
 * NetMatchTimer — vtable @ 0x8206C4B4, slots 0x8239C318, 0x8239C3D0, 0x8239C4E8, 0x8239C568
 * Match time, kept equal on both machines.
 */
struct NetMatchTimer : Clock {
    NetTimer*    m_pSource;               // +0x44  may be null: the time stands still
    netClockTime m_setTime;               // +0x48  time of m_pSource when this one was set
    float        m_unk50;                 // +0x50  grows with the time, cleared when a sync is sent
    float        m_smallestDifference;    // +0x54  see SyncMatchTimer
    bool         m_isLocked;              // +0x58  SetTime does nothing

    void SetTime(const netClockTime& time);   // @ 0x8239C478
};

NetMatchTimer* GetClock();                // PONGNET (0x8271A328) +0x0C
NetTimer* GetMainClock();                 // PONGNET +0x14
float GetFrameTime();                     // time of the match clock at the start of the frame
/** Seconds. A predicted hit may be off by 1.05 times this value, the average frame time. */
float GetHitTimeTolerance();
/** Sets the match clock to the time of the other machine if that improves it. @ 0x82391570 */
void SyncMatchTimer(const netClockTime& time, bool force);

/** True if NetBallHitManager has a pending hit of this player. */
bool HasPendingHit(int playerIndex);

/** Puts a message into the queue of messages that wait for their time. @ 0x823CF400 */
void QueueMessage(Clock* clock, PongNetMessage* message);

/** 0x825C9A2C — 0 and 2 are the values the messages test. Meaning unknown. */
int GetNetworkMode();
/** 0x8260639C — may be null. +0x0C is a state, +0x10 another one. */
void* GetNetworkCoordinator();

/** True if the game loop is in state 8, or was before if the argument is set. @ 0x823919A0 */
bool IsLoopInState8(bool includePrevious);

/** Events that are not sent to 0x40 while the game loop is in state 8. */
inline int EventTargetUnlessState8() { return IsLoopInState8(false) ? 0 : kEvent40; }

// ── players ─────────────────────────────────────────────────────────────────

/** Player 0 or 1 of a network game, see the source for the exact rule. @ 0x823B58E8 */
void* FindPlayer(int networkIndex);

inline int  PlayerIndex(void* player) { return Field<int32_t>(player, 0x1D0); }
inline int  PlayerRemoteFlag(void* player) { return Field<int32_t>(player, 0x1D4); }
netPlayerHitRecord& PlayerHitRecord(void* player);   // 0x8261A3D0 + index * 0x1A0

/** Position of the character (0x825EAB28, entry index + 17, +0x30). */
const float* PlayerPosition(void* player);

/**
 * Two fields that hold back the serve of a player until its remote player is
 * ready: +0x17E8, a time, and +0x17EC, a flag.
 */
void LockServe(void* player);
void UnlockServe(void* player);

// ── match ───────────────────────────────────────────────────────────────────

void* GetMatch();                         // 0x825EAB2C
void* GetMatchSettings();                 // 0x825EAB28
inline int MatchServesThisGame() { return Field<int32_t>(GetMatch(), 0x14); }
inline int MatchGameCount() {
    return Field<int32_t>(GetMatch(), 0x1C) + Field<int32_t>(GetMatch(), 0x20);
}

/** Stores the characters and the level of a match in the match settings. */
void ApplyMatchSetup(const netMatchSetup& setup);

// ── session ─────────────────────────────────────────────────────────────────

void* GetSessionManager();                // 0x8271A7B0
int GetLocalGamerIndex();                 // 0x8271A31C -> +4
/** Entry of the local gamer in the session manager, null if the index is above 3. */
void* GetLocalGamer();
/** Session 0 or 1, null if there are not that many. */
void* GetSession(int index);
bool IsGamerInSession(void* session, netGamerId& gamer);
/** Entry of a gamer in a session, null if it is not a member. */
void* FindGamerInSession(void* session, netGamerId& gamer);

// ── time formatting ─────────────────────────────────────────────────────────

void FormatTime(char* text, float seconds);              // @ 0x8239BE30
extern char g_timeText[kTimeTextSize];                   // @ 0x8271B1DC  a time for the log, used at several places
const char* FormatClockTime(const netClockTime& time);   // @ 0x8239BF30, static buffer
/** Current time as text. @ 0x82391480 with argument 0 */
const char* FormatCurrentTime();

} // namespace pongnet
