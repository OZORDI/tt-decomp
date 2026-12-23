/**
 * pongLiveManager.cpp — sessions and statistics of Xbox Live games
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The one pongLiveManager is at 0x8271A7B0. It holds up to two sessions (the
 * match and, from the names in the debug texts, its spectators), the four
 * gamers at this console and the leaderboard reads. It is about 0x1F600 bytes
 * long and mostly unknown, so it is read through offsets here.
 */

#include <cstdint>

#include "game/network/live_leaderboard.hpp"
#include "game/network/pong_net_events.hpp"
#include "game/network/pong_network.hpp"

extern "C" {
extern "C" void nop_8240E6D0(const char* format, ...);   // @ 0x8240E6D0  debug print, empty in retail
bool xam_9608_g(const void* gamer);           // @ 0x82369608  true if the gamer can use Live

extern void* g_pLiveManager;                  // @ 0x8271A7B0  the pongLiveManager
extern void* g_pInputDataMgr;                 // @ 0x8271A31C  +4: index of the local gamer
}

int32_t PeekGamerField(void* gamer, uint32_t field);                       // @ 0x823B4508
void* SinglesNetworkClient_PeerLookupA250(void* gamerMap, void* gamerId);  // @ 0x823EA250

// Not decompiled.
void ref_WriteStats_AF98(void* manager);                          // @ 0x823AAF98
bool pongLiveManager_2BA8(void* manager);                         // @ 0x823B2BA8
void EvtChangePresence_Init(void* event);                         // @ 0x823DD770
bool snSession_PostChangePresence(void* eventQueue, const void* event);   // @ 0x823EB950
bool snSession_PostStart(void* session);                          // @ 0x823E6C08
bool snSession_PostEnd(void* session);                            // @ 0x823E6CB8

namespace {

template <typename T>
T& FieldAt(void* object, uint32_t offset) {
    return *reinterpret_cast<T*>(static_cast<uint8_t*>(object) + offset);
}

uint8_t* PointerAt(void* object, uint32_t offset) {
    return reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(FieldAt<uint32_t>(object, offset)));
}

// ── sessions ────────────────────────────────────────────────────────────────

constexpr uint32_t kSessionSize = 0x25D0;
constexpr uint32_t kSlotsPerSession = 37;   // of which 32 are used
constexpr int      kUsableSlots = 32;

/** Session 0 or 1, null if there are not that many. Inlined everywhere in the original. */
uint8_t* GetSession(void* manager, int index) {
    const auto count = FieldAt<int32_t>(manager, 0x3C);
    return count > index ? PointerAt(manager, 0x38) + index * kSessionSize : nullptr;
}

/** A bit whose meaning is not known; Start and End do nothing without it. */
bool HasSessionFlag80(void* session) {
    return (FieldAt<uint8_t>(session, 0xEA0) & 0x80) != 0;
}

/** A slot is free if it has no gamer or the gamer's flag for this session is clear. */
bool IsSlotFree(void* manager, int session, int slot) {
    uint8_t* gamer = PointerAt(manager, 0x1DBC0 + (session * kSlotsPerSession + slot) * 4);
    return gamer == nullptr || gamer[0x1C1 + session * 3] == 0;
}

// ── gamers at this console ──────────────────────────────────────────────────

constexpr int kLocalGamerCount = 4;

/** Totals of a gamer in the leaderboards. */
enum GamerStat {
    kStatSkillA,        // two skill leaderboards; which is which is not known
    kStatSkillB,
    kStatWeeklyWins,
    kStatWeeklyLosses,
    kStatYearlyWins,
    kStatYearlyLosses,
    kStatCount
};

struct LocalGamer {
    uint8_t  m_unk00[0x24];
    int32_t  m_unk24;            // +0x24  negative: unused, probably the controller number
    uint8_t  m_unk28[0x24];
    char     m_name[0x24];       // +0x4C  true length not known
    uint64_t m_xuid;             // +0x70  0: nobody
    uint8_t  m_unk78[0x13C];
    uint8_t  m_unk1B4;           // +0x1B4
    uint8_t  m_unk1B5[0x12];
    uint8_t  m_unk1C7;           // +0x1C7
    uint32_t m_changeFlags;      // +0x1C8 set when something changes; readers not decompiled
    uint8_t  m_unk1CC[0x8F8];
    int32_t  m_stats[kStatCount];   // +0xAC4
    uint8_t  m_unkADC[4];

