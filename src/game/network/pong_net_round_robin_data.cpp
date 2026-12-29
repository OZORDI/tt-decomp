/**
 * pong_net_round_robin_data.cpp — matches, results and ranking of a tournament
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_net_round_robin_data.hpp"

#include "rage/debug_log.h"

#include <cstdio>
#include <cstring>
#include <initializer_list>

// ── Match ───────────────────────────────────────────────────────────────────

/** netRoundRobinData::Match::Reset @ 0x822110F8 | size: 0x64 */
void netRoundRobinData::Match::Reset() {
    for (int side = 0; side < 2; ++side) {
        m_players[side] = -1;
        std::memset(m_points[side], 0, sizeof(m_points[side]));
        m_gamesWon[side] = 0;
        m_results[side] = kNoResult;
        m_isPlaceFree[side] = true;
    }
    m_flags &= static_cast<uint8_t>(~(kIsFinished | kIsForfeited));
}

/**
 * netRoundRobinData::Match::SetPoints @ 0x82211160 | size: 0xA0
 *
 * The original writes in front of the arrays if the player does not play here.
 */
void netRoundRobinData::Match::SetPoints(int player, const int32_t* points, int /*pointCount*/, int32_t gamesWon) {
    const int side = FindSide(player);
    if (side < 0) {
        return;
    }
    for (int game = 0; game < kMaxGames; ++game) {
        m_points[side][game] = static_cast<uint8_t>(points[game]);
    }
    m_gamesWon[side] = static_cast<uint8_t>(gamesWon);
}

// ── Player ──────────────────────────────────────────────────────────────────

void netRoundRobinData::Player::Reset() {
    m_match = -1;
    m_rank = -1;
    m_winCount = 0;
    m_lossCount = 0;
    m_tieCount = 0;
    m_gamesWon = 0;
    m_gamesLost = 0;
    m_quitOrder = 0;
    m_flags &= static_cast<uint8_t>(~kHasQuit);
}

int netRoundRobinData::Player::GetScore() const {
    return (m_flags & kHasQuit) != 0 ? -m_quitOrder : m_winCount * 2 + m_tieCount;
}

/** netRoundRobinData::Player::AddResult @ 0x82210F00 | size: 0x204 */
void netRoundRobinData::Player::AddResult(const Match& match) {
    const int side = match.FindSide(m_index);
    if (side < 0) {
        return;   // the original counts what stands in front of the arrays
    }
    const int other = match.m_players[0] != m_index ? 0 : 1;
    m_gamesWon = static_cast<uint8_t>(m_gamesWon + match.m_gamesWon[side]);
    m_gamesLost = static_cast<uint8_t>(m_gamesLost + match.m_gamesWon[other]);

    const uint8_t result = match.m_results[side];
    if (result == kWon) {
        ++m_winCount;
    } else if (result == kLost || result == kForfeited) {
        ++m_lossCount;
    } else if (match.m_results[0] == kTied || match.m_results[1] == kTied) {
        ++m_tieCount;
    }
}

// ── netRoundRobinData ───────────────────────────────────────────────────────

/** netRoundRobinData::Match::GetPoints @ 0x82211200 | size: 0x98 */
void netRoundRobinData::Match::GetPoints(int player, int32_t (&points)[kMaxGames]) const {
    const uint8_t* const own = m_points[FindSide(player)];
    for (int game = 0; game < kMaxGames; ++game) {
        points[game] = static_cast<int8_t>(own[game]);
    }
}

/** netRoundRobinData::Match::GetGameCount @ 0x82211298 | size: 0x68 */
int netRoundRobinData::Match::GetGameCount() const {
    int count = 0;
    for (int game = 0; game < kMaxGames; ++game) {
        if (static_cast<int8_t>(m_points[0][game]) <= 0 && static_cast<int8_t>(m_points[1][game]) <= 0) {
            break;
        }
        ++count;
    }
    return count;
}

/** netRoundRobinData::netRoundRobinData @ 0x8220FC20 | size: 0x4BC */
netRoundRobinData::netRoundRobinData() {
    int index = 0;
    for (int round = 0; round < kMaxRounds; ++round) {
        for (int match = 0; match < kMaxMatchesPerRound; ++match) {
            Match& entry = m_matches[index];
            char label[8];
            std::snprintf(label, sizeof(label), "%d-%d", round, match);
            entry.Reset();
            int length = 0;
            while (length < 3 && label[length] != '\0') {
                entry.m_label[length] = label[length];
                ++length;
            }
            entry.m_label[length] = '\0';
            entry.m_index = static_cast<int8_t>(index);
            ++index;
        }
    }
    for (int player = 0; player < kMaxPlayers; ++player) {
        m_players[player].m_index = static_cast<int8_t>(player);
        m_players[player].Reset();
    }
}

