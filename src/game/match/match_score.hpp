#pragma once

#include <cstddef>
#include <cstdint>

/**
 * Points and games of the match being played, object at *0x825EAB2C.
 *
 * m_points and m_games hold one count per player. MatchDataSyncResponseMessage
 * copies the part from +0x04 to +0x6F, which the network code calls
 * netMatchState. All members are plain numbers, so the layout is the original.
 */
struct MatchScore {
    uint32_t m_unk00;
    int32_t m_points[2];        // +0x04  in the current game
    int32_t m_unk0C[2];         // +0x0C  one per player
    int32_t m_servesThisGame;   // +0x14
    int32_t m_unk18;            // +0x18
    int32_t m_games[2];         // +0x1C  won so far
    int32_t m_gamePoints[2][8]; // +0x24  points of each player in each game
    uint8_t m_unk64;            // +0x64  set: the game and the match count as over
    uint8_t m_unk65;            // +0x65
    uint8_t m_unk66;            // +0x66
    int32_t m_unk68;            // +0x68  a player index, or -1
    uint8_t m_unk6C;            // +0x6C  set once a point has been given
    uint8_t m_unk6D[0xB3];
    uint8_t m_bNoMessages;      // +0x120

    /** @ 0x82100CB8 | size: 0xAC — clears everything but m_points. */
    void Reset();
    /** @ 0x82100D68 | size: 0x68 — gives player 0 this many points and player 1 none. */
    void SetFirstPlayerPoints(int32_t points);
    /** @ 0x82100DD0 | size: 0x80 — sends the score to the other parts of the game. */
    void SendMessages() const;
    /** @ 0x82100E50 | size: 0x104 — copies a score with the players exchanged. `source` has the layout from +0x04 on. */
    void SetExchanged(const void* source);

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
    /** @ 0x821015F0 | size: 0x78 — the end of the match for the rules with m_unk0C set. */
    bool IsLastGameOver() const;
};
static_assert(offsetof(MatchScore, m_games) == 0x1C, "MatchScore layout");
static_assert(offsetof(MatchScore, m_unk68) == 0x68, "MatchScore layout");
static_assert(offsetof(MatchScore, m_bNoMessages) == 0x120, "MatchScore layout");

/**
 * gmLogicSinglesMatch::MidGame @ 0x8238C9F0 | size: 0xFC
 *
 * Whether this player has just been the first to reach the middle of the game:
 * 3, 4, 7 or 16 points for games to 5, 7, 11 or 21. The original takes the
 * match logic as a first argument and does not use it.
 */
bool IsMidGame(void* matchLogic, int player);
