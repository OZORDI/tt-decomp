/**
 * match_score.cpp — the score of a match and the rules that end a game
 */

#include "game/match/match_score.hpp"

#include "game/match/pong_message_ids.hpp"

extern void rage_debugLog(const void* fmt, ...);
extern void PostGameMessagef(int messageId, int targets, const char* format, ...);  // @ 0x8225E480 (was pg_E480)
void PostGameMessage(int messageId, int targets, int count, void* arguments);       // @ 0x8225E6E0
extern void* g_pGameData;           // @ 0x825EAB28  the match settings
extern void* g_pMatchData;          // @ 0x825EAB2C  the match score

namespace {

struct MatchSettingsView {
    uint8_t m_unk000[0x0C];
    uint8_t m_bTimedPoints;           // +0x0C  set: games do not count for the end of the match
    uint8_t m_unk00D[0x11F];
    int32_t m_pointsSetting;    // +0x12C  0: 5, 1: 7, 2: 11, 3: 21 points
    int32_t m_gamesSetting;     // +0x130
    uint8_t m_unk134[4];
    int32_t m_pointsToWin;      // +0x138
    int32_t m_gamesToWin;       // +0x13C
    int32_t m_servesPerTurn;    // +0x140
    int32_t m_leadToWin;        // +0x144
};
static_assert(offsetof(MatchSettingsView, m_leadToWin) == 0x144, "match settings layout");

const int kMaxPoints = 99;

constexpr int kSendNow = 0x40;
constexpr int kSendLater = 0x80;

const MatchSettingsView* GetSettings() {
    return static_cast<const MatchSettingsView*>(g_pGameData);
}

}  // namespace

/** MatchScore::Reset @ 0x82100CB8 | size: 0xAC */
void MatchScore::Reset() {
    for (int player = 0; player < 2; ++player) {
        m_totalPoints[player] = 0;
        m_games[player] = 0;
        for (int i = 0; i < kGameSlots; ++i) {
            m_gamePoints[player][i] = 0;
        }
    }
    m_servesThisGame = -1;
    m_rallyCount = 0;
    m_isForfeited = 0;
    m_isConnectionLost = 0;
    m_isTimeExpired = 0;
    m_matchWinner = -1;
    m_isPointOver = 0;

    if (!m_bNoMessages) {
        PostGameMessagef(msgGame::kSetGames, kSendLater, "ii", m_games[0], m_games[1]);
    }
}

/** MatchScore::SetFirstPlayerPoints @ 0x82100D68 | size: 0x68 */
void MatchScore::SetFirstPlayerPoints(int32_t points) {
    if (points == m_points[0] && m_points[1] == 0) {
        return;
    }
    m_points[0] = points;
    m_points[1] = 0;
    if (!m_bNoMessages) {
        PostGameMessagef(msgGame::kSetScores, kSendLater, "ii", points, 0);
    }
}

/** MatchScore::SendMessages @ 0x82100DD0 | size: 0x80 */
void MatchScore::SendMessages() const {
    PostGameMessagef(msgGame::kRallyCount, kSendNow, "i", m_rallyCount);
    PostGameMessagef(msgGame::kSetGames, kSendLater, "ii", m_games[0], m_games[1]);
    PostGameMessagef(msgGame::kSetScores, kSendLater, "ii", m_points[0], m_points[1]);
}

/** MatchScore::SetExchanged @ 0x82100E50 | size: 0x104 */
void MatchScore::SetExchanged(const void* source) {
    // Copied first: the source may be this score.
    int32_t values[27];
    for (int i = 0; i < 27; ++i) {
        values[i] = static_cast<const int32_t*>(source)[i];
    }

    for (int player = 0; player < 2; ++player) {
        const int other = 1 - player;
        m_points[player] = values[other];
        m_totalPoints[player] = values[2 + other];
        m_games[player] = values[6 + other];
        for (int i = 0; i < kGameSlots; ++i) {
            m_gamePoints[player][i] = values[8 + 8 * other + i];
        }
    }
    m_servesThisGame = values[4];
    m_rallyCount = values[5];

    const uint8_t* const flags = reinterpret_cast<const uint8_t*>(&values[24]);
    m_isForfeited = flags[0];
    m_isConnectionLost = flags[1];
    m_isTimeExpired = flags[2];
    m_matchWinner = values[25] == 0 ? 1 : values[25] == 1 ? 0 : values[25];
    m_isPointOver = reinterpret_cast<const uint8_t*>(&values[26])[0];

    if (!m_bNoMessages) {
        SendMessages();
    }
}

/** MatchScore::GetPlayedGameCount @ 0x82100F58 | size: 0xEC (was game_0F58) */
int MatchScore::GetPlayedGameCount() const {
    int count = 0;
    for (int i = 0; i < kGameSlots; ++i) {
        if (m_gamePoints[0][i] != 0 || m_gamePoints[1][i] != 0) {
            ++count;
        }
    }
    return count;
}

/** MatchScore::IsGameOver @ 0x82101048 | size: 0x94 */
bool MatchScore::IsGameOver() const {
    if (!m_isPointOver) {
        return false;
    }
    if (m_isForfeited) {
        return true;
    }

    const MatchSettingsView* const settings = GetSettings();
    for (int player = 0; player < 2; ++player) {
        const int32_t points = m_points[player];
        if (points >= settings->m_pointsToWin && points >= m_points[1 - player] + settings->m_leadToWin) {
            return true;
        }
    }
    if (m_points[0] >= kMaxPoints || m_points[1] >= kMaxPoints) {
        return true;
    }
    return settings->m_bTimedPoints && m_isTimeExpired;
}

