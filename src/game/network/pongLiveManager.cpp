/**
 * pongLiveManager.cpp — sessions and statistics of Xbox Live games
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The one pongLiveManager is at 0x8271A7B0. It holds up to two sessions (the
 * match and, from the names in the debug texts, its spectators), the four
 * gamers at this console and the leaderboard reads.
 */
#include <cstdint>

#include "game/pong_controls.hpp"
#include "game/network/live_leaderboard.hpp"
#include "game/network/pong_live_manager.hpp"
#include "game/network/pong_net_events.hpp"
#include "game/network/pong_net_game_access.hpp"
#include "game/network/pong_net_gamer_data.hpp"
#include "game/network/pong_network.hpp"
#include "rage/network/rl_gamer.hpp"
#include "rage/network/sn_session.hpp"

extern "C" void nop_8240E6D0(const char* format, ...);   // debug output, empty in the shipped game
extern ControllerRecords* g_pInputDataMgr;               // @ 0x8271A31C

namespace {

// ── leaderboard reads ───────────────────────────────────────────────────────

/** Leaderboard reads of the manager, an array m_statsViews. */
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
int ReadLocalGamerRow(pongLiveManager* manager, StatsRead read, int rowIndex, live::LeaderboardRow<Count>* row,
                      bool* isSet) {
    const rage::rlStatsView& view = manager->m_statsViews[read];
    if (rowIndex >= view.GetRowCount()) {
        return -1;
    }
    *isSet = view.IsRowSet(rowIndex);
    if (*isSet) {
        view.ReadRow(rowIndex, live::AsSchema(row));
    }
    netGamerId rowGamer;
    view.ReadGamer(rowIndex, &rowGamer);

    const Gamer* const gamers = manager->m_gamers;
    for (int i = 0; i < pongLiveManager::kMaxGamers; ++i) {
        if (gamers[i].GetId().m_id == rowGamer.m_id) {
            return i;
        }
    }
    return -1;
}

/** Copies one value of a row into the gamer it belongs to, 0 if there is no entry. */
template <int Count>
void StoreRowValue(pongLiveManager* manager, StatsRead read, int rowIndex, live::LeaderboardRow<Count>* row,
                   int valueIndex, int32_t Gamer::Totals::* total, const char* setText = nullptr,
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
    manager->m_gamers[gamerIndex].SetTotal(total, value);
}

/** Adds one value of a row to the total of the gamer it belongs to. */
template <int Count>
void AddRowValue(pongLiveManager* manager, StatsRead read, int rowIndex, live::LeaderboardRow<Count>* row,
                 int valueIndex, int32_t (&totals)[pongLiveManager::kMaxGamers], const char* text) {
    bool isSet = false;
    const int gamerIndex = ReadLocalGamerRow(manager, read, rowIndex, row, &isSet);
    if (gamerIndex < 0 || !isSet) {
        return;
    }
    const auto value = static_cast<int32_t>(row->m_values[valueIndex].m_value);
    totals[gamerIndex] += value;
    nop_8240E6D0(text, manager->m_gamers[gamerIndex].GetName(), gamerIndex, value);
}

/**
 * The statistics of exhibition matches. A row belongs to the gamer with its id,
 * but it is only looked at while there is a gamer of the same number.
 */
void StoreExhibitionStats(pongLiveManager* manager) {
    nop_8240E6D0("pongLiveManager::StatsReaderNotifyHandler -- EXHIBITION STATS!");

    live::SkillRow skillA, skillB;
    live::ExhibitionRow yearlyWins, weeklyWins, yearlyLosses, weeklyLosses;
    live::InitSkillRow(&skillB);
    live::InitSkillRow(&skillA);
    live::InitRatingRow4(&yearlyWins);
    live::InitRatingRow4(&weeklyWins);
    live::InitSecondRatingRow4(&yearlyLosses);
    live::InitSecondRatingRow4(&weeklyLosses);

    Gamer* const gamers = manager->m_gamers;
    for (int i = 0; i < pongLiveManager::kMaxGamers; ++i) {
        gamers[i].m_totals = {};
        if (gamers[i].GetId().m_id == 0) {
            continue;
        }
        nop_8240E6D0("pongLiveManager::StatsReaderNotifyHandler - Working on gamer: %s row: %d",
                     gamers[i].GetName(), i);
        StoreRowValue(manager, kReadWeeklyLosses, i, &weeklyLosses, 1, &Gamer::Totals::m_weeklyLosses,
                      "pongLiveManager::StatsReaderNotifyHandler - valid row - weekly losses=%d",
                      "pongLiveManager::StatsReaderNotifyHandler - invalid row - weekly losses=0");
        StoreRowValue(manager, kReadYearlyLosses, i, &yearlyLosses, 1, &Gamer::Totals::m_yearlyLosses,
                      "pongLiveManager::StatsReaderNotifyHandler - valid row - yearly losses=%d",
                      "pongLiveManager::StatsReaderNotifyHandler - invalid row - yearly losses=0");
        StoreRowValue(manager, kReadSkillA, i, &skillA, 0, &Gamer::Totals::m_skillA);
        StoreRowValue(manager, kReadSkillB, i, &skillB, 0, &Gamer::Totals::m_skillB);
        StoreRowValue(manager, kReadYearlyWins, i, &yearlyWins, 0, &Gamer::Totals::m_yearlyWins,
                      "pongLiveManager::StatsReaderNotifyHandler - valid row - yearly wins=%d",
                      "pongLiveManager::StatsReaderNotifyHandler - invalid row - yearly wins=0");
        StoreRowValue(manager, kReadWeeklyWins, i, &weeklyWins, 0, &Gamer::Totals::m_weeklyWins,
                      "pongLiveManager::StatsReaderNotifyHandler - valid row - weekly wins=%d",
                      "pongLiveManager::StatsReaderNotifyHandler - invalid row - weekly wins=0");
    }
}

/**
 * The statistics of tournaments. Wins with four and with eight players are
 * added up. A gamer's totals are cleared when the loop reaches the gamer, so
 * what an earlier row gave to a later gamer is lost, as in the original.
 */
void StoreTournamentStats(pongLiveManager* manager) {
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

    int32_t weeklyWinTotals[pongLiveManager::kMaxGamers] = {};
    int32_t yearlyWinTotals[pongLiveManager::kMaxGamers] = {};
    int32_t weeklyLossTotals[pongLiveManager::kMaxGamers] = {};
    int32_t yearlyLossTotals[pongLiveManager::kMaxGamers] = {};

    Gamer* const gamers = manager->m_gamers;
    for (int i = 0; i < pongLiveManager::kMaxGamers; ++i) {
        gamers[i].m_totals = {};
        weeklyWinTotals[i] = 0;
        yearlyWinTotals[i] = 0;
        weeklyLossTotals[i] = 0;
        yearlyLossTotals[i] = 0;
        if (gamers[i].GetId().m_id == 0) {
            continue;
        }
        nop_8240E6D0("pongLiveManager::StatsReaderNotifyHandler - Working on Gamer: %s", gamers[i].GetName());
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
        StoreRowValue(manager, kReadSkillB, i, &skillB, 0, &Gamer::Totals::m_skillB);
        StoreRowValue(manager, kReadSkillA, i, &skillA, 0, &Gamer::Totals::m_skillA);
    }

    for (int i = 0; i < pongLiveManager::kMaxGamers; ++i) {
        gamers[i].SetTotal(&Gamer::Totals::m_weeklyLosses, weeklyLossTotals[i]);
        gamers[i].SetTotal(&Gamer::Totals::m_yearlyLosses, yearlyLossTotals[i]);
        gamers[i].SetTotal(&Gamer::Totals::m_weeklyWins, weeklyWinTotals[i]);
        gamers[i].SetTotal(&Gamer::Totals::m_yearlyWins, yearlyWinTotals[i]);
        // The original passes the name only.
        nop_8240E6D0("pongLiveManager::StatsReaderNotifyHandler - Saving Totals for Gamer:%s wk_win=%d "
                     "yr_win=%d wk_loss=%d yr_loss=%d",
                     gamers[i].GetName(), weeklyWinTotals[i], yearlyWinTotals[i], weeklyLossTotals[i],
                     yearlyLossTotals[i]);
    }
}

}  // namespace