    void SetStat(GamerStat stat, int32_t value) {
        constexpr uint32_t kStatsChanged = 0x2000;
        m_stats[stat] = value;
        if (m_unk24 >= 0 && m_unk1C7 != 0) {
            m_changeFlags |= kStatsChanged;
        }
    }
};
static_assert(sizeof(LocalGamer) == 0xAE0);

LocalGamer* GetLocalGamers(void* manager) {
    return &FieldAt<LocalGamer>(manager, 0x18DA0);
}

// ── leaderboard reads ───────────────────────────────────────────────────────

using live::LeaderboardReader;

/** Leaderboard reads of the manager, an array at +0x1D9F0. */
enum StatsRead {
    kReadSkillA,
    kReadSkillB,
    kReadWeeklyWins,
    kReadYearlyWins,
    kReadWeeklyLosses,
    kReadYearlyLosses,
    kReadWeeklyWins8,       // tournaments of eight players
    kReadYearlyWins8,
    kReadWeeklyWins4,       // tournaments of four players
    kReadYearlyWins4,
    kReadTournamentWeeklyLosses,
    kReadTournamentYearlyLosses,
};

/** What the reads in progress are for, at +0x1C6C8. */
enum StatsReadMode : int32_t {
    kNoStatsRead     = 0,
    kExhibitionStats = 1,
    kTournamentStats = 2,
};

/**
 * Reads row `rowIndex` of a leaderboard and returns the index of the local
 * gamer it belongs to, or -1. `isSet` tells whether the gamer has an entry.
 */
template <int Count>
int ReadLocalGamerRow(void* manager, StatsRead read, int rowIndex, live::LeaderboardRow<Count>* row,
                      bool* isSet) {
    const LeaderboardReader& reader = (&FieldAt<LeaderboardReader>(manager, 0x1D9F0))[read];
    if (rowIndex >= reader.GetRowCount()) {
        return -1;
    }
    *isSet = reader.IsRowSet(rowIndex);
    if (*isSet) {
        reader.ReadRow(rowIndex, row);
    }
    live::RowGamer rowGamer;
    reader.ReadRowGamer(rowIndex, &rowGamer);

    const LocalGamer* gamers = GetLocalGamers(manager);
    for (int i = 0; i < kLocalGamerCount; ++i) {
        if (gamers[i].m_xuid == rowGamer.m_xuid) {
            return i;
        }
    }
    return -1;
}

/** Copies one value of a row into the gamer it belongs to, 0 if there is no entry. */
template <int Count>
void StoreRowValue(void* manager, StatsRead read, int rowIndex, live::LeaderboardRow<Count>* row,
                   int valueIndex, GamerStat stat, const char* setText = nullptr,
                   const char* notSetText = nullptr) {
    bool isSet = false;
    const int gamerIndex = ReadLocalGamerRow(manager, read, rowIndex, row, &isSet);
    if (gamerIndex < 0) {
        return;
    }
    const auto value = isSet ? static_cast<int32_t>(row->m_values[valueIndex].m_value) : 0;
    if (setText != nullptr) {
        nop_8240E6D0(isSet ? setText : notSetText, value);
    }
    GetLocalGamers(manager)[gamerIndex].SetStat(stat, value);
}

/** Adds one value of a row to the total of the gamer it belongs to. */
template <int Count>
void AddRowValue(void* manager, StatsRead read, int rowIndex, live::LeaderboardRow<Count>* row,
                 int valueIndex, int32_t (&totals)[kLocalGamerCount], const char* text) {
    bool isSet = false;
    const int gamerIndex = ReadLocalGamerRow(manager, read, rowIndex, row, &isSet);
    if (gamerIndex < 0 || !isSet) {
        return;
    }
    const auto value = static_cast<int32_t>(row->m_values[valueIndex].m_value);
    totals[gamerIndex] += value;
    nop_8240E6D0(text, GetLocalGamers(manager)[gamerIndex].m_name, gamerIndex, value);
}

void ClearStats(LocalGamer& gamer) {
    for (int32_t& stat : gamer.m_stats) {
        stat = 0;
    }
}

/**
 * The statistics of exhibition matches. A row belongs to the gamer with its id,
 * but it is only looked at while there is a gamer of the same number.
 */
