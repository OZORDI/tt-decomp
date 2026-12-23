/**
 * pong_net_game_access.cpp — what the network messages use of the game
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_net_game_access.hpp"

#include "game/creature/pong_creature.hpp"
#include "game/data/gd_game_data.hpp"
#include "game/data/player_slots.hpp"
#include "game/match/gm_logic.hpp"
#include "game/match/match_clock.hpp"
#include "game/network/pong_net.hpp"
#include "game/network/pong_remote_player.hpp"
#include "game/network/pong_live_manager.hpp"
#include "game/network/pong_net_ball_hits.hpp"
#include "game/pong_controls.hpp"
#include "game/pong_lerp_queue.hpp"
#include "rage/game_loop_types.h"
#include "rage/misc/rage_cm_types.hpp"
#include "rage/network/sn_session.hpp"

#include <cfloat>
#include <cmath>
#include <cstdio>

extern "C" {
extern "C" void nop_8240E6D0(const char* format, ...);   // @ 0x8240E6D0 — debug print, empty in retail

extern void* g_pMatchData;                    // @ 0x825EAB2C  MatchScore
extern gameLoop* g_pShell;                    // @ 0x825EAB30
extern void* g_pBallPredictManager;           // @ 0x8271A2F8  pongLerpCorrection
extern void* g_pongMatchTiming;               // @ 0x8271A2E8  pongMatchClock

extern int32_t g_gameLogicType;               // @ 0x825C9A2C
}
extern ControllerRecords* g_pInputDataMgr;    // @ 0x8271A31C

void PostGameMessage(int eventId, int targets, int argumentCount, void* arguments);  // @ 0x8225E6E0 (was pg_E6E0_msg)

namespace pongnet {

// ── game events ─────────────────────────────────────────────────────────────

void PostEvent(int eventId, int targets) {
    PostGameMessage(eventId, targets, 0, nullptr);
}

void PostEvent(int eventId, int targets, int32_t argument) {
    PostGameMessage(eventId, targets, 1, &argument);
}

void PostEvent(int eventId, int targets, int argumentCount, int32_t* arguments) {
    PostGameMessage(eventId, targets, argumentCount, arguments);
}

// The original uses the variant 0x8225E480 here, which takes a format string
// ("f" or "i") and the arguments themselves.
void PostEvent(int eventId, int targets, float argument) {
    PostGameMessage(eventId, targets, 1, &argument);
}

// ── network game ────────────────────────────────────────────────────────────

NetTimedMessageSortedQueue* GetClock(ClockIndex index) {
    return PongNet::Get()->m_pClocks[index];
}

NetTimer* GetMainClock() {
    return PongNet::Get()->m_pMainClock;
}

NetTuningData* GetNetworkTuning() {
    return PongNet::Get()->m_pTuning;
}

gdBallPredictData* GetBallPrediction() {
    return static_cast<gdBallPredictData*>(
        FromGuest(static_cast<const pongLerpCorrection*>(g_pBallPredictManager)->m_pCorrected));
}

netBallHitData& GetPredictedHit() {
    constexpr int kDataOfHit = 0x10;
    return *reinterpret_cast<netBallHitData*>(GetBallPrediction()->m_hit + kDataOfHit);
}

float GetGameTime() {
    return static_cast<const pongMatchClock*>(g_pongMatchTiming)->m_time;
}

float GetFrameTime() {
    const NetTimerBase* clock = GetClock();
    return clock->m_fraction + static_cast<float>(clock->m_seconds);
}

float GetHitTimeTolerance() {
    return GetMainClock()->m_pFrameTime->m_frameTime;
}

/**
 * SyncMatchTimer @ 0x82391570 | size: 0x280
 *
 * A received time is late by a delay that is only estimated, so the smallest
 * difference seen so far is taken as the best one. After two minutes the
 * search starts again.
 */
