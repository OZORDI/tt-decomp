#pragma once

#include <cstddef>
#include <cstdint>

#include "rage/timer.hpp"

struct netMatchState;

/**
 * Points and games of the match being played, object at *0x825EAB2C. MatchData in the original.
 * [vtable @ 0x8203008C], 0x130 bytes
 *
 * m_points and m_games hold one count per player. MatchDataSyncResponseMessage
 * copies the part from +0x04 to +0x6F, which the network code calls
 * netMatchState.
 */
struct MatchScore {
    enum { kMaxGames = 7, kGameSlots = 8 };
    enum Winner : int32_t { kNoWinner = -1, kTie = 2 };     // otherwise the index of a player

    MatchScore();               // @ 0x82100B78
    virtual ~MatchScore() {}    // [0] @ 0x823083F8, shared code

    int32_t m_points[2] = {};       // +0x04  in the current game
    int32_t m_totalPoints[2] = {};  // +0x0C  in all games, see SumPoints
    int32_t m_servesThisGame = -1;  // +0x14
    int32_t m_rallyCount = 0;       // +0x18  hits of this rally
    int32_t m_games[2] = {};        // +0x1C  won so far
    int32_t m_gamePoints[2][kGameSlots] = {};   // +0x24  of each player, by game
    uint8_t m_isForfeited = 0;      // +0x64  set: the game and the match count as over
    uint8_t m_isConnectionLost = 0; // +0x65  why it is forfeited
    uint8_t m_isTimeExpired = 0;    // +0x66
    int32_t m_matchWinner = kNoWinner;  // +0x68
    uint8_t m_isPointOver = 0;      // +0x6C  set once a point has been given
    Timer   m_timer;                // +0x70  of a match with a time limit
    uint8_t m_bNoMessages = 0;      // +0x120
    int32_t m_hitter = 0;           // +0x124  the player who hits next, or has just hit
    int32_t m_server = 0;           // +0x128
    int32_t m_pointWinner = kNoWinner;  // +0x12C  of the point that has not been given yet

    /** @ 0x82100CB8 | size: 0xAC — clears everything but m_points. */
    void Reset();
    /** @ 0x82100D68 | size: 0x68 — gives player 0 this many points and player 1 none. */
    void SetFirstPlayerPoints(int32_t points);
    /** @ 0x82100DD0 | size: 0x80 — sends the score to the other parts of the game. */
    void SendMessages() const;
    /** @ 0x82100E50 | size: 0x104 — copies a score with the players exchanged. */
    void SetExchanged(const netMatchState* source);

    /** Games of the match in which there has been a point. @ 0x82100F58 | size: 0xEC */
    int GetPlayedGameCount() const;
    /** @ 0x82101048 | size: 0x94 */
    bool IsGameOver() const;
    /** @ 0x821010E0 | size: 0x60 */
    bool IsMatchOver() const;
    /** @ 0x82101140 | size: 0x58 — equal, and neither player can win with the next point. */
    bool IsDeuce() const;
    /** @ 0x82101198 | size: 0x68 — a player can win the game with the next point. */
    bool IsGamePoint() const;
    /** @ 0x82101200 | size: 0xA0 — a player can win the match with the next point. */
    bool IsMatchPoint() const;
    /** @ 0x82101480 | size: 0x6C — the other player serves next: after each point when both could win soon. */
    bool IsServeChange() const;
    /** @ 0x821012A0 | size: 0x1E0 — the end of a game: counts it and names the winner of the game or the match. */
    void EndGame();
    /** @ 0x821014F0 | size: 0x100 — computes m_totalPoints. */
    void SumPoints();
    /** @ 0x821015F0 | size: 0x78 — the end of the match for the rules with a time limit. */
    bool IsLastGameOver() const;
};

static_assert(offsetof(MatchScore, m_games) == 0x1C || sizeof(void*) != 4, "MatchScore layout");
static_assert(offsetof(MatchScore, m_matchWinner) == 0x68 || sizeof(void*) != 4, "MatchScore layout");
static_assert(offsetof(MatchScore, m_bNoMessages) == 0x120 || sizeof(void*) != 4, "MatchScore layout");
static_assert(sizeof(MatchScore) == 0x130 || sizeof(void*) != 4, "MatchScore layout");

/**
 * gmLogicSinglesMatch::MidGame @ 0x8238C9F0 | size: 0xFC
 *
 * Whether this player has just been the first to reach the middle of the game:
 * 3, 4, 7 or 16 points for games to 5, 7, 11 or 21. The original takes the
 * match logic as a first argument and does not use it.
 */
bool IsMidGame(void* matchLogic, int player);
