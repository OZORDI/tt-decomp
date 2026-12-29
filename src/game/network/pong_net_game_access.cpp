/**
 * pong_net_game_access.cpp — what the network messages use of the game
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_net_game_access.hpp"
#include "game/ball/pong_ball.hpp"

#include "game/creature/pong_creature.hpp"
#include "game/data/gd_game_data.hpp"
#include "game/data/gd_level_data.hpp"
#include "game/data/player_slots.hpp"
#include "game/match/gm_logic.hpp"
#include "game/match/match_score.hpp"
#include "game/match/match_timing.hpp"
#include "game/network/pong_net.hpp"
#include "game/network/pong_remote_player.hpp"
#include "game/network/pong_live_manager.hpp"
#include "game/network/pong_net_ball_hits.hpp"
#include "game/network/pong_net_events.hpp"
#include "game/network/pong_net_gamer_data.hpp"
#include "game/pong_controls.hpp"
#include "game/pong_lerp_queue.hpp"
#include "game/pong_shell.hpp"
#include "rage/debug_log.h"
#include "rage/math/rounded_product.hpp"
#include "rage/misc/rage_cm_types.hpp"
#include "rage/network/sn_session.hpp"

#include <cfloat>
#include <cmath>
#include <cstdio>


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

void PostEvent(int eventId, int targets, float argument) {
    PostGameMessagef(eventId, targets, "f", static_cast<double>(argument));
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
    return g_pBallPredictManager->GetCorrectedPath();
}

netBallHitData& GetPredictedHit() {
    return GetBallPrediction()->m_hit.SentData();
}

float GetGameTime() {
    return g_pongMatchTiming->m_time;
}

float GetFrameTime() {
    const NetTimerBase* clock = GetClock();
    return clock->m_fraction + static_cast<float>(clock->m_seconds);
}

float GetHitTimeTolerance() {
    return GetMainClock()->m_pFrameTime->m_frameTime;
}

/**
 * PongNet::SyncMatchTimer @ 0x82391570 | size: 0x280
 *
 * A received time is late by a delay that is only estimated, so the smallest
 * difference seen so far is taken as the best one. After two minutes the
 * search starts again.
 */
