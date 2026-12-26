/**
 * hud_match_results.cpp — the scores, and the pages after a game, a match and a tournament
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "hud_match.hpp"

#include <algorithm>
#include <cstring>

#include "game/data/gd_options_data.hpp"
#include "game/data/gd_stats_mgr.hpp"
#include "game/data/gd_unlock_mgr.hpp"
#include "game/match/pong_ladder.hpp"
#include "game/network/pong_live_manager.hpp"
#include "game/pong_controls.hpp"
#include "hud_match_internal.hpp"
#include "hud_tournament.hpp"
#include "game/data/gd_game_data.hpp"

using namespace hudMatch;
using rage::swfCONTEXT;
using rage::swfVALUE;

namespace {

constexpr int kMaxGames = 8;                // of a match that a MatchData has room for

/** Name of a variable for a player: that of the second one ends with "_2". */
const char* GetStatName(char (&buffer)[0x20], const char* name, int player) {
    return player == 0 ? rage_snprintf(buffer, sizeof(buffer), name)
                       : rage_snprintf(buffer, sizeof(buffer), "%s_2", name);
}

/** There is only room for four digits. */
void SetStat(swfCONTEXT* movie, const char* name, int player, int value) {
    constexpr int kLimit = 9999;
    const int32_t shown = std::min(std::max(value, -kLimit), kLimit);
    char buffer[0x20];
    movie->SetInt(GetStatName(buffer, name, player), shown);
}

/** A number of the page after a match that comes from the statistics of the match. */
struct MatchStat {
    const char* m_variable;
    int m_value;                    // of gdStatsMatch
    bool m_isOfOpponent;
};
const MatchStat kMatchStats[] = {
    {"longest_rally", gdStatsMatch::VALUE_LONGEST_RALLY, false},
    {"point_off_serves", gdStatsMatch::VALUE_SERVE_WINNERS, false},
    {"itz_shots", gdStatsMatch::VALUE_FOCUS_SHOTS, false},
    {"points_from_itz", gdStatsMatch::VALUE_FOCUS_SHOT_POINTS, false},
    {"returned_itz_shots", gdStatsMatch::VALUE_FOCUS_SHOTS_IN, false},
    {"forehand_shots", gdStatsMatch::VALUE_FOREHANDS, false},
    {"backhand_shots", gdStatsMatch::VALUE_BACKHANDS, false},
    {"points_off_forehand", gdStatsMatch::VALUE_FOREHAND_POINTS, false},
    {"points_off_backhand", gdStatsMatch::VALUE_BACKHAND_POINTS, false},
    {"points_from_topspin", gdStatsMatch::VALUE_POINTS_BY_SPIN, false},
    {"points_from_sidespin_rt", gdStatsMatch::VALUE_POINTS_BY_SPIN + 3, false},
    {"points_from_sidespin_lft", gdStatsMatch::VALUE_POINTS_BY_SPIN + 2, false},
    {"points_from_backspin", gdStatsMatch::VALUE_POINTS_BY_SPIN + 1, false},
    {"smash_points", gdStatsMatch::VALUE_SLAM_POINTS, false},
    {"smash_shots", gdStatsMatch::VALUE_SLAM_SHOTS, false},
    {"number_of_saves", gdStatsMatch::VALUE_STRETCHED_HITS, false},
    {"points_from_saves", gdStatsMatch::VALUE_STRETCHED_HIT_POINTS, false},
    {"largest_point_lead", gdStatsMatch::VALUE_POINT_LEAD_LOST, true},
    {"deuce_situations", gdStatsMatch::VALUE_DEUCES, false},
    {"aces", gdStatsMatch::VALUE_ACES, false},
};

/**
 * Fills the row of a player in a table of the movie: his points in each game, "-" for the games that
 * are not played, and the number of games he has won. Logs the row for the page after a game. Expanded inline in the
 * original.
 */
template <class Screen>
void SetScoreRow(Screen& screen, const swfVALUE& table, int player, int playedCount, int shownCount,
                 bool isLogged) {
    int32_t points[kMaxGames];
    std::memcpy(points, GetScore()->m_gamePoints[player == 0 ? 0 : 1],
                std::min(playedCount, kMaxGames) * sizeof(int32_t));

    if (isLogged) {
        rage_DebugLog("Score Row %d = ", player);
    }
    const int firstCell = player * hudTournament::kRowSize;
    for (int i = 0; i < shownCount; ++i) {
        screen.SetElement(table, firstCell + i, i < playedCount ? swfVALUE(points[i]) : hudTournament::MakeString("-"));
        if (isLogged) {
            if (i < playedCount) {
                rage_DebugLog(" %d ", points[i]);
            } else {
                rage_DebugLog(" - ");
            }
        }
    }
    const int32_t gamesWon = GetScore()->m_games[player == 0 ? 0 : 1];
    if (isLogged) {
        rage_DebugLog(" GamesWon=%d\n", gamesWon);
    }
    screen.SetElement(table, firstCell + hudTournament::kGamesPerMatch, swfVALUE(gamesWon));
}