void StoreExhibitionStats(void* manager) {
    nop_8240E6D0("pongLiveManager::StatsReaderNotifyHandler -- EXHIBITION STATS!");

    live::SkillRow skillA, skillB;
    live::ExhibitionRow yearlyWins, weeklyWins, yearlyLosses, weeklyLosses;
    live::InitSkillRow(&skillB);
    live::InitSkillRow(&skillA);
    live::InitRatingRow4(&yearlyWins);
    live::InitRatingRow4(&weeklyWins);
    live::InitSecondRatingRow4(&yearlyLosses);
    live::InitSecondRatingRow4(&weeklyLosses);

    LocalGamer* gamers = GetLocalGamers(manager);
    for (int i = 0; i < kLocalGamerCount; ++i) {
        ClearStats(gamers[i]);
        if (gamers[i].m_xuid == 0) {
            continue;
        }
        nop_8240E6D0("pongLiveManager::StatsReaderNotifyHandler - Working on gamer: %s row: %d",
                     gamers[i].m_name, i);
        StoreRowValue(manager, kReadWeeklyLosses, i, &weeklyLosses, 1, kStatWeeklyLosses,
                      "pongLiveManager::StatsReaderNotifyHandler - valid row - weekly losses=%d",
                      "pongLiveManager::StatsReaderNotifyHandler - invalid row - weekly losses=0");
        StoreRowValue(manager, kReadYearlyLosses, i, &yearlyLosses, 1, kStatYearlyLosses,
                      "pongLiveManager::StatsReaderNotifyHandler - valid row - yearly losses=%d",
                      "pongLiveManager::StatsReaderNotifyHandler - invalid row - yearly losses=0");
        StoreRowValue(manager, kReadSkillA, i, &skillA, 0, kStatSkillA);
        StoreRowValue(manager, kReadSkillB, i, &skillB, 0, kStatSkillB);
        StoreRowValue(manager, kReadYearlyWins, i, &yearlyWins, 0, kStatYearlyWins,
                      "pongLiveManager::StatsReaderNotifyHandler - valid row - yearly wins=%d",
                      "pongLiveManager::StatsReaderNotifyHandler - invalid row - yearly wins=0");
        StoreRowValue(manager, kReadWeeklyWins, i, &weeklyWins, 0, kStatWeeklyWins,
                      "pongLiveManager::StatsReaderNotifyHandler - valid row - weekly wins=%d",
                      "pongLiveManager::StatsReaderNotifyHandler - invalid row - weekly wins=0");
    }
}

/**
 * The statistics of tournaments. Wins with four and with eight players are
 * added up. A gamer's totals are cleared when the loop reaches the gamer, so
 * what an earlier row gave to a later gamer is lost, as in the original.
 */