/** MatchScore::IsMatchOver @ 0x821010E0 | size: 0x60 */
bool MatchScore::IsMatchOver() const {
    if (!m_isPointOver) {
        return false;
    }
    if (m_isForfeited) {
        return true;
    }
    const MatchSettingsView* const settings = GetSettings();
    if (settings->m_bTimedPoints) {
        return IsLastGameOver();
    }
    return m_games[0] >= settings->m_gamesToWin || m_games[1] >= settings->m_gamesToWin;
}

/** MatchScore::IsDeuce @ 0x82101140 | size: 0x58 */
bool MatchScore::IsDeuce() const {
    const MatchSettingsView* const settings = GetSettings();
    return m_points[0] == m_points[1] && settings->m_leadToWin > 1 && m_points[0] >= settings->m_pointsToWin - 1;
}

/** MatchScore::IsGamePoint @ 0x82101198 | size: 0x68 */
bool MatchScore::IsGamePoint() const {
    const MatchSettingsView* const settings = GetSettings();
    for (int player = 0; player < 2; ++player) {
        const int32_t points = m_points[player];
        if (points >= settings->m_pointsToWin - 1 &&
            points >= m_points[1 - player] + settings->m_leadToWin - 1) {
            return true;
        }
    }
    return false;
}

/** MatchScore::IsMatchPoint @ 0x82101200 | size: 0xA0 */
bool MatchScore::IsMatchPoint() const {
    const MatchSettingsView* const settings = GetSettings();
    if (settings->m_bTimedPoints || !IsGamePoint()) {
        return false;
    }
    // Only a player who is not behind can have the game point.
    const int32_t gamesBeforeLast = settings->m_gamesToWin - 1;
    return (m_points[0] >= m_points[1] && m_games[0] >= gamesBeforeLast) ||
           (m_points[1] >= m_points[0] && m_games[1] >= gamesBeforeLast);
}

/** MatchScore::IsServeChange @ 0x82101480 | size: 0x6C */
bool MatchScore::IsServeChange() const {
    const MatchSettingsView* const settings = GetSettings();
    const int32_t lastPoints = settings->m_pointsToWin - 1;
    return (m_points[0] + m_points[1]) % settings->m_servesPerTurn == 0 ||
           (m_points[0] >= lastPoints && m_points[1] >= lastPoints);
}

/** MatchScore::IsLastGameOver @ 0x821015F0 | size: 0x78 */
bool MatchScore::IsLastGameOver() const {
    if (IsGameOver() && (m_isTimeExpired || m_games[0] + m_games[1] >= kMaxGames)) {
        return true;
    }
    return m_isForfeited != 0;
}

/** MatchScore::EndGame @ 0x821012A0 | size: 0x1E0 */
void MatchScore::EndGame() {
    int32_t gameWinner = kNoWinner;
    const int32_t pointsToWin = GetSettings()->m_pointsToWin;
    if (m_points[0] <= m_points[1] && !m_isForfeited) {
        if (m_points[1] >= pointsToWin) {
            gameWinner = 1;
        }
    } else if (m_points[0] >= pointsToWin) {
        gameWinner = 0;
    }
    if (gameWinner != kNoWinner && !m_isForfeited) {
        ++m_games[gameWinner];
        if (!m_bNoMessages) {
            PostGameMessagef(msgGame::kSetGames, kSendLater, "ii", m_games[0], m_games[1]);
        }
    }

    if (IsMatchOver()) {
        int32_t matchWinner = gameWinner;
        if (m_isForfeited) {
            matchWinner = 0;
        } else if (GetSettings()->m_bTimedPoints) {
            matchWinner = !IsLastGameOver()           ? kNoWinner
                          : m_games[0] == m_games[1] ? kTie
                          : m_games[0] > m_games[1]  ? 0
                                                      : 1;
        }
        if (matchWinner != kNoWinner) {
            static const uint16_t kMessages[] = {msgGame::kMatchWinnerA, msgGame::kMatchWinnerB, msgGame::kMatchTie};
            m_matchWinner = matchWinner;
            if (!m_bNoMessages) {
                PostGameMessage(kMessages[matchWinner], kSendLater, 1, &gameWinner);
            }
            return;
        }
    }
    if (!m_bNoMessages) {
        PostGameMessage(gameWinner == 0 ? msgGame::kGameWinnerA : msgGame::kGameWinnerB, kSendLater, 0, nullptr);
    }
}

/** MatchScore::SumPoints @ 0x821014F0 | size: 0x100 */
void MatchScore::SumPoints() {
    for (int player = 0; player < 2; ++player) {
        m_totalPoints[player] = 0;
        for (int game = 0; game < kGameSlots; ++game) {
            m_totalPoints[player] += m_gamePoints[player][game];
        }
    }
}

/** IsMidGame @ 0x8238C9F0 | size: 0xFC */
bool IsMidGame(void*, int player) {
    static const int32_t kMiddlePoints[4] = {3, 4, 7, 16};

    int32_t middle = 7;
    const int32_t setting = GetSettings()->m_pointsSetting;
    if (setting >= 0 && setting < 4) {
        middle = kMiddlePoints[setting];
    } else {
        rage_debugLog("gmLogicSinglesMatch::MidGame(): Unknown PointsPerGame enum value = %d", setting);
    }

    if (player != 0 && player != 1) {
        return false;
    }
    const MatchScore* const score = static_cast<const MatchScore*>(g_pMatchData);
    return score->m_points[player] == middle && score->m_points[1 - player] < middle;
}

/** The name the network code calls SendMessages by. */
void pg_0DD0(void* score) {
    static_cast<MatchScore*>(score)->SendMessages();
}
