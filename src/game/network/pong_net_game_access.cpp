/**
 * pong_net_game_access.cpp — what the network messages use of the game
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_net_game_access.hpp"
#include "game/network/pong_net_ball_hits.hpp"

#include <cfloat>
#include <cmath>
#include <cstdio>
#include <initializer_list>

extern "C" {
extern "C" void nop_8240E6D0(const char* format, ...);   // @ 0x8240E6D0 — debug print, empty in retail

extern void* g_pPongNet;                      // @ 0x8271A328 — PONGNET
extern void* g_pMatchData;                    // @ 0x825EAB2C — match
extern void* g_pGameData;                     // @ 0x825EAB28 — match settings
extern void* g_pShell;                        // @ 0x825EAB30 — game loop
extern void* g_pPlayerMgr;                    // @ 0x82606430 — owner of the two players
extern void* g_pBallPredictManager;           // @ 0x8271A2F8 — pongLerpCorrection
extern void* g_pLiveManager;                  // @ 0x8271A7B0 — session manager

extern int32_t lbl_825C9A2C;                  // @ 0x825C9A2C
extern void*   lbl_8260639C;                  // @ 0x8260639C
extern void*   g_pInputDataMgr;               // @ 0x8271A31C
}

void PostGameMessage(int eventId, int targets, int argumentCount, void* arguments);  // @ 0x8225E6E0 (was pg_E6E0_msg)
void* SinglesNetworkClient_PeerLookupA250(void* gamerMap, const void* gamer);           // @ 0x823EA250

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
    return static_cast<NetTimedMessageSortedQueue*>(
        Pointer(g_pPongNet, 0x0C + index * static_cast<int>(sizeof(uint32_t))));
}

NetTimer* GetMainClock() {
    return static_cast<NetTimer*>(Pointer(g_pPongNet, 0x14));
}

NetTuningData* GetNetworkTuning() {
    return static_cast<NetTuningData*>(Pointer(g_pPongNet, 0x04));
}

void* GetBallPrediction() {
    return Pointer(g_pBallPredictManager, 0x14);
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
    return static_cast<NetBallHitManager*>(Pointer(g_pPongNet, 0x18));
}

int GetNetworkMode() {
    return lbl_825C9A2C;
}

void* GetNetworkCoordinator() {
    return lbl_8260639C;
}

/** IsLoopInState8 @ 0x823919A0 | size: 0x58 */
bool IsLoopInState8(bool includePrevious) {
    if (Field<int32_t>(g_pShell, 0x0C) == 8) {
        return true;
    }
    return includePrevious && Field<int32_t>(g_pShell, 0x10) == 8;
}

// ── players ─────────────────────────────────────────────────────────────────

/**
 * FindPlayer @ 0x823B58E8 | size: 0x88, with 0x8218A3E8 inlined for index 0
 *
 * Index 0 is the player whose field +0x1D8 is 0, index 1 the one where it is 1.
 * The debug message calls it the home player.
 */
pongPlayer* FindPlayer(int networkIndex) {
    if (networkIndex != 0 && networkIndex != 1) {
        return nullptr;
    }
    for (int offset : {0x74, 0x78}) {
        void* player = Pointer(g_pPlayerMgr, offset);
        if (Field<int32_t>(player, 0x1D8) == networkIndex) {
            return static_cast<pongPlayer*>(player);
        }
    }
    nop_8240E6D0("No home player set");
    return nullptr;
}

pongPlayer* GetPlayer(int playerIndex) {
    constexpr int kPlayers = 0x74, kSlotOfPlayer = 0x84;
    const auto slot = Field<int32_t>(g_pPlayerMgr, kSlotOfPlayer + playerIndex * 4);
    return static_cast<pongPlayer*>(Pointer(g_pPlayerMgr, kPlayers + slot * 4));
}

netPlayerHitRecord& PlayerHitRecord(void* player) {
    return lbl_8261A3D0[PlayerIndex(player)];
}

const float* PlayerPosition(void* player) {
    const int entryOffset = (PlayerIndex(player) + 17) * 4;
    return &Field<float>(Pointer(g_pGameData, entryOffset), 0x30);
}

void LockServe(void* player, int reason) {
    Field<float>(player, 0x17E8) = FLT_MAX;
    Field<int32_t>(player, 0x17EC) = reason;
}

void UnlockServe(void* player) {
    Field<float>(player, 0x17E8) = 0.0f;
    Field<int32_t>(player, 0x17EC) = 0;
}

// ── match ───────────────────────────────────────────────────────────────────

void* GetMatch() {
    return g_pMatchData;
}

void* GetMatchSettings() {
    return g_pGameData;
}

/** Code shared by 0x823BE4A8 and 0x823BB888. Every value is stored twice. */
void ApplyMatchSetup(const netMatchSetup& setup) {
    void* settings = GetMatchSettings();
    for (int player = 0; player < 2; ++player) {
        const int offset = player * 0x0C;
        const int32_t character = setup.m_players[player].m_character;
        const int32_t unk01 = setup.m_players[player].m_unk01;
        Field<int32_t>(settings, 0x4C + offset) = character;
        Field<int32_t>(settings, 0x64 + offset) = character;
        Field<int32_t>(settings, 0x50 + offset) = unk01;
        Field<int32_t>(settings, 0x68 + offset) = unk01;
    }
    Field<int32_t>(settings, 0x28) = setup.m_level;
    Field<bool>(settings, 0x14D) = setup.m_isHost;
}

// ── session ─────────────────────────────────────────────────────────────────

void* GetSessionManager() {
    return g_pLiveManager;
}

int GetLocalGamerIndex() {
    return Field<int32_t>(g_pInputDataMgr, 0x04);
}

void* GetLocalGamer(int index) {
    constexpr int kFirstGamer = 0x18DA0;
    constexpr int kGamerSize = 0xAE0;
    if (static_cast<uint32_t>(index) >= static_cast<uint32_t>(kMaxLocalGamers)) {
        return nullptr;
    }
    return &Field<uint8_t>(GetSessionManager(), kFirstGamer + index * kGamerSize);
}

void* GetLocalGamer() {
    return GetLocalGamer(GetLocalGamerIndex());
}

void* GetSession(int index) {
    constexpr int kSessionSize = 0x25D0;
    void* manager = GetSessionManager();
    if (index < 0 || index >= Field<int32_t>(manager, 0x3C)) {
        return nullptr;
    }
    return &Field<uint8_t>(Pointer(manager, 0x38), index * kSessionSize);
}

// The map of gamers is at +0xEAC. The original does not check for a null session.
static void* FindGamerNode(void* session, const netGamerId& gamer) {
    return SinglesNetworkClient_PeerLookupA250(&Field<uint8_t>(session, 0xEAC), &gamer);
}

bool IsGamerInSession(void* session, const netGamerId& gamer) {
    return FindGamerNode(session, gamer) != nullptr;
}

void* FindGamerInSession(void* session, const netGamerId& gamer) {
    void* node = FindGamerNode(session, gamer);
    return node != nullptr ? Pointer(node, 0) : nullptr;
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