void StoreTournamentStats(void* manager) {
    live::SkillRow skillA, skillB;
    live::TournamentRow yearlyWins8, weeklyWins8, yearlyWins4, weeklyWins4;
    live::ExhibitionRow yearlyLosses, weeklyLosses;
    live::InitSkillRow(&skillB);
    live::InitSkillRow(&skillA);
    live::InitSecondRatingRow5(&yearlyWins8);
    live::InitSecondRatingRow5(&weeklyWins8);
    live::InitRatingRow5(&yearlyWins4);
    live::InitRatingRow5(&weeklyWins4);
    live::InitSecondRatingRow4(&yearlyLosses);
    live::InitSecondRatingRow4(&weeklyLosses);
    nop_8240E6D0("pongLiveManager::StatsReaderNotifyHandler -- TOURNAMENT STATS!");

    int32_t weeklyWinTotals[kLocalGamerCount] = {};
    int32_t yearlyWinTotals[kLocalGamerCount] = {};
    int32_t weeklyLossTotals[kLocalGamerCount] = {};
    int32_t yearlyLossTotals[kLocalGamerCount] = {};

    LocalGamer* gamers = GetLocalGamers(manager);
    for (int i = 0; i < kLocalGamerCount; ++i) {
        ClearStats(gamers[i]);
        weeklyWinTotals[i] = 0;
        yearlyWinTotals[i] = 0;
        weeklyLossTotals[i] = 0;
        yearlyLossTotals[i] = 0;
        if (gamers[i].m_xuid == 0) {
            continue;
        }
        nop_8240E6D0("pongLiveManager::StatsReaderNotifyHandler - Working on Gamer: %s", gamers[i].m_name);
        AddRowValue(manager, kReadWeeklyWins8, i, &weeklyWins8, 1, weeklyWinTotals,
                    "pongLiveManager::StatsReaderNotifyHandler - (%s) - gameid=%d 8pWeekWins=%d");
        AddRowValue(manager, kReadYearlyWins8, i, &yearlyWins8, 1, yearlyWinTotals,
                    "pongLiveManager::StatsReaderNotifyHandler - (%s) - gameid=%d 8pYearWins=%d");
        AddRowValue(manager, kReadWeeklyWins4, i, &weeklyWins4, 0, weeklyWinTotals,
                    "pongLiveManager::StatsReaderNotifyHandler - (%s) - gameid=%d 4pWeekWins=%d");
        AddRowValue(manager, kReadYearlyWins4, i, &yearlyWins4, 0, yearlyWinTotals,
                    "pongLiveManager::StatsReaderNotifyHandler - (%s) - gameid=%d 4pYearWins=%d");
        AddRowValue(manager, kReadTournamentWeeklyLosses, i, &weeklyLosses, 1, weeklyLossTotals,
                    "pongLiveManager::StatsReaderNotifyHandler - (%s) - gameid=%d WeekLosses=%d");
        AddRowValue(manager, kReadTournamentYearlyLosses, i, &yearlyLosses, 1, yearlyLossTotals,
                    "pongLiveManager::StatsReaderNotifyHandler - (%s) - gameid=%d YearLosses=%d");
        StoreRowValue(manager, kReadSkillB, i, &skillB, 0, kStatSkillB);
        StoreRowValue(manager, kReadSkillA, i, &skillA, 0, kStatSkillA);
    }

    for (int i = 0; i < kLocalGamerCount; ++i) {
        gamers[i].SetStat(kStatWeeklyLosses, weeklyLossTotals[i]);
        gamers[i].SetStat(kStatYearlyLosses, yearlyLossTotals[i]);
        gamers[i].SetStat(kStatWeeklyWins, weeklyWinTotals[i]);
        gamers[i].SetStat(kStatYearlyWins, yearlyWinTotals[i]);
        // The original passes the name only.
        nop_8240E6D0("pongLiveManager::StatsReaderNotifyHandler - Saving Totals for Gamer:%s wk_win=%d "
                     "yr_win=%d wk_loss=%d yr_loss=%d",
                     gamers[i].m_name, weeklyWinTotals[i], yearlyWinTotals[i], weeklyLossTotals[i],
                     yearlyLossTotals[i]);
    }
}

}  // namespace

/** pongLiveManager_IsGamerSignedIn @ 0x823695A8 | size: 0x60 */
bool pongLiveManager_IsGamerSignedIn(const void* gamer) {
    constexpr uint8_t kUnk1B4 = 0x80;       // also enough; meaning not known
    const LocalGamer* const localGamer = static_cast<const LocalGamer*>(gamer);
    return (localGamer->m_unk24 < 0 && localGamer->m_name[0] != '\0') || (localGamer->m_unk1B4 & kUnk1B4) != 0;
}

/**
 * pongLiveManager::~pongLiveManager @ 0x823AAE40 | size: 0x50
 * The members are destroyed by 0x823AAF98, which is not decompiled. Its name
 * suggests otherwise, but it writes no statistics.
 */
pongLiveManager::~pongLiveManager() {
    ref_WriteStats_AF98(this);
}

/**
 * pongLiveManager::GetAvailablePeerIndex @ 0x823AD240 | size: 0xBC
 * First free slot of a session, -1 if there is none.
 */
int pongLiveManager::GetAvailablePeerIndex(int session) {
    for (int slot = 0; slot < kUsableSlots; ++slot) {
        if (IsSlotFree(this, session, slot)) {
            return slot;
        }
    }
    nop_8240E6D0("pongLiveManager::GetAvailablePeerIndex() Out of peer indexes!!!");
    return -1;
}

/**
 * pongLiveManager::GetAvailableSpectatorIndex @ 0x823AD300 | size: 0x130
 * A gamer who is in the match keeps the index stored in the gamer's data. Others
 * get a free slot of session 1 behind those that are reserved there.
 */
