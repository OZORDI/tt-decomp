/**
 * pong_live_stats.cpp — what the leaderboards say about the gamers of this console
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include <cstdint>

#include "game/pong_controls.hpp"
#include "game/match/pong_message_ids.hpp"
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

using StatsRead = pongLiveManager::StatsRead;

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
        StoreRowValue(manager, pongLiveManager::kReadWeeklyLosses, i, &weeklyLosses, 1, &Gamer::Totals::m_weeklyLosses,
                      "pongLiveManager::StatsReaderNotifyHandler - valid row - weekly losses=%d",
                      "pongLiveManager::StatsReaderNotifyHandler - invalid row - weekly losses=0");
        StoreRowValue(manager, pongLiveManager::kReadYearlyLosses, i, &yearlyLosses, 1, &Gamer::Totals::m_yearlyLosses,
                      "pongLiveManager::StatsReaderNotifyHandler - valid row - yearly losses=%d",
                      "pongLiveManager::StatsReaderNotifyHandler - invalid row - yearly losses=0");
        StoreRowValue(manager, pongLiveManager::kReadSkillA, i, &skillA, 0, &Gamer::Totals::m_skillA);
        StoreRowValue(manager, pongLiveManager::kReadSkillB, i, &skillB, 0, &Gamer::Totals::m_skillB);
        StoreRowValue(manager, pongLiveManager::kReadYearlyWins, i, &yearlyWins, 0, &Gamer::Totals::m_yearlyWins,
                      "pongLiveManager::StatsReaderNotifyHandler - valid row - yearly wins=%d",
                      "pongLiveManager::StatsReaderNotifyHandler - invalid row - yearly wins=0");
        StoreRowValue(manager, pongLiveManager::kReadWeeklyWins, i, &weeklyWins, 0, &Gamer::Totals::m_weeklyWins,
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
        AddRowValue(manager, pongLiveManager::kReadWeeklyWins8, i, &weeklyWins8, 1, weeklyWinTotals,
                    "pongLiveManager::StatsReaderNotifyHandler - (%s) - gameid=%d 8pWeekWins=%d");
        AddRowValue(manager, pongLiveManager::kReadYearlyWins8, i, &yearlyWins8, 1, yearlyWinTotals,
                    "pongLiveManager::StatsReaderNotifyHandler - (%s) - gameid=%d 8pYearWins=%d");
        AddRowValue(manager, pongLiveManager::kReadWeeklyWins4, i, &weeklyWins4, 0, weeklyWinTotals,
                    "pongLiveManager::StatsReaderNotifyHandler - (%s) - gameid=%d 4pWeekWins=%d");
        AddRowValue(manager, pongLiveManager::kReadYearlyWins4, i, &yearlyWins4, 0, yearlyWinTotals,
                    "pongLiveManager::StatsReaderNotifyHandler - (%s) - gameid=%d 4pYearWins=%d");
        AddRowValue(manager, pongLiveManager::kReadTournamentWeeklyLosses, i, &weeklyLosses, 1, weeklyLossTotals,
                    "pongLiveManager::StatsReaderNotifyHandler - (%s) - gameid=%d WeekLosses=%d");
        AddRowValue(manager, pongLiveManager::kReadTournamentYearlyLosses, i, &yearlyLosses, 1, yearlyLossTotals,
                    "pongLiveManager::StatsReaderNotifyHandler - (%s) - gameid=%d YearLosses=%d");
        StoreRowValue(manager, pongLiveManager::kReadSkillB, i, &skillB, 0, &Gamer::Totals::m_skillB);
        StoreRowValue(manager, pongLiveManager::kReadSkillA, i, &skillA, 0, &Gamer::Totals::m_skillA);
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

/** Gets the memory for the results of all leaderboards. */
template <int Count> void pongLiveManager::StatsReadGroup<Count>::AllocateBuffer() {
    m_bufferSize = 0;
    for (const rage::rlStatsView* view : m_pViews) {
        m_bufferSize += static_cast<int32_t>(view->GetBufferSize());
    }
    m_pBuffer = new uint8_t[static_cast<uint32_t>(m_bufferSize)];
}

/** pongLiveManager::InitStatsReads @ 0x823B05C8 | size: 0x5F0 */
void pongLiveManager::InitStatsReads() {
    constexpr struct {
        uint32_t m_leaderboard;
        uint32_t m_column;
    } kReads[kStatsReadCount] = {   // by StatsRead
        {0xFFFF0001, live::kColumnSkill}, {0xFFFF0000, live::kColumnSkill}, {5, live::kColumnRating},
        {7, live::kColumnRating},         {4, live::kColumnRating},         {8, live::kColumnRating},
        {16, live::kColumnRating},        {15, live::kColumnRating},        {14, live::kColumnRating},
        {13, live::kColumnRating},        {18, live::kColumnRating},        {17, live::kColumnRating},
    };
    for (int i = 0; i < kStatsReadCount; ++i) {
        m_statsViews[i].m_leaderboard = static_cast<int32_t>(kReads[i].m_leaderboard);
        m_statsViews[i].AddColumn(kReads[i].m_column);
    }

    for (int i = kReadSkillA; i <= kReadYearlyLosses; ++i) {
        m_exhibitionReads.m_pViews[i] = &m_statsViews[i];
    }
    m_tournamentReads.m_pViews[0] = &m_statsViews[kReadSkillA];
    m_tournamentReads.m_pViews[1] = &m_statsViews[kReadSkillB];
    for (int i = kReadWeeklyWins8; i <= kReadTournamentYearlyLosses; ++i) {
        m_tournamentReads.m_pViews[i - kReadWeeklyWins8 + 2] = &m_statsViews[i];
    }
    m_exhibitionReads.AllocateBuffer();
    m_tournamentReads.AllocateBuffer();

    m_statsHandler.Bind<pongLiveManager, &pongLiveManager::OnStatsRead>(this);
    m_statsHandler.Register(m_statsReader.m_notifier);
    m_statsReadMode = kNoStatsRead;
}

/**
 * pongLiveManager::OnStatsRead @ 0x823B0D38 | size: 0x1580, called by 0x823B3F00
 * Copies the results into the gamers of this console and tells the game about it.
 */
void pongLiveManager::OnStatsRead(rage::rlStatsReader* reader, rage::rlStatsReader::NotifyCode code, void*) {
    if (code != rage::rlStatsReader::kStatusChanged || reader->GetStatus() != rage::rlStatsReader::kSucceeded) {
        return;
    }
    if (m_statsReadMode == kExhibitionStats) {
        m_statsReadMode = kNoStatsRead;
        StoreExhibitionStats(this);
    } else if (m_statsReadMode == kTournamentStats) {
        m_statsReadMode = kNoStatsRead;
        StoreTournamentStats(this);
    }
    PostGameMessage(msgUI::kStatsLoaded, pongnet::kEvent80, 0, nullptr);
    nop_8240E6D0("pongLiveManager::StatsReaderNotifyHandler - Stats read complete");
}
