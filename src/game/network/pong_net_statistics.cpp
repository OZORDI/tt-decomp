/**
 * pong_net_statistics.cpp — results that go to the leaderboards of Xbox Live
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_net_statistics.hpp"

#include "game/network/live_leaderboard.hpp"
#include "game/network/pong_net_game_access.hpp"
#include "game/network/pong_net_gamer_data.hpp"
#include "game/network/pong_remote_player.hpp"

extern "C" void nop_8240E6D0(const char* format, ...);   // @ 0x8240E6D0 — debug print, empty in retail

namespace pongnet {

namespace {

constexpr int kStatsWriter = 0x1CD20;   // in the session manager
constexpr int kSessionInfo = 0xE8;      // in a session: what the functions of Xbox Live need

/** What a gamer has played before, at +0xACC. The names come from a debug text. */
struct GamerRecord {
    struct Period {
        int32_t m_wins;
        int32_t m_losses;
    };
    Period m_week;   // +0x00
    Period m_year;   // +0x08
};

const GamerRecord& GetRecord(void* gamer) {
    constexpr int kRecord = 0xACC;
    return Field<GamerRecord>(gamer, kRecord);
}

/** Percentage of won matches, with the match that has just ended. */
uint32_t WinPercentage(const GamerRecord::Period& period, bool isWinner) {
    const float wins = static_cast<float>(period.m_wins);
    const float losses = static_cast<float>(period.m_losses);
    return isWinner ? ComputePercentage(wins + 1.0f, losses) : ComputePercentage(wins, losses + 1.0f);
}

/** Number of a leaderboard and the time that its win percentage covers. */
struct Leaderboard {
    uint32_t m_number;
    GamerRecord::Period GamerRecord::* m_period;
};

/** A row that belongs to a leaderboard. */
template <int Count>
struct Row : rage::rlStatsRow {
    void Init(uint32_t leaderboard, const uint32_t (&columns)[Count], const int64_t (&values)[Count]) {
        m_pValues = &m_row;
        m_leaderboard = leaderboard;
        live::InitRow(&m_row, columns);
        for (int i = 0; i < Count; ++i) {
            m_row.m_values[i].m_value = values[i];
            m_row.m_readMaskLow |= 1u << i;
        }
    }
    live::LeaderboardRow<Count> m_row;
};

template <int Count>
void WriteRows(void* gamer, rage::rlStatsRow* const (&rows)[Count]) {
    rage::rlStatsWriter& writer = GetStatsWriter();
    writer.Write(&Field<uint8_t>(GetSession(0), kSessionInfo), GamerId(gamer), rows, Count);
    while (writer.IsPending()) {
        writer.Update();
    }
}

} // namespace

rage::rlStatsWriter& GetStatsWriter() {
    return Field<rage::rlStatsWriter>(GetSessionManager(), kStatsWriter);
}

/*
 * The original has a function for the row of each leaderboard, all inlined here:
 *   0x823A6590  13     0x823A6698  14     0x823A67A0  15     0x823A68A8  16
 *   0x823A69B0  17     0x823A6AB8  19     0x823A6BC0  18     0x823A6CC8  20
 *   0x823A6DD0  21     0x823A6ED8  22     0x823A6FE0   7     0x823A70D8   8
 *   0x823A71D0  11     0x823A72C8   5     0x823A73C0   4     0x823A7498  12
 * Rows for 19 and 20 are made for the losers of a tournament and not sent.
 */