bool IsLadderAtItsEnd() {
    return g_pTournamentData->m_currentMatch == g_pTournamentData->m_matchCount - 1;
}

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// Scores
// ─────────────────────────────────────────────────────────────────────────────

/** hudHUD::SetScore @ 0x822F2CA8 | size: 0xC0 */
void hudHUD::SetScore(int player, int points, bool isAnimated) {
    if (m_spectatorMode != SPECTATOR_NONE) {
        return;
    }
    GetFlashContext()->SetInt(player != 0 ? "player2Score" : "player1Score", points);
    if (isAnimated) {
        GetFlashContext()->SetInt(player != 0 ? "animateScoreB" : "animateScoreA", 1);
    }
}

/** hudHUD::SetGames @ 0x822F4E38 | size: 0xA8. The games each player has won. */
void hudHUD::SetGames(int games1, int games2) {
    MatchFlashLock lock(this);
    GetFlashContext()->SetArrayElement("iMatchScores", 0, swfVALUE(games1));
    GetFlashContext()->SetArrayElement("iMatchScores", 1, swfVALUE(games2));
}

/** hudHUD::SetGameWinner @ 0x822F2D68 | size: 0x90 */
void hudHUD::SetGameWinner(int player) {
    MatchFlashLock lock(this);
    GetFlashContext()->SetInt("iGameWinner", player);
}

/** hudHUD::SetMatchWinner @ 0x822F4618 | size: 0x150 */
void hudHUD::SetMatchWinner(int player) {
    MatchFlashLock lock(this);
    const bool isTournament = g_pGameData->m_gameType == gdGameData::GAME_TOURNAMENT_1P;
    const char* variable = "iMatchWinner";
    if (isTournament && IsLadderAtItsEnd()) {
        variable = "iCircuitWinner";
    } else if (isTournament && g_pTournamentData->IsTourneyFinal()) {
        variable = "iTournamentWinner";
    }
    GetFlashContext()->SetInt(variable, player);
}

/** hudHUD::SetServer @ 0x822F4768 | size: 0x1D0 */
void hudHUD::SetServer(int player) {
    m_server = player;
    MatchFlashLock lock(this);

    // Something special about the next point is told first.
    bool* reason = nullptr;
    const char* variable = nullptr;
    if (m_bGamePoint) {
        reason = &m_bGamePoint;
        variable = "iGamePoint";
    } else if (m_bMatchPoint) {
        reason = &m_bMatchPoint;
        variable = "iMatchPoint";
    } else if (m_bDeuce) {
        reason = &m_bDeuce;
        variable = "iDeuce";
    }
    if (reason != nullptr) {
        GetFlashContext()->SetInt(variable, 1);
        *reason = false;
    }
    GetFlashContext()->SetInt("iDelayServer", reason != nullptr ? 0 : -1);
    GetFlashContext()->SetInt("iCurrServer", player);
}

/** hudHUD::ShowNet @ 0x822F4EE0 | size: 0x90 */
void hudHUD::ShowNet() {
    MatchFlashLock lock(this);
    GetFlashContext()->SetInt("iNet", 1);
}