void SyncMatchTimer(const netClockTime& time, bool force, ClockIndex clock) {
    constexpr float kNoDifference = 1.0f;
    constexpr float kTooBig = 0.1f;
    constexpr float kSearchSeconds = 120.0f;

    NetMatchTimer* timer = GetClock(clock);
    if (force) {
        timer->SetTime(time);
        timer->m_smallestDifference = kNoDifference;
        nop_8240E6D0("Forcing Match Time %s", FormatCurrentTime(clock));
        return;
    }

    const float now = timer->GetTime();
    const auto nowSeconds = static_cast<int32_t>(now);
    netClockTime difference{nowSeconds - time.m_seconds, 0.0f};
    difference.Add(now - static_cast<float>(nowSeconds) - time.m_fraction);
    const float seconds = std::fabs(difference.ToSeconds());

    if (!(seconds < kTooBig)) {
        timer->SetTime(time);
        timer->m_smallestDifference = seconds;
        nop_8240E6D0("Abs time difference (in seconds (which is way too big)) between match "
                     "timers %f, new time %s", seconds, FormatCurrentTime(clock));
        return;
    }
    if (seconds < timer->m_smallestDifference) {
        timer->SetTime(time);
        timer->m_smallestDifference = seconds;
        nop_8240E6D0("Abs time difference (in seconds) between match timers %f, new time %s",
                     seconds, FormatCurrentTime(clock));
        return;
    }

    const netClockTime sourceTime = timer->m_pSource->GetClockTime();
    netClockTime sinceSet{sourceTime.m_seconds - timer->m_setTime.m_seconds, 0.0f};
    sinceSet.Add(sourceTime.m_fraction - timer->m_setTime.m_fraction);
    if (sinceSet.ToSeconds() > kSearchSeconds) {
        timer->m_setTime = timer->m_pSource->GetClockTime();
        timer->m_smallestDifference = kNoDifference;
    }
}

bool HasPendingHit(int playerIndex) {
    return GetBallHitManager()->m_hits.IsLastOf(playerIndex);
}

NetBallHitManager* GetBallHitManager() {
    return PongNet::Get()->m_pBallHits;
}

int GetNetworkMode() {
    return g_gameLogicType;
}

gmLogic* GetGameLogic() {
    return static_cast<gmLogic*>(g_pGameLogic);
}

int GetMatchLogicState() {
    return g_gameLogicType == GAME_LOGIC_MATCH && g_pGameLogic != nullptr ? GetGameLogic()->m_currentState : -1;
}

/** IsLoopInState8 @ 0x823919A0 | size: 0x58 */
bool IsLoopInState8(bool includePrevious) {
    if (g_pShell->m_currentState == 8) {
        return true;
    }
    return includePrevious && g_pShell->m_requestedState == 8;
}

// ── players ─────────────────────────────────────────────────────────────────

/** The manager sees the players through a class of its own. */
static pongPlayer* PlayerOfSlot(int slot) {
    return reinterpret_cast<pongPlayer*>(GetPlayerManager()->m_pPlayers[slot]);
}

/** The two players have the numbers 0 and 1 in m_unk1D8; 0 is the home player. */
static pongPlayer* FindPlayerWithNumber(int number) {
    for (int slot = 0; slot < 2; ++slot) {
        pongPlayer* const player = PlayerOfSlot(slot);
        if (player->m_unk1D8 == number) {
            return player;
        }
    }
    nop_8240E6D0("No home player set");
    return nullptr;
}

/** GetHomePlayer @ 0x8218A3E8 | size: 0x50 — in the original a method of the player manager */
static pongPlayer* GetHomePlayer() {
    return FindPlayerWithNumber(0);
}

/** FindPlayer @ 0x823B58E8 | size: 0x88 */
pongPlayer* FindPlayer(int networkIndex) {
    switch (networkIndex) {
        case 0:  return GetHomePlayer();
        case 1:  return FindPlayerWithNumber(1);    // the debug text is the same
        default: return nullptr;
    }
}

pongPlayer* GetPlayer(int playerIndex) {
    return PlayerOfSlot(GetPlayerManager()->m_slotPlayers[playerIndex]);
}

netPlayerHitRecord& PlayerHitRecord(const pongPlayer* player) {
    return g_ballHitData[PlayerIndex(player)];
}

