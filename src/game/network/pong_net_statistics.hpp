/**
 * pong_net_statistics.hpp — results that go to the leaderboards of Xbox Live
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "rage/network/rl_stats_writer.hpp"

class Gamer;

namespace pongnet {

/** Writer of the session manager for the leaderboards. */
rage::rlStatsWriter& GetStatsWriter();

/** Writes the result of an exhibition match for one player and waits for the end of it. */
void WriteExhibitionResult(Gamer* gamer, bool isWinner, bool hasQuit);

/** Results of a tournament. */
enum class TournamentResult {
    kWonWithFourPlayers,
    kWonWithEightPlayers,
    kLost,
    kQuit,
};
void WriteTournamentResult(Gamer* gamer, TournamentResult result);

/** Writes the place that a player of the first session has reached. Update the writer until it is done. */
void WriteRelativeScore(rage::rlStatsWriter& writer, Gamer* gamer, int32_t score, int32_t team);

} // namespace pongnet