/** hudHUD::UpdateRound @ 0x822F9658 | size: 0x100 */
void hudHUD::UpdateRound(bool isDelayed) {
    constexpr int kDelay = 60;

    const int round = hudTournament::GetRoundRobin()->m_round;
    if (m_round != round) {
        m_round = round;
        m_roundDelay = isDelayed ? kDelay : 0;
    } else if (m_roundDelay > 0) {
        m_roundDelay = isDelayed ? m_roundDelay - 1 : 0;
    }
    if (m_roundDelay <= 0) {
        rage_snprintf(m_roundNumberText, sizeof(m_roundNumberText), "%s %d", m_roundText, m_round + 1);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Pages after a game, a match and a tournament
// ─────────────────────────────────────────────────────────────────────────────

/** Number of games with a place in the table. Expanded inline in the original. */
int hudHUD::GetGameColumnCount(int gamesPlayed) const {
    return g_pGameData->m_bTimedPoints ? std::max(gamesPlayed, 1) : g_pGameData->m_gamesToWin * 2 - 1;
}

/** hudHUD::UpdateScoreCard @ 0x822F76F8 | size: 0x2A0 */
void hudHUD::UpdateScoreCard() {
    MatchFlashLock lock(this);
    const int playedCount = GetScore()->GetPlayedGameCount();
    const int shownCount = GetGameColumnCount(playedCount);
    swfCONTEXT* const movie = GetFlashContext();
    movie->SetInt("currentGame", shownCount - 1);
    const bool isMatchOver = GetScore()->IsMatchOver();
    movie->SetInt("finalGame", isMatchOver ? 1 : 0);

    if (g_pLiveManager->IsLocalGamerWatching() && g_pGameData->m_gameType == gdGameData::GAME_NET_EXHIBITION) {
        movie->SetInt("maxGame", shownCount - 1);
        for (int i = 0; i < kPlayerCount; ++i) {
            SetScoreRow(*this, *movie->FindVariable("tourneyGame_scores0"), i, playedCount, shownCount, false);
        }
        movie->SetArrayElement("finalGames", 0, swfVALUE(isMatchOver ? 1 : 0));
    }
}

/** Who has won, and whose side is lit. Expanded inline in the original. */
void hudHUD::ShowWinnerText(swfCONTEXT* movie) {
    int32_t highlights[kPlayerCount] = {0, 0};
    if (m_winner >= 0) {
        char format[kTextSize];
        CopyLocalizedText("player_wins", format, sizeof(format));
        const char* const name = g_pGameData->IsOnlineMatch() ? m_gamertags[m_winner].m_name : m_playerNames[m_winner];
        rage_snprintf(m_winnerText, sizeof(m_winnerText), format, name);
        movie->SetString("t_player_wins", m_winnerText);
        highlights[m_winner] = 1;
    } else {
        highlights[0] = 1;
        highlights[1] = 1;
    }
    rage_DebugLog("Highlight[0] = %d, Highlight[1] = %d\n", highlights[0], highlights[1]);
    movie->SetInt("player1Highlight", highlights[0]);
    movie->SetInt("player2Highlight", highlights[1]);
}

/** hudHUD::ShowPostGame @ 0x822F2DF8 | size: 0x720 */
void hudHUD::ShowPostGame() {
    m_bPostGameDone = false;
    ShowMeters(false, false);
    m_bUnlocksShown = false;
    m_mode = MODE_POST_GAME;
    m_unlockController = -1;

    MatchFlashLock lock(this);
    swfCONTEXT* const movie = GetFlashContext();
    // The original takes an uninitialised number when the movie has no such variable.
    const swfVALUE* const duration = movie->FindVariable("iPostGameMsgDuration");
    m_skipDelay = duration != nullptr ? duration->ToFloat() : 0.0f;
    UpdateScoreCard();

    const int playedCount = GetScore()->GetPlayedGameCount();
    const int shownCount = GetGameColumnCount(playedCount);
    const bool isMatchOver = GetScore()->IsMatchOver();
    const bool isTourneyWon = isMatchOver && g_pGameData->m_gameType == gdGameData::GAME_TOURNAMENT_1P
                              && GetScore()->m_matchWinner == 0 && g_pTournamentData->IsTourneyFinal();
    rage_DebugLog("numGamesPlayed = %d, numVisibleGameScores = %d, matchOver = %s", playedCount, shownCount,
                  isMatchOver ? "true" : "false");

    movie->SetInt("showMedal", isTourneyWon ? 1 : 0);
    bool isLastTourney = false;
    if (isTourneyWon) {
        int32_t matchCount = 0;
        int32_t matchesWon = 0;
        int32_t tourney = 0;
        g_pTournamentData->GetProgress(matchCount, matchesWon, tourney);
        isLastTourney = tourney >= g_pTournamentData->GetTourneyCount() - 1;
    }
    movie->SetInt("final_tourney", isLastTourney ? 1 : 0);
    if (isTourneyWon) {
        movie->SetInt("currentCircuit", g_pOptionsData->m_values.m_difficulty + 1);
    }

    for (int i = 0; i < kPlayerCount; ++i) {
        if (isMatchOver && m_unlockController == -1 && IsHuman(i)) {
            const int controller = g_pInputDataMgr->m_playerControllers[i];
            if (g_pUnlockMgr->CountNewItems(controller) > 0) {
                m_unlockController = controller;
            }
        }
        SetScoreRow(*this, *movie->FindVariable("tourneyGame_scores"), i, playedCount, shownCount, true);
    }
    movie->SetInt("finalGame", isMatchOver ? 1 : 0);
    rage_DebugLog(isMatchOver ? "final\n" : "prelim\n");
    movie->SetInt("unlockedItems", m_unlockController >= 0 ? 1 : 0);
    movie->SetInt("iPostGameMsg", 0);
    if (m_spectatorMode == SPECTATOR_WATCHING) {
        m_savedResults = ReadVariable("showOnlineTourneyResults");
    }
    movie->SetInt("hideScorecards", 1);
    ShowWinnerText(movie);
}

/** hudHUD::ShowPostMatch @ 0x822F3518 | size: 0xE08 */
void hudHUD::ShowPostMatch() {
    constexpr float kDelay = 8.0f;

    m_bPostMatchDone = false;
    ShowMeters(false, false);
    m_postMatchDelay = kDelay;
    m_mode = MODE_POST_MATCH;

    MatchFlashLock lock(this);
    swfCONTEXT* const movie = GetFlashContext();
    const bool hasTwoHumans = GetHumanCount() > 1;
    const bool hasNames = hasTwoHumans || g_pGameData->IsOnlineMatch();
    movie->SetInt("CYCLE_SCORES", hasTwoHumans ? 1 : 0);
    movie->SetInt("CYCLE_NAMES", hasNames ? 1 : 0);

    for (int i = 0; i < kPlayerCount; ++i) {
        if (hasTwoHumans) {
            const gdStatsOfflineSession& session = *g_pStatsMgr->m_sessions[g_pInputDataMgr->m_playerControllers[i]];
            SetStat(movie, "matches_won", i, session.GetValue(0)->m_int);
        }
        SetStat(movie, "games_won", i, GetScore()->m_games[i]);
        for (const MatchStat& stat : kMatchStats) {
            const gdStatsMatch& match = *g_pStatsMgr->m_players[stat.m_isOfOpponent ? 1 - i : i].m_pMatch;
            SetStat(movie, stat.m_variable, i, match.GetValue(stat.m_value)->m_int);
        }
    }
    movie->SetInt("iPostMatchMsg", 0);
}

/** hudHUD::ShowPostTourney @ 0x822F4320 | size: 0x2F8 */
void hudHUD::ShowPostTourney(int winner) {
    m_tourneyWinner = winner;
    m_mode = MODE_POST_TOURNEY;
    m_bMovieStarted = false;

    MatchFlashLock lock(this);
    swfCONTEXT* const movie = GetFlashContext();
    movie->SetInt("iPostTourneyMsg", 0);
    if (IsLadderAtItsEnd()) {
        movie->SetInt("iPostTourneyShowMovie", 1);
        char name[kTextSize];
        CopyCharacterName(GetCharacter(m_tourneyWinner), name);
        char format[kLongTextSize];
        CopyLocalizedText("stxt_tourney_movie_overlay", format, sizeof(format));
        rage_snprintf(m_texts[LINE_TOURNEY_OVERLAY], kLongTextSize, format, name);
        movie->SetString("t_Endtourney_overlay", m_texts[LINE_TOURNEY_OVERLAY]);
    } else {
        movie->SetInt("iPostTourneyShowMovie", 0);
    }

    int32_t level = 0;
    int32_t type = 0;
    g_pTournamentData->GetTourney(level, type, -1);
    movie->SetInt("currentCircuit", g_pOptionsData->m_values.m_difficulty + 1);
    movie->SetInt("currentCircuitLevel", level);

    char circuitId[0x10];
    rage_snprintf(circuitId, sizeof(circuitId), "circuit_%d", g_pOptionsData->m_values.m_difficulty);
    CopyLocalizedText(circuitId, m_texts[LINE_CIRCUIT], kTextSize);
    movie->SetString("t_currentCircuit", m_texts[LINE_CIRCUIT]);

    char tourneyId[0x20];
    char tourney[kLongTextSize];
    char format[kLongTextSize];
    rage_snprintf(tourneyId, sizeof(tourneyId), "tourney_name_%d_%d", level, type);
    CopyLocalizedText(tourneyId, tourney, sizeof(tourney));
    CopyLocalizedText("tourney_win", format, sizeof(format));
    rage_snprintf(m_texts[LINE_TOURNEY_WON], kLongTextSize, format, tourney);
    movie->SetString("t_sub_iPostTourneyMsg", m_texts[LINE_TOURNEY_WON]);
}

/** hudHUD::ShowTourneyWinner @ 0x822F5538 | size: 0xF0 */
void hudHUD::ShowTourneyWinner(const char* name) {
    MatchFlashLock lock(this);
    GetFlashContext()->SetInt("iTourneyWinner", 1);
    CopyText(m_tourneyWinnerName, name, sizeof(m_tourneyWinnerName));
    GetFlashContext()->SetString("tournamentWinner", m_tourneyWinnerName);
}