void PongNet::SyncMatchTimer(ClockIndex index, bool force, const netClockTime& time) {
    constexpr float kNoDifference = 1.0f;
    constexpr float kTooBig = 0.1f;
    constexpr float kSearchSeconds = 120.0f;

    NetMatchTimer* timer = m_pClocks[index];
    if (force) {
        timer->SetTime(time);
        timer->m_smallestDifference = kNoDifference;
        rage_DebugLog("Forcing Match Time %s", FormatCurrentTime(index));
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
        rage_DebugLog("Abs time difference (in seconds (which is way too big)) between match "
                      "timers %f, new time %s", seconds, FormatCurrentTime(index));
        return;
    }
    if (seconds < timer->m_smallestDifference) {
        timer->SetTime(time);
        timer->m_smallestDifference = seconds;
        rage_DebugLog("Abs time difference (in seconds) between match timers %f, new time %s",
                      seconds, FormatCurrentTime(index));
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

bool BallAlreadyHit(int playerIndex) {
    return GetBallHitManager()->m_hits.IsLastOf(playerIndex);
}

NetBallHitManager* GetBallHitManager() {
    return PongNet::Get()->m_pBallHits;
}

int GetNetworkMode() {
    return g_gameLogicType;
}

gmLogic* GetGameLogic() {
    return g_pGameLogic;
}

int GetMatchLogicState() {
    return g_gameLogicType == GAME_LOGIC_MATCH && g_pGameLogic != nullptr ? GetGameLogic()->m_currentState : -1;
}

/** IsGameLoading @ 0x823919A0 | size: 0x58 */
bool IsGameLoading(bool includeRequested) {
    if (g_pShell->m_currentState == GAME_STATE_LOADING) {
        return true;
    }
    return includeRequested && g_pShell->m_requestedState == GAME_STATE_LOADING;
}

// ── players ─────────────────────────────────────────────────────────────────

/** The manager sees the players through a class of its own. */
static pongPlayer* PlayerOfSlot(int slot) {
    return GetPlayerManager()->m_pPlayers[slot];
}

/** The two players have the numbers 0 and 1 in m_networkIndex; 0 is the home player. */
static pongPlayer* FindPlayerWithNumber(int number) {
    for (int slot = 0; slot < 2; ++slot) {
        pongPlayer* const player = PlayerOfSlot(slot);
#if !TT_PLATFORM_XBOX360
        if (player == nullptr) {
            continue;
        }
#endif
        if (player->m_networkIndex == number) {
            return player;
        }
    }
    rage_DebugLog("No home player set");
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

#if !TT_PLATFORM_XBOX360
bool HasBothPlayers() {
    return GetPlayerManager() != nullptr && FindPlayer(0) != nullptr && FindPlayer(1) != nullptr;
}
#endif

pongPlayer* GetPlayer(int playerIndex) {
    return PlayerOfSlot(GetPlayerManager()->m_slotPlayers[playerIndex]);
}

pongBallHit& GetShot(const pongPlayer* player) {
    return g_playerShots[PlayerIndex(player)];
}

pongRemotePlayer* GetRemotePlayer(pongPlayer* player) {
    return player->m_pMessageHandler;
}

pongCreature* GetCreature(pongPlayer* player) {
    return player->m_creature;
}

const float* PlayerPosition(const pongPlayer* player) {
    return &g_pGameData->m_pPlayerMatrices[PlayerIndex(player)]->m_aRows[3].x;
}

void LockServe(pongPlayer* player, int reason) {
    player->m_serveLockTime = FLT_MAX;
    player->m_serveLockReason = static_cast<uint32_t>(reason);
}

void UnlockServe(pongPlayer* player) {
    player->m_serveLockTime = 0.0f;
    player->m_serveLockReason = 0;
}

// ── match ───────────────────────────────────────────────────────────────────

MatchData* GetMatch() {
    return g_pMatchData;
}

gdGameData* GetMatchSettings() {
    return g_pGameData;
}

/** Code shared by 0x823BE4A8 and 0x823BB888. Every value is stored twice. */
void ApplyMatchSetup(const netMatchSetup& setup) {
    gdGameData* const settings = GetMatchSettings();
    for (int player = 0; player < gdGameData::kMaxPlayers; ++player) {
#if TT_PLATFORM_XBOX360
        settings->SetCharacter(player, setup.m_players[player].m_character, setup.m_players[player].m_variation);
#else
        settings->SetCharacter(player, KnownCharacter(setup.m_players[player].m_character, 0),
                               KnownVariation(setup.m_players[player].m_variation, 0));
#endif
    }
#if !TT_PLATFORM_XBOX360
    if (g_pLevelDataManager->GetLevel(static_cast<uint32_t>(setup.m_level)) != nullptr)
#endif
    settings->m_level = setup.m_level;
    settings->m_bHost = setup.m_isHost;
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

/** The low word of a 64 bit number, as the original converts it. */
static uint32_t ToUnsigned(float value) {
    return static_cast<uint32_t>(static_cast<int64_t>(value));
}

/** FormatTime @ 0x8239BE30 | size: 0xFC */
void FormatTime(char* text, float seconds) {
    const bool isNegative = seconds < 0.0f;
    if (isNegative) {
        seconds = -seconds;
    }
    const uint32_t minutes = ToUnsigned(seconds * 0.016666668f);
    const float remainder = seconds - rage::RoundedProduct(static_cast<float>(minutes), 60.0f);
    const uint32_t wholeSeconds = ToUnsigned(remainder);
    const uint32_t milliseconds =
        ToUnsigned((remainder - static_cast<float>(wholeSeconds)) * 1000.0f);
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
                  time.m_seconds % 60, ToUnsigned(time.m_fraction * 1000.0f));
    return s_text;
}

/**
 * PongNet::FormatCurrentTime @ 0x82391480 | size: 0x90
 *
 * The text is only made again when the time has changed.
 */
const char* PongNet::FormatCurrentTime(ClockIndex index) {
    NetTimerBase* clock = m_pClocks[index];
    const float now = clock->GetFrameTime();
    if (clock->m_formattedTime != now) {
        clock->m_formattedTime = now;
        FormatTime(clock->m_text, now);
    }
    return clock->m_text;
}