int pongLiveManager::GetAvailableSpectatorIndex(void* gamer) {
    constexpr uint32_t kMatchPeerIndex = 7;   // seven bits at bit 0

    uint8_t* match = GetSession(this, 0);
    if (SinglesNetworkClient_PeerLookupA250(match + 0xEAC, static_cast<uint8_t*>(gamer) + 0x60) != nullptr) {
        return PeekGamerField(gamer, kMatchPeerIndex);
    }
    // The original does not check that there is a second session.
    for (int slot = FieldAt<int32_t>(GetSession(this, 1), 0x198); slot < kUsableSlots; ++slot) {
        if (static_cast<uint32_t>(slot) >= static_cast<uint32_t>(kUsableSlots) || IsSlotFree(this, 1, slot)) {
            return slot;
        }
    }
    nop_8240E6D0("pongLiveManager::GetAvailableSpectatorIndex() Out of peer indexes!!!");
    return -1;
}

/**
 * pongLiveManager_StartSession @ 0x8239FEB0 | size: 0x10C
 *
 * Belongs to the game mode coordinators in spite of the name in its debug text:
 * they pass themselves, and the manager comes from the global.
 */
void pongLiveManager_StartSession(void* coordinator) {
    constexpr int32_t kUnkState = 4;
    constexpr uint32_t kUnkPresence = 0x74;

    void* manager = g_pLiveManager;
    if (pongLiveManager_2BA8(manager)) {
        FieldAt<int32_t>(coordinator, 0x4C) = kUnkState;
        return;
    }
    FieldAt<int32_t>(coordinator, 0x44) = kUnkState;
    if (!HasSessionFlag80(GetSession(manager, 0))) {
        return;
    }
    nop_8240E6D0("pongLiveManager::StartSession called..");

    alignas(8) uint8_t event[0x78];   // rage::EvtChangePresence
    EvtChangePresence_Init(event);
    FieldAt<uint32_t>(event, 0x0C) = kUnkPresence;
    snSession_PostChangePresence(GetSession(manager, 0) + 0xD4, event);
    snSession_PostStart(GetSession(manager, 0));
    FieldAt<int32_t>(manager, 0x1DC44) = 1;
    FieldAt<int32_t>(manager, 0x1DC48) = 1;
}

/**
 * pongLiveManager::EndSession @ 0x823ADD68 | size: 0x178
 *
 * Ends the match session. The other session gets a start event, not an end
 * event, if +0x7C8 is set or +0x25C8 is above zero.
 */
void pongLiveManager::EndSession() {
    nop_8240E6D0("pongLiveManager::EndSession() called..");

    // As in the original, an index above 3 leads to a null pointer that is used.
    const auto gamerIndex = FieldAt<uint32_t>(g_pInputDataMgr, 4);
    const LocalGamer* gamer = gamerIndex < kLocalGamerCount ? &GetLocalGamers(this)[gamerIndex] : nullptr;
    if (!xam_9608_g(gamer)) {
        nop_8240E6D0("pongLiveManager::EndSession() -- user is offline, can't end or write stats");
        return;
    }

    snSession_PostEnd(GetSession(this, 0));
    uint8_t* other = GetSession(this, 1);
    if (HasSessionFlag80(other) &&
        (FieldAt<uint32_t>(other, 0x7C8) != 0 || FieldAt<int32_t>(other, 0x25C8) > 0)) {
        snSession_PostStart(other);
    }
}

/**
 * pongLiveManager_StatsReaderNotifyHandler @ 0x823B0D38 | size: 0x1580
 * (0x823B3F00 is a branch to it.)
 *
 * Called when the leaderboard reads end. Copies the results into the gamers at
 * this console and tells the game about it.
 *
 * @param request  +0x1C is its state
 * @param error    0 if the notification is the one this handler wants; its true
 *                 meaning is not established
 */
void pongLiveManager_StatsReaderNotifyHandler(void* manager, void* request, int error) {
    constexpr int kRequestDone = 2;
    constexpr int kMessageStatsRead = 0x2018;
    constexpr int kEveryone = 0x80;

    if (error != 0 || FieldAt<int32_t>(request, 0x1C) != kRequestDone) {
        return;
    }
    auto& mode = FieldAt<int32_t>(manager, 0x1C6C8);
    if (mode == kExhibitionStats) {
        mode = kNoStatsRead;
        StoreExhibitionStats(manager);
    } else if (mode == kTournamentStats) {
        mode = kNoStatsRead;
        StoreTournamentStats(manager);
    }
    PostGameMessage(kMessageStatsRead, kEveryone, 0, nullptr);
    nop_8240E6D0("pongLiveManager::StatsReaderNotifyHandler - Stats read complete");
}
