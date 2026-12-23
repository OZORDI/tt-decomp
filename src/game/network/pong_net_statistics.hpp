/**
 * pong_net_statistics.hpp — results that go to the leaderboards of Xbox Live
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "game/network/live_leaderboard.hpp"
#include "rage/network/rl_stats_writer.hpp"

class Gamer;

namespace pongnet {

/** Result of a match between two players. Every leaderboard gets all columns and ranks by one of them. */
struct ExhibitionStats : rage::rlStatsRow {
    explicit ExhibitionStats(live::Leaderboard leaderboard);
    void Set(bool hasWon, uint32_t winPercentage, bool hasQuit);

    live::ExhibitionRow m_row;   // +0x08
};

/**
 * The row of one leaderboard. The constructors:
 *   0x823A6FE0  year, wins      0x823A70D8  year, losses     0x823A71D0  year, quits
 *   0x823A72C8  week, wins      0x823A73C0  week, losses     0x823A7498  week, quits
 */
template <live::Leaderboard Board>
struct ExhibitionStatsFor : ExhibitionStats {
    ExhibitionStatsFor() : ExhibitionStats(Board) {}
};

/** How a tournament has ended for a player. */
enum class TournamentResult {
    kWonWithFourPlayers,
    kWonWithEightPlayers,
    kLost,
    kQuit,      // counts as lost, too
};

/** Result of a tournament. */
struct TournamentStats : rage::rlStatsRow {
    explicit TournamentStats(live::Leaderboard leaderboard);
    void Set(TournamentResult result, uint32_t winPercentage);

    live::TournamentRow m_row;   // +0x08
};

/**
 * The row of one leaderboard. The constructors:
 *   0x823A6590  year, wins with four      0x823A6698  week, wins with four
 *   0x823A67A0  year, wins with eight     0x823A68A8  week, wins with eight
 *   0x823A69B0  year, losses              0x823A6BC0  week, losses
 *   0x823A6AB8  year, leaderboard 19      0x823A6CC8  week, leaderboard 20
 *   0x823A6DD0  year, quits               0x823A6ED8  week, quits
 */
template <live::Leaderboard Board>
struct TournamentStatsFor : TournamentStats {
    TournamentStatsFor() : TournamentStats(Board) {}
};

/** Percentages of won matches or tournaments of a gamer, with the one that has just ended. */
uint32_t GetYearWinPercentage(const Gamer& gamer, bool hasWon);
uint32_t GetWeekWinPercentage(const Gamer& gamer, bool hasWon);

/** Sends rows for a player of the first session and waits for the end of it. Inlined in the original. */
void WriteRows(Gamer* gamer, rage::rlStatsRow* const* rows, int count);
template <int Count>
void WriteRows(Gamer* gamer, rage::rlStatsRow* const (&rows)[Count]) {
    WriteRows(gamer, rows, Count);
}

/** Writes the place that a player of the first session has reached. Update the writer until it is done. */
void WriteRelativeScore(rage::rlStatsWriter& writer, Gamer* gamer, int32_t score, int32_t team);

} // namespace pongnet