/** The players and the matches clear themselves. @ 0x822100E0 | size: 0x88 */
netRoundRobinData::~netRoundRobinData() = default;

/** netRoundRobinData::Reset @ 0x82210168 | size: 0x274 */
void netRoundRobinData::Reset() {
    m_roundCount = 0;
    m_playerCount = 0;
    m_matchesPerRound = 0;
    m_round = 0;
    m_isRoundCounted = false;
    m_nextQuitOrder = 9;
    for (Match& match : m_matches) {
        match.Reset();
    }
    for (Player& player : m_players) {
        player.Reset();
    }
}

/**
 * netRoundRobinData::ArrangeMatches @ 0x822103E0 | size: 0x1D8
 *
 * In each round every player gets the first opponent that is free and that he has not met.
 */
void netRoundRobinData::ArrangeMatches() {
    uint32_t opponents[kMaxPlayers] = {};   // a bit for each player
    int matchCounts[kMaxPlayers] = {};
    for (int round = 0; round < m_roundCount; ++round) {
        Match* match = GetRound(round);
        for (int player = 0; player < m_playerCount; ++player) {
            if (matchCounts[player] > round) {
                continue;
            }
            for (int opponent = 0; opponent < m_playerCount; ++opponent) {
                if (opponent == player || matchCounts[opponent] > round ||
                    (opponents[player] >> opponent & 1) != 0) {
                    continue;
                }
                ++matchCounts[player];
                ++matchCounts[opponent];
                opponents[player] |= 1u << opponent;
                opponents[opponent] |= 1u << player;
                for (const int newPlayer : {player, opponent}) {
                    for (int side = 0; side < 2; ++side) {
                        if (match->m_isPlaceFree[side]) {
                            match->m_players[side] = static_cast<int8_t>(newPlayer);
                            match->m_isPlaceFree[side] = false;
                            break;
                        }
                    }
                }
                ++match;
                break;
            }
        }
    }
    AssignMatches(0);
}

/** netRoundRobinData::AssignMatches @ 0x82210BF8 | size: 0x74. Tells the players their matches. */
void netRoundRobinData::AssignMatches(int round) {
    const Match* match = GetRound(round);
    for (int i = 0; i < m_matchesPerRound; ++i, ++match) {
        for (const int8_t player : match->m_players) {
            m_players[player].m_match = match->m_index;
        }
    }
}

/**
 * netRoundRobinData::AwardForfeitedMatches @ 0x822105B8 | size: 0xEC
 *
 * Who is left in a match that cannot take place has won it.
 */
void netRoundRobinData::AwardForfeitedMatches(int round) {
    Match* match = GetRound(round);
    for (int i = 0; i < m_matchesPerRound; ++i, ++match) {
        if ((match->m_flags & Match::kIsForfeited) == 0) {
            continue;
        }
        for (const int8_t player : match->m_players) {
            const int side = match->FindSide(player);
            if (match->m_results[side] != kForfeited) {
                match->m_results[side] = kWon;
            }
        }
    }
}

void netRoundRobinData::SetResult(int match, int player, const int32_t* points, int32_t gamesWon, Result result) {
    Match& entry = m_matches[match];
    entry.SetPoints(player, points, kMaxGames, gamesWon);
    const int side = entry.FindSide(player);
    if (side >= 0) {   // not checked in the original
        entry.m_results[side] = result;
    }
    entry.m_flags |= Match::kIsFinished;
}

/** netRoundRobinData::SetWinner @ 0x822106A8 | size: 0xB8 */
void netRoundRobinData::SetWinner(int match, int player, const int32_t* points, int /*pointCount*/, int32_t gamesWon) {
    rage_DebugLog("match %s winner = %d", m_matches[match].m_label, player);
    SetResult(match, player, points, gamesWon, kWon);
}

/** netRoundRobinData::SetLoser @ 0x82210760 | size: 0xB8 */
void netRoundRobinData::SetLoser(int match, int player, const int32_t* points, int /*pointCount*/, int32_t gamesWon) {
    rage_DebugLog("match %s loser = %d", m_matches[match].m_label, player);
    SetResult(match, player, points, gamesWon, kLost);
}

/** netRoundRobinData::SetTied @ 0x82210818 | size: 0xB8 */
void netRoundRobinData::SetTied(int match, int player, const int32_t* points, int /*pointCount*/, int32_t gamesWon) {
    rage_DebugLog("match %s tied = %d", m_matches[match].m_label, player);
    SetResult(match, player, points, gamesWon, kTied);
}