pongRemotePlayer* GetRemotePlayer(pongPlayer* player) {
    return static_cast<pongRemotePlayer*>(player->m_pMessageHandler);
}

pongCreature* GetCreature(pongPlayer* player) {
    return reinterpret_cast<pongCreature*>(player->m_pOpponent);
}

const float* PlayerPosition(const pongPlayer* player) {
    return &g_pGameData->m_pPlayerMatrices[PlayerIndex(player)]->m_aRows[3].x;
}

void LockServe(pongPlayer* player, int reason) {
    player->m_unk17E8 = FLT_MAX;
    player->m_unk17EC = static_cast<uint32_t>(reason);
}

void UnlockServe(pongPlayer* player) {
    player->m_unk17E8 = 0.0f;
    player->m_unk17EC = 0;
}

// ── match ───────────────────────────────────────────────────────────────────

MatchScore* GetMatch() {
    return static_cast<MatchScore*>(g_pMatchData);
}

gdGameData* GetMatchSettings() {
    return g_pGameData;
}

/** Code shared by 0x823BE4A8 and 0x823BB888. Every value is stored twice. */
void ApplyMatchSetup(const netMatchSetup& setup) {
    gdGameData* const settings = GetMatchSettings();
    for (int player = 0; player < gdGameData::kMaxPlayers; ++player) {
        settings->SetCharacter(player, setup.m_players[player].m_character, setup.m_players[player].m_unk01);
    }
    settings->m_level = setup.m_level;
    settings->m_unk14D = setup.m_isHost;
}

// ── session ─────────────────────────────────────────────────────────────────

int GetLocalGamerIndex() {
    return g_pInputDataMgr->m_activeIndex;
}

Gamer* GetLocalGamer(int index) {
    return g_pLiveManager->GetGamer(index);
}

Gamer* GetLocalGamer() {
    return GetLocalGamer(GetLocalGamerIndex());
}

rage::snSession* GetSession(int index) {
    return g_pLiveManager->GetNetSession(index);
}

// ── time formatting ─────────────────────────────────────────────────────────

/** FormatTime @ 0x8239BE30 | size: 0xFC */
void FormatTime(char* text, float seconds) {
    const bool isNegative = seconds < 0.0f;
    if (isNegative) {
        seconds = -seconds;
    }
    const int minutes = static_cast<int>(seconds * 0.016666668f);
    const float remainder = seconds - static_cast<float>(minutes) * 60.0f;
    const int wholeSeconds = static_cast<int>(remainder);
    const int milliseconds =
        static_cast<int>((remainder - static_cast<float>(wholeSeconds)) * 1000.0f);
    std::snprintf(text, kTimeTextSize, "%s%d:%2.2d:%3.3d", isNegative ? "-" : "",
                  minutes, wholeSeconds, milliseconds);
}

static char g_timeText[kTimeTextSize];   // @ 0x8271B1DC

const char* FormatTime(float seconds) {
    FormatTime(g_timeText, seconds);
    return g_timeText;
}

/** FormatClockTime @ 0x8239BF30 | size: 0x8C */
const char* FormatClockTime(const netClockTime& time) {
    static char s_text[kTimeTextSize];   // @ 0x8271A978
    std::snprintf(s_text, kTimeTextSize, "%d:%2.2d:%3.3d", time.m_seconds / 60,
                  time.m_seconds % 60, static_cast<int>(time.m_fraction * 1000.0f));
    return s_text;
}

/**
 * FormatCurrentTime @ 0x82391480 | size: 0x90
 *
 * The text is only made again when the time has changed. The original takes the
 * index of one of several clocks; the messages always pass 0.
 */
const char* FormatCurrentTime(ClockIndex clockIndex) {
    NetTimerBase* clock = GetClock(clockIndex);
    const float now = clock->GetFrameTime();
    if (clock->m_formattedTime != now) {
        clock->m_formattedTime = now;
        FormatTime(clock->m_text, now);
    }
    return clock->m_text;
}

} // namespace pongnet
