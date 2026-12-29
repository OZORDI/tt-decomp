/**
 * pong_net_round_robin_data.hpp — matches, results and ranking of a tournament
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Everybody plays against everybody. All machines keep a copy of this data.
 */
#pragma once

#include "platform/platform.h"

#include <cstdint>

struct netRoundRobinData {
    static constexpr int kMaxPlayers = 8;
    static constexpr int kMaxRounds = 7;
    static constexpr int kMaxMatchesPerRound = kMaxPlayers / 2;
    static constexpr int kMaxMatches = kMaxRounds * kMaxMatchesPerRound;
    static constexpr int kMaxGames = 8;

    enum Result : uint8_t {
        kNoResult = 0,
        kWon = 1,
        kLost = 2,
        kTied = 3,
        kForfeited = 4,
    };

    struct Match {
        static constexpr uint8_t kIsFinished = 0x80;   // bits of m_flags
        static constexpr uint8_t kIsForfeited = 0x40;

        Match() { Reset(); }
        ~Match() {
            Reset();
            m_label[0] = '\0';
            m_index = -1;
        }

        /** The label and the index are left alone. @ 0x822110F8 */
        void Reset();
        bool IsFinished() const { return (m_flags & kIsFinished) != 0; }
        /** 0 or 1, -1 if the player does not play here. Inlined in the original. */
        int  FindSide(int player) const {
            if (m_players[0] == player) {
                return 0;
            }
            return m_players[1] == player ? 1 : -1;
        }
        /** @ 0x82211160 */
        void SetPoints(int player, const int32_t* points, int pointCount, int32_t gamesWon);

        /** @ 0x82211200 */
        void GetPoints(int player, int32_t (&points)[kMaxGames]) const;
        /** The games before the first one without points. @ 0x82211298 */
        int  GetGameCount() const;

        char    m_label[4];                 // +0x00  "round-match", for example "2-1"
        int8_t  m_index;                    // +0x04  0..27, -1 when unused
        int8_t  m_players[2];               // +0x05  -1 when unused
        uint8_t m_points[2][kMaxGames];     // +0x07  of both players in each game
        uint8_t m_gamesWon[2];              // +0x17
        uint8_t m_results[2];               // +0x19  a Result
        bool    m_isPlaceFree[2];           // +0x1B  until ArrangeMatches has found a player
        uint8_t m_flags;                    // +0x1D  the other bits are not initialised
    };

    struct Player {
        static constexpr uint8_t kHasQuit = 0x80;      // bit of m_flags

        Player() { Reset(); }
        ~Player() {
            Reset();
            m_index = -1;
        }

        void Reset();                       // inlined in the original
        /** The ranking goes by this value. */
        int  GetScore() const;              // inlined in the original
        /** Counts the result of a match. @ 0x82210F00 */
        void AddResult(const Match& match);

        int8_t  m_index;                    // +0x00  0..7, -1 when unused
        int8_t  m_match;                    // +0x01  in this round
        int8_t  m_rank;                     // +0x02  0 for the best; players may share a rank
        uint8_t m_winCount;                 // +0x03
        uint8_t m_lossCount;                // +0x04
        uint8_t m_tieCount;                 // +0x05
        uint8_t m_gamesWon;                 // +0x06
        uint8_t m_gamesLost;                // +0x07
        int8_t  m_quitOrder;                // +0x08  smaller for those who quit later
        uint8_t m_flags;                    // +0x09  the other bits are not initialised
    };

    netRoundRobinData();                    // @ 0x8220FC20
    ~netRoundRobinData();                   // @ 0x822100E0

    /** Forgets the matches and the results. @ 0x82210168 */
    void Reset();
    /** Chooses the players of all matches. The number of players and rounds must be set. @ 0x822103E0 */
    void ArrangeMatches();

    void SetWinner(int match, int player, const int32_t* points, int pointCount, int32_t gamesWon);   // @ 0x822106A8
    void SetLoser(int match, int player, const int32_t* points, int pointCount, int32_t gamesWon);    // @ 0x82210760
    void SetTied(int match, int player, const int32_t* points, int pointCount, int32_t gamesWon);     // @ 0x82210818
    /** The player has quit and forfeits the matches that are left. @ 0x822108D0 */
    void SetForfeited(int player);

    bool IsRoundFinished() const;           // @ 0x82210A88
    /** The last round has been played and counted. Inlined in the original. */
    bool IsFinished() const { return m_round == m_roundCount - 1 && m_isRoundCounted; }
    /** Counts the results of the round and goes to the next one. False if that is not possible. @ 0x82210AF0 */
    bool AdvanceRound();
    void UpdateRanks();                     // @ 0x82210C70
    /** Index of the winner, -1 for a tie or before the end. @ 0x82210E48 */
    int32_t GetWinner() const;
    /** Null if there is no such player. Inlined in the original. */
    const Player* FindPlayer(int index) const {
        for (int i = 0; i < m_playerCount; ++i) {
            if (m_players[i].m_index == index) {
                return &m_players[i];
            }
        }
        return nullptr;
    }

#if !TT_PLATFORM_XBOX360
    /** False if a number that another console has sent lies outside its array. Not part of the original game. */
    bool IsValid() const;
#endif

    Match* GetRound(int round) { return m_matches + round * kMaxMatchesPerRound; }

    Match   m_matches[kMaxMatches];         // +0x000
    Player  m_players[kMaxPlayers];         // +0x348
    int32_t m_playerCount = 4;              // +0x398
    int32_t m_roundCount = -1;              // +0x39C
    int32_t m_matchesPerRound = -1;         // +0x3A0
    int32_t m_round = -1;                   // +0x3A4
    bool    m_isRoundCounted;               // +0x3A8  not initialised
    int32_t m_nextQuitOrder = 9;            // +0x3AC

private:
    void AssignMatches(int round);          // @ 0x82210BF8
    void AwardForfeitedMatches(int round);  // @ 0x822105B8
    /** Common part of SetWinner, SetLoser and SetTied. */
    void SetResult(int match, int player, const int32_t* points, int32_t gamesWon, Result result);
};
static_assert(sizeof(netRoundRobinData) == 0x3B0, "wrong netRoundRobinData layout");