/** Both halves of 0x823A46C8. */
void WriteExhibitionResult(void* gamer, bool isWinner, bool hasQuit) {
    static constexpr Leaderboard kLeaderboards[] = {
        {7, &GamerRecord::m_year},  {8, &GamerRecord::m_year}, {11, &GamerRecord::m_year},
        {5, &GamerRecord::m_week},  {4, &GamerRecord::m_week}, {12, &GamerRecord::m_week},
    };
    constexpr int kCount = 6;
    // Matches won, lost, percentage of won matches, quits
    static constexpr uint32_t kColumns[] = {0x20000019, 0x20000018, 0x2000001F, 0x20000020};

    Row<4> rows[kCount];
    rage::rlStatsRow* pointers[kCount];
    for (int i = 0; i < kCount; ++i) {
        const uint32_t percentage = WinPercentage(GetRecord(gamer).*kLeaderboards[i].m_period, isWinner);
        rows[i].Init(kLeaderboards[i].m_number, kColumns,
                     {isWinner ? 1 : 0, isWinner ? 0 : 1, percentage, hasQuit ? 1 : 0});
        pointers[i] = &rows[i];
    }
    WriteRows(gamer, pointers);
}

/**
 * The end of 0x823A1868, for kQuit, and
 *   WonWithFourPlayers   @ 0x823A0C68 | size: 0x310
 *   WonWithEightPlayers  @ 0x823A0F78 | size: 0x310
 *   Lost                 @ 0x823A1288 | size: 0x320
 */
void WriteTournamentResult(void* gamer, TournamentResult result) {
    // Tournaments won with four and eight players, lost, percentage of won ones, quits
    static constexpr uint32_t kColumns[] = {0x20000023, 0x20000024, 0x2000001C, 0x20000022, 0x20000021};
    static constexpr const char* kTexts[] = {
        "Writing 4P Win Stats for (%s) - WinPctYr=%d WinPctWk=%d",
        "Writing 8P Win Stats for (%s) - WinPctYr=%d WinPctWk=%d",
        "Writing Loser Stats for (%s) - WinPctYr=%d WinPctWk=%d",
        "WriteStats - (%s) New WinPctYr=%d WinPctWk=%d",
    };
    // Leaderboards for the year and for the week, by result
    static constexpr uint32_t kYear[] = {13, 15, 17, 17};
    static constexpr uint32_t kWeek[] = {14, 16, 18, 18};
    constexpr uint32_t kQuittersYear = 21, kQuittersWeek = 22;

    const GamerRecord& record = GetRecord(gamer);
    const char* name = GamerName(gamer);
    nop_8240E6D0("WriteStats - Gamer:%s - yrWin=%d yrLoss=%d wkWin=%d wkLoss=%d", name, record.m_year.m_wins,
                 record.m_year.m_losses, record.m_week.m_wins, record.m_week.m_losses);

    const bool hasQuit = result == TournamentResult::kQuit;
    const bool hasLost = hasQuit || result == TournamentResult::kLost;
    const uint32_t year = WinPercentage(record.m_year, !hasLost);
    const uint32_t week = WinPercentage(record.m_week, !hasLost);
    const int index = static_cast<int>(result);
    nop_8240E6D0(kTexts[index], name, year, week);

    const auto init = [=](Row<5>& row, uint32_t leaderboard, uint32_t percentage) {
        row.Init(leaderboard, kColumns,
                 {result == TournamentResult::kWonWithFourPlayers ? 1 : 0,
                  result == TournamentResult::kWonWithEightPlayers ? 1 : 0, hasLost ? 1 : 0, percentage,
                  hasQuit ? 1 : 0});
    };
    Row<5> rows[4];
    init(rows[0], kYear[index], year);
    if (!hasQuit) {
        init(rows[1], kWeek[index], week);
        WriteRows(gamer, {&rows[0], &rows[1]});
        return;
    }
    init(rows[1], kQuittersYear, year);
    init(rows[2], kWeek[index], week);
    init(rows[3], kQuittersWeek, week);
    WriteRows(gamer, {&rows[0], &rows[1], &rows[2], &rows[3]});
}

void WriteRelativeScore(rage::rlStatsWriter& writer, void* gamer, int32_t score, int32_t team) {
    writer.WriteRelativeScore(&Field<uint8_t>(GetSession(0), kSessionInfo), GamerId(gamer), score, team);
    nop_8240E6D0("Relative score for %s (peerIndex=%d) is %d", GamerName(gamer), team, score);
}

} // namespace pongnet