/**
 * pongLiveManager::GetAvailablePeerIndex @ 0x823AD240 | size: 0xBC
 * First free slot of a session, -1 if there is none.
 */
int pongLiveManager::GetAvailablePeerIndex(int session) const {
    for (int number = 0; number < kMaxNumbers; ++number) {
        if (IsNumberFree(session, number)) {
            return number;
        }
    }
    nop_8240E6D0("pongLiveManager::GetAvailablePeerIndex() Out of peer indexes!!!");
    return -1;
}

/**
 * pongLiveManager::GetAvailableSpectatorIndex @ 0x823AD300 | size: 0x130
 * A gamer who is in the match keeps the number that he has there. Others get a free
 * number of the second session behind those that are reserved there.
 */
int pongLiveManager::GetAvailableSpectatorIndex(Gamer* gamer) const {
    if (GetNetSession(0)->HasMember(gamer->GetId())) {
        return pongnet::GetSessionNumber(gamer, 0);
    }
    // The original does not check that there is a second session.
    const int reserved = GetNetSession(1)->GetOnlineSession().GetConfig().m_privateSlots;
    for (int number = reserved; number < kMaxNumbers; ++number) {
        if (static_cast<uint32_t>(number) >= static_cast<uint32_t>(kMaxNumbers) || IsNumberFree(1, number)) {
            return number;
        }
    }
    nop_8240E6D0("pongLiveManager::GetAvailableSpectatorIndex() Out of peer indexes!!!");
    return -1;
}

