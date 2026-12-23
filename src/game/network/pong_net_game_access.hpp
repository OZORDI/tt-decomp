/**
 * pong_net_game_access.hpp — what the network messages use of the game
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The messages reach into the players, the match and the session.
 */
#pragma once

#include <cstdint>

#include "game/match/match_score.hpp"
#include "game/network/pong_net_clock.hpp"
#include "game/network/pong_net_message_data.hpp"
#include "game/network/pong_net_message_queue.hpp"
#include "game/network/pong_net_tuning.hpp"
#include "game/player/pong_hit_timing.hpp"
#include "game/player/pong_player.hpp"

class PongNetMessage;
extern "C" netPlayerHitRecord g_ballHitData[2];  // @ 0x8261A3D0, by player index
struct gdBallPredictData;
struct pongCreature;
class pongRemotePlayer;
namespace rage { class snSession; }

class Gamer;
class gdGameData;
class gmLogic;

namespace pongnet {

class NetBallHitManager;

template <class T>
T& Field(void* object, int offset) {
    return *reinterpret_cast<T*>(static_cast<uint8_t*>(object) + offset);
}

// Some objects of other parts of the game hold pointers as 32-bit guest addresses.
inline void* FromGuest(uint32_t address) {
    return reinterpret_cast<void*>(static_cast<uintptr_t>(address));
}

inline uint32_t ToGuest(const void* pointer) {
    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(pointer));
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

/** Clocks that both machines keep equal. */
enum ClockIndex : int {
    kMatchClock = 0,
    kSessionClock = 1,   // runs in the lobby, too
};

NetTimedMessageSortedQueue* GetClock(ClockIndex index = kMatchClock);   // PONGNET (0x8271A328) +0x0C
NetTimer* GetMainClock();                 // PONGNET +0x14
NetBallHitManager* GetBallHitManager();   // PONGNET +0x18
NetTuningData* GetNetworkTuning();        // PONGNET +0x04
/** The path that the ball takes, see pongLerpCorrection. */
gdBallPredictData* GetBallPrediction();
/** Its hit; PongBallHitData there starts 0x10 bytes earlier. */
netBallHitData& GetPredictedHit();
/** Time on the clock that drives the ball and the swings, in seconds. */
float GetGameTime();
float GetFrameTime();                     // time of the match clock at the start of the frame
/** Seconds. A predicted hit may be off by 1.05 times this value, the average frame time. */
float GetHitTimeTolerance();
/** Sets a clock to the time of the other machine if that improves it. @ 0x82391570 */
void SyncMatchTimer(const netClockTime& time, bool force, ClockIndex clock = kMatchClock);

/** True if NetBallHitManager has a pending hit of this player. */
bool HasPendingHit(int playerIndex);

/** 0x825C9A2C — 0 and 2 are the values the messages test. Meaning unknown. */
int GetNetworkMode();
/** The logic of the match, may be null. */
gmLogic* GetGameLogic();
/** State of the logic of a match between two players, -1 in the other modes and without a logic. */
int GetMatchLogicState();

/** True if the game loop is in state 8, or was before if the argument is set. @ 0x823919A0 */
bool IsLoopInState8(bool includePrevious);

/** Events that are not sent to 0x40 while the game loop is in state 8. */
inline int EventTargetUnlessState8() { return IsLoopInState8(false) ? 0 : kEvent40; }

// ── players ─────────────────────────────────────────────────────────────────

/** Player 0 or 1 of a network game, see the source for the exact rule. @ 0x823B58E8 */
pongPlayer* FindPlayer(int networkIndex);
/** Player with this player index. Inlined in the original. */
pongPlayer* GetPlayer(int playerIndex);

inline int PlayerIndex(const pongPlayer* player) { return player->m_inputSlotIdx; }
/** 1 for the player of the other machine. */
inline int PlayerRemoteFlag(const pongPlayer* player) { return player->m_unk1D4; }
netPlayerHitRecord& PlayerHitRecord(const pongPlayer* player);   // 0x8261A3D0 + index * 0x1A0
pongRemotePlayer* GetRemotePlayer(pongPlayer* player);
/** The creature of a player. The player's own class calls it its opponent. */
pongCreature* GetCreature(pongPlayer* player);
inline pongHitTiming& HitTimingOf(pongPlayer* player) {
    return *reinterpret_cast<pongHitTiming*>(player->_pad1F8);
}

/** Position of the character, from the matrices of gdGameData. */
const float* PlayerPosition(const pongPlayer* player);

/**
 * Two fields that hold back the serve of a player until its remote player is
 * ready: +0x17E8, a time, and +0x17EC, 0 while there is no lock. 1 is set when
 * a serve starts here, 2 when a remote serve starts.
 */
void LockServe(pongPlayer* player, int reason = 1);
void UnlockServe(pongPlayer* player);

// ── match ───────────────────────────────────────────────────────────────────

MatchScore* GetMatch();
/** The part of the match that is sent as one block. */
inline netMatchState& MatchStateOf(MatchScore* match) {
    return reinterpret_cast<netMatchState&>(match->m_points);
}
gdGameData* GetMatchSettings();                 // 0x825EAB28
inline int MatchServesThisGame() { return GetMatch()->m_servesThisGame; }
inline int MatchGameCount() {
    return GetMatch()->m_games[0] + GetMatch()->m_games[1];
}

/** Stores the characters and the level of a match in the match settings. */
void ApplyMatchSetup(const netMatchSetup& setup);

// ── session ─────────────────────────────────────────────────────────────────

int GetLocalGamerIndex();                 // 0x8271A31C -> +4
constexpr int kMaxLocalGamers = 4;
/** Entry of a gamer of this console in the session manager, null if there is none. */
Gamer* GetLocalGamer(int index);
Gamer* GetLocalGamer();   // the one that plays
/** Session 0 or 1, null if there are not that many. */
rage::snSession* GetSession(int index);

// ── time formatting ─────────────────────────────────────────────────────────

void FormatTime(char* text, float seconds);              // @ 0x8239BE30
const char* FormatTime(float seconds);                   // in one buffer for all callers, 0x8271B1DC
const char* FormatClockTime(const netClockTime& time);   // @ 0x8239BF30, static buffer
/** Current time as text. @ 0x82391480 */
const char* FormatCurrentTime(ClockIndex clock = kMatchClock);

} // namespace pongnet