/** netRoundRobinData::SetForfeited @ 0x822108D0 | size: 0x1B4 */
void netRoundRobinData::SetForfeited(int player) {
    constexpr uint8_t kOver = Match::kIsFinished | Match::kIsForfeited;
    m_players[player].m_quitOrder = static_cast<int8_t>(m_nextQuitOrder--);
    m_players[player].m_flags |= Player::kHasQuit;

    for (int round = m_round + 1; round < m_roundCount; ++round) {
        Match* match = GetRound(round);
        for (int i = 0; i < m_matchesPerRound; ++i, ++match) {
            const int side = match->FindSide(player);
            if (side >= 0) {
                match->m_flags |= kOver;
                match->m_results[side] = kForfeited;
            }
        }
    }

    Match& match = m_matches[m_players[player].m_match];
    const int side = match.FindSide(player);
    if (side >= 0) {
        match.m_results[side] = kForfeited;
    }
    if (match.m_results[0] == kForfeited && match.m_results[1] == kForfeited) {
        match.m_flags |= kOver;
    }
}

#if !TT_PLATFORM_XBOX360
bool netRoundRobinData::IsValid() const {
    const auto isPlayer = [](int number) { return number >= -1 && number < kMaxPlayers; };
    const auto isMatch = [](int number) { return number >= -1 && number < kMaxMatches; };
    for (const Match& match : m_matches) {
        if (!isMatch(match.m_index) || !isPlayer(match.m_players[0]) || !isPlayer(match.m_players[1]) ||
            std::memchr(match.m_label, '\0', sizeof(match.m_label)) == nullptr) {
            return false;
        }
    }
    for (const Player& player : m_players) {
        if (!isPlayer(player.m_index) || !isMatch(player.m_match) || !isPlayer(player.m_rank)) {
            return false;
        }
    }
    return m_playerCount >= 0 && m_playerCount <= kMaxPlayers && m_roundCount >= -1 && m_roundCount <= kMaxRounds &&
           m_matchesPerRound >= -1 && m_matchesPerRound <= kMaxMatchesPerRound && m_round >= (m_matchesPerRound > 0 ? 0 : -1) &&
           m_round < kMaxRounds;
}
#endif

/** netRoundRobinData::IsRoundFinished @ 0x82210A88 | size: 0x68 */
bool netRoundRobinData::IsRoundFinished() const {
    const Match* match = m_matches + m_round * kMaxMatchesPerRound;
    for (int i = 0; i < m_matchesPerRound; ++i, ++match) {
        if (!match->IsFinished()) {
            return false;
        }
    }
    return true;
}

/** netRoundRobinData::AdvanceRound @ 0x82210AF0 | size: 0x108 */
bool netRoundRobinData::AdvanceRound() {
    if (!IsRoundFinished()) {
        rage_DebugLog("Tried to advance to next round before round %d was complete!", m_round);
        return false;
    }
    if (!m_isRoundCounted) {
        m_isRoundCounted = true;
        for (int i = 0; i < m_playerCount; ++i) {
            m_players[i].AddResult(m_matches[m_players[i].m_match]);
        }
        UpdateRanks();
    }
    if (m_round >= m_roundCount - 1) {
        return false;
    }
    ++m_round;
    AssignMatches(m_round);
    AwardForfeitedMatches(m_round);
    m_isRoundCounted = false;
    return true;
}

/** netRoundRobinData::UpdateRanks @ 0x82210C70 | size: 0x1D4 */
void netRoundRobinData::UpdateRanks() {
    Player* order[kMaxPlayers];
    int count = 0;
    for (; count < m_playerCount; ++count) {
        Player* player = &m_players[count];
        int position = 0;
        while (position < count && player->GetScore() <= order[position]->GetScore()) {
            ++position;
        }
        for (int i = count; i > position; --i) {
            order[i] = order[i - 1];
        }
        order[position] = player;
    }

    int rank = 0;
    int score = -1;
    for (int i = 0; i < count; ++i) {
        if (order[i]->GetScore() != score) {
            rank = i;
            score = order[i]->GetScore();
        }
        order[i]->m_rank = static_cast<int8_t>(rank);
    }
}

/** netRoundRobinData::GetWinner @ 0x82210E48 | size: 0xB8 */
int32_t netRoundRobinData::GetWinner() const {
    if (!IsFinished()) {
        return -1;
    }
    const Player* winner = nullptr;
    for (int i = 0; i < m_playerCount; ++i) {
        if (m_players[i].m_rank != 0) {
            continue;
        }
        if (winner != nullptr) {
            return -1;
        }
        winner = &m_players[i];
    }
    return winner != nullptr ? winner->m_index : -1;
}
