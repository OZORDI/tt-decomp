/**
 * pong_net_statistics.cpp — results that go to the leaderboards of Xbox Live
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_net_statistics.hpp"

#include "game/network/pong_live_manager.hpp"
#include "game/network/pong_net_game_access.hpp"
#include "game/network/pong_net_gamer_data.hpp"
#include "game/network/pong_remote_player.hpp"

extern "C" void rage_DebugLog(const char* format, ...);   // @ 0x8240E6D0 — debug print, empty in retail

namespace pongnet {

namespace {

/** Properties of the title that the leaderboards have as columns. */
enum StatsColumn : uint32_t {
    kMatchesLost = 0x20000018,
    kMatchesWon = 0x20000019,
    kTournamentsLost = 0x2000001C,
    kMatchWinPercentage = 0x2000001F,
    kMatchesQuit = 0x20000020,
    kTournamentsQuit = 0x20000021,
    kTournamentWinPercentage = 0x20000022,
    kTournamentsWon4 = 0x20000023,
    kTournamentsWon8 = 0x20000024,
};

template <int Count>
void SetValues(live::LeaderboardRow<Count>& row, const int64_t (&values)[Count]) {
    for (int i = 0; i < Count; ++i) {
        row.m_values[i].m_value = values[i];
        row.m_readMaskLow |= 1u << i;
    }
}

uint32_t GetWinPercentage(int32_t winCount, int32_t lossCount, bool hasWon) {
    const float wins = static_cast<float>(winCount);
    const float losses = static_cast<float>(lossCount);
    return hasWon ? ComputePercentage(wins + 1.0f, losses) : ComputePercentage(wins, losses + 1.0f);
}

} // namespace

// ── Rows ────────────────────────────────────────────────────────────────────

ExhibitionStats::ExhibitionStats(live::Leaderboard leaderboard) {
    live::InitRow(&m_row, {kMatchesWon, kMatchesLost, kMatchWinPercentage, kMatchesQuit});
    m_pValues = &m_row;
    m_leaderboard = leaderboard;
}

void ExhibitionStats::Set(bool hasWon, uint32_t winPercentage, bool hasQuit) {
    SetValues(m_row, {hasWon ? 1 : 0, hasWon ? 0 : 1, winPercentage, hasQuit ? 1 : 0});
}

TournamentStats::TournamentStats(live::Leaderboard leaderboard) {
    live::InitRow(&m_row, {kTournamentsWon4, kTournamentsWon8, kTournamentsLost, kTournamentWinPercentage,
                           kTournamentsQuit});
    m_pValues = &m_row;
    m_leaderboard = leaderboard;
}

void TournamentStats::Set(TournamentResult result, uint32_t winPercentage) {
    const bool hasQuit = result == TournamentResult::kQuit;
    const bool hasLost = hasQuit || result == TournamentResult::kLost;
    SetValues(m_row, {result == TournamentResult::kWonWithFourPlayers ? 1 : 0,
                      result == TournamentResult::kWonWithEightPlayers ? 1 : 0, hasLost ? 1 : 0, winPercentage,
                      hasQuit ? 1 : 0});
}

// ── Writing ─────────────────────────────────────────────────────────────────

uint32_t GetYearWinPercentage(const Gamer& gamer, bool hasWon) {
    return GetWinPercentage(gamer.m_totals.m_yearlyWins, gamer.m_totals.m_yearlyLosses, hasWon);
}

uint32_t GetWeekWinPercentage(const Gamer& gamer, bool hasWon) {
    return GetWinPercentage(gamer.m_totals.m_weeklyWins, gamer.m_totals.m_weeklyLosses, hasWon);
}

void WriteRows(Gamer* gamer, rage::rlStatsRow* const* rows, int count) {
    g_pLiveManager->m_statsWriter.Write(&GetSession(0)->GetOnlineSession(), gamer->GetId(), rows, count);
    while (g_pLiveManager->m_statsWriter.IsPending()) {
        g_pLiveManager->m_statsWriter.Update();
    }
}

void WriteRelativeScore(rage::rlStatsWriter& writer, Gamer* gamer, int32_t score, int32_t team) {
    writer.WriteRelativeScore(&GetSession(0)->GetOnlineSession(), gamer->GetId(), score, team);
    rage_DebugLog("Relative score for %s (peerIndex=%d) is %d", gamer->GetName(), team, score);
}

} // namespace pongnet