/** pongLiveManager_IsGamerSignedIn @ 0x823695A8 | size: 0x40. rage::rlGamer::IsSignedIn() */
bool pongLiveManager_IsGamerSignedIn(const void* gamer) {
    return static_cast<const rage::rlGamer*>(gamer)->IsSignedIn();
}

/**
 * pongLiveManager_StartSession @ 0x8239FEB0 | size: 0x10C
 *
 * Belongs to the game mode coordinators in spite of the name in its debug text:
 * they pass themselves, and the manager comes from the global.
 */
void pongLiveManager_StartSession(void* coordinator) {
    constexpr int32_t kUnkState = 4;

    if (pongnet::IsLocalGamerWatching()) {
        pongnet::Field<int32_t>(coordinator, 0x4C) = kUnkState;
        return;
    }
    pongnet::Field<int32_t>(coordinator, 0x44) = kUnkState;
    rage::snSession* const match = g_pLiveManager->GetNetSession(0);
    if (!match->IsHost()) {
        return;
    }
    nop_8240E6D0("pongLiveManager::StartSession called..");

    // Nobody can join a match that has begun.
    match->ChangePresence(rage::rlSession::kNoMatchmaking | rage::rlSession::kNoInvites |
                          rage::rlSession::kNoJoinViaPresence | rage::rlSession::kNoJoinInProgress);
    match->Start();
    g_pLiveManager->m_sessions[0].m_unk8C = 1;
    g_pLiveManager->m_sessions[0].m_unk90 = 1;
}

/**
 * pongLiveManager::EndSession @ 0x823ADD68 | size: 0x178
 *
 * Ends the match session. The session of the spectators is started, not ended, if
 * this console is its host.
 */
void pongLiveManager::EndSession() {
    nop_8240E6D0("pongLiveManager::EndSession() called..");

    // Without a user the original goes on with a null pointer.
    if (!GetGamer(g_pInputDataMgr->m_activeIndex)->IsOnline()) {
        nop_8240E6D0("pongLiveManager::EndSession() -- user is offline, can't end or write stats");
        return;
    }

    GetNetSession(0)->End();
    rage::snSession* const spectators = GetNetSession(1);
    if (spectators->IsHost() && (spectators->Exists() || spectators->IsBusy())) {
        spectators->Start();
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
void pongLiveManager_StatsReaderNotifyHandler(pongLiveManager* manager, void* request, int error) {
    constexpr int kRequestDone = 2;
    constexpr int kMessageStatsRead = 0x2018;
    constexpr int kEveryone = 0x80;

    if (error != 0 || pongnet::Field<int32_t>(request, 0x1C) != kRequestDone) {
        return;
    }
    int32_t& mode = manager->m_unk1C6C8;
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
