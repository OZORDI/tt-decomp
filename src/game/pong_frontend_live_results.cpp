/**
 * pong_frontend_live_results.cpp — online part of the front end: the results after a match or a tournament
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The user can page through several screens. The first one shows the results of the players, the others the points
 * of the games.
 */

#include "pong_frontend_live_internal.hpp"

#include <algorithm>

#include "xam/input.h"
#include "game/camera/gd_timeline.hpp"
#include "game/data/gd_game_data.hpp"
#include "game/network/pong_live_manager.hpp"
#include "game/pong_controls.hpp"


using namespace frontendLive;
using hudTournament::FindGamer;

namespace {

constexpr const char* kPointsVariable = "tourneyGame_scores%d";     // the number of the match in its round
constexpr int kSideCount = 2;
constexpr int kSpectatorLines = 8;              // only the first spectators are shown
constexpr int kLineWidth = 8;                   // values of one player: the points of the games, then the games won
constexpr int kTotalColumn = kLineWidth - 1;

}  // namespace

/** pongFrontendLive::UpdateAfterMatch @ 0x82300308 | size: 0x3D8 */
void pongFrontendLive::UpdateAfterMatch() {
    if (m_hudJoinStep != HUDJOIN_NONE) {
        return;
    }

    int isInSpectatorList = 0;
    m_pMovie->ReadInt("GLOBAL_IN_SPECTATOR_LIST", &isInSpectatorList);
    int selection = 0;
    const netCachedPlayer* selected = nullptr;
    if (isInSpectatorList == 0) {
        m_pMovie->ReadInt("currentPostLobbySelection", &selection);
        if (selection >= 0 && selection < m_rows.m_count) {
            selected = m_rows.m_rows[selection].m_pPlayer;
        }
    } else {
        m_pMovie->ReadInt("currentSpectatorSelection", &selection);
        const int count = std::min<int>(g_pLiveManager->m_spectatorCache.m_count, kSpectatorLines);
        if (selection >= 0 && selection < count) {
            selected = &g_pLiveManager->m_spectatorCache.m_players[selection];
        }
    }

    if (WantsGamerCard()) {
        if (selected != nullptr) {
            ShowGamerCard(selected->m_gamer);
        }
    } else if (ReadBool("SHOW_PLAYER_REVIEW") && selected != nullptr) {
        if (!IsMenuGamer(selected->m_gamer)) {
            SetBool("SHOW_PLAYER_REVIEW", false);
            XShowPlayerReviewUI(static_cast<uint32_t>(g_pInputDataMgr->m_activeIndex), selected->m_gamer.m_id);
        } else {
            rage_DebugLog("Can't review yourself!!!");
        }
    }
    SetBool("SHOW_GAMER_TAG", false);
    SetBool("SHOW_PLAYER_REVIEW", false);

    for (int i = 0; i < m_rows.m_count; ++i) {
        const netCachedPlayer* const player = m_rows.m_rows[i].m_pPlayer;
        if (player == nullptr) {
            continue;
        }
        auto* const gamer =
            static_cast<pongLiveManager::Gamer*>(g_pLiveManager->GetSessionGamer(kMatchSession, player->m_sessionPlayer));
        if (player->m_character >= 0) {
            SetCharacterName(i, player->m_character);
        } else {
            m_characterNames[i][0] = '\0';
        }
        ShowConnection(i, gamer);
        ShowVoice(i, gamer);
    }
    ShowSpectators();

    if (isInSpectatorList == 0) {
        if (ReadInt("GLOBAL_POST_LOBBY_ROUND") == 0) {
            m_screen = WrapInclusive(m_screen + 1, 0, m_screenCount - 1);
            PopulatePostLobbyScreen(m_screen);
        } else if (ReadInt("GLOBAL_POST_LOBBY_ROUND") == 1) {
            m_screen = WrapInclusive(m_screen - 1, 0, m_screenCount - 1);
            PopulatePostLobbyScreen(m_screen);
        }
    }
    m_pMovie->SetInt("GLOBAL_POST_LOBBY_ROUND", -1);
}

/** pongFrontendLive::ShowSpectators @ 0x823006E0 | size: 0x168 */
void pongFrontendLive::ShowSpectators() {
    const int count = std::min<int>(g_pLiveManager->m_spectatorCache.m_count, kSpectatorLines);
    m_pMovie->SetInt("numberSpectatorsOnline", count);
    int ownLine = -1;
    if (count > 0) {
        for (int i = 0; i < kSpectatorLines; ++i) {
            const char* name = "";
            if (i < count) {
                const netCachedPlayer& spectator = g_pLiveManager->m_spectatorCache.m_players[i];
                name = spectator.m_name;
                if (IsMenuGamer(spectator.m_gamer)) {
                    ownLine = i;
                }
            }
            SetLine("onlineSpectatorTags", i, name);
        }
    }
    m_pMovie->SetInt("GLOBAL_SPECTATORS_ROW", ownLine);
}

/** pongFrontendLive::PrepareScreens @ 0x823033A0 | size: 0xE0 — chooses the screens that there will be */
void pongFrontendLive::PrepareScreens() {
    if (IsExhibition()) {
        m_screenCount = 2;
        m_screens[0].m_type = ResultScreen::EXHIBITION_RESULT;
        m_screens[1].m_type = ResultScreen::EXHIBITION_SCORE;
        return;
    }
    const int roundCount = GetTournament()->GetData().m_roundCount;
    m_screenCount = roundCount + 1;
    m_screens[0].m_type = ResultScreen::TOURNAMENT_RESULT;
    for (int i = 0; i < roundCount; ++i) {
        m_screens[i + 1].m_type = ResultScreen::TOURNAMENT_SCORE;
        m_screens[i + 1].m_round = i;
    }
}

/** pongFrontendLive::PopulatePostLobbyScreen @ 0x82303480 | size: 0x1E0; name from its debug text */
void pongFrontendLive::PopulatePostLobbyScreen(int screen) {
    rage_DebugLog("PopulatePostLobbyScreen %d", screen);
    const ResultScreen& shown = m_screens[screen];
    switch (shown.m_type) {
    case ResultScreen::EXHIBITION_RESULT:
        rage_DebugLog("PopulatePostLobbyScreen exhibition stats");
        ShowExhibitionResult(m_rows);
        break;
    case ResultScreen::TOURNAMENT_RESULT:
        rage_DebugLog("PopulatePostLobbyScreen tournament stats");
        ShowTournamentResult(m_rows);
        break;
    case ResultScreen::EXHIBITION_SCORE:
        rage_DebugLog("PopulatePostLobbyScreen exhibition scoreboard");
        ShowExhibitionScore(m_rows);
        break;
    case ResultScreen::TOURNAMENT_SCORE:
        rage_DebugLog("PopulatePostLobbyScreen tournament scoreboard round %d", shown.m_round);
        ShowTournamentScore(shown.m_round, m_rows);
        break;
    default:
        rage_DebugLog("PopulatePostLobbyScreen() screen %d is invalid type %d.", screen, shown.m_type);
        break;
    }

    int ownLine = -1;
    for (int i = 0; i < m_rows.m_count; ++i) {
        const netCachedPlayer* const player = m_rows.m_rows[i].m_pPlayer;
        if (player != nullptr && IsMenuGamer(player->m_gamer)) {
            ownLine = i;
            break;
        }
    }
    rage_DebugLog("PopulatePostLobbyScreen() -- GLOBAL_PLAYERS_ROW == %d", ownLine);
    m_pMovie->SetInt("GLOBAL_PLAYERS_ROW", ownLine);
}

/** pongFrontendLive::ShowExhibitionResult @ 0x82303660 | size: 0x408 — the winner is in the first line */
void pongFrontendLive::ShowExhibitionResult(RowList& rows) {
    m_pMovie->SetInt("GLOBAL_SHOW_SCORECARDS", 0);
    const int playerCount = GetPlayerCount();
    rows.m_count = playerCount;
    m_pMovie->SetInt("maxOnlineGames", playerCount);
    const MatchData& score = GetExhibition()->GetScore();
    m_pMovie->SetInt("GLOBAL_TOURNEY_STATUS", 0);

    Row& first = rows.m_rows[0];
    Row& second = rows.m_rows[1];
    if (score.m_matchWinner != MatchData::kNoWinner && score.m_matchWinner != MatchData::kTie) {
        const int winner = score.m_matchWinner == 0 ? 0 : 1;
        const int loser = 1 - winner;
        first.m_pPlayer = FindGamer(GetExhibition()->GetWinner());
        first.m_rank = 1;
        first.m_gamesWon = score.m_games[winner];
        first.m_gamesLost = score.m_games[loser];
        second.m_pPlayer = FindGamer(GetExhibition()->GetLoser());
        second.m_rank = 2;
        second.m_gamesWon = score.m_games[loser];
        second.m_gamesLost = score.m_games[winner];
    } else {
        first.m_pPlayer = FindGamer(0);
        first.m_rank = -1;
        second.m_pPlayer = FindGamer(1);
        second.m_rank = -1;
    }

    for (int i = 0; i < playerCount; ++i) {
        const Row& row = rows.m_rows[i];
        SetLine("gamerTags", i, row.m_pPlayer->m_name);
        if (row.m_rank > 0) {
            SetLine("online_RANK", i, row.m_rank);
            SetLine("online_GW", i, row.m_gamesWon);
            SetLine("online_GL", i, row.m_gamesLost);
        } else {
            SetLine("online_RANK", i, kNothing);
            SetLine("online_GW", i, kNothing);
            SetLine("online_GL", i, kNothing);
        }
    }
}

/** pongFrontendLive::ShowTournamentResult @ 0x82303A68 | size: 0x4F8 — in the order of the ranks after the last round */
void pongFrontendLive::ShowTournamentResult(RowList& rows) {
    m_pMovie->SetInt("GLOBAL_SHOW_SCORECARDS", 0);
    const int playerCount = GetPlayerCount();
    rows.m_count = playerCount;
    m_pMovie->SetInt("maxOnlineGames", playerCount);
    const netRoundRobinData& data = GetTournament()->GetData();
    m_pMovie->SetInt("GLOBAL_TOURNEY_STATUS", 0);

    const auto setCounts = [](Row& row, const netRoundRobinData::Player& player) {
        row.m_gamesWon = player.m_gamesWon;
        row.m_gamesLost = player.m_gamesLost;
        row.m_roundsWon = player.m_winCount;
        row.m_roundsLost = player.m_lossCount;
        row.m_roundsTied = player.m_tieCount;
    };
    if (data.IsFinished()) {
        int line = 0;
        for (int rank = 0; rank < playerCount; ++rank) {
            for (int i = 0; i < playerCount; ++i) {
                const netRoundRobinData::Player& player = *data.FindPlayer(i);
                if (player.m_rank != rank) {
                    continue;
                }
                Row& row = rows.m_rows[line++];
                row.m_pPlayer = FindGamer(i);
                row.m_rank = rank + 1;
                row.m_hasQuit = (player.m_flags & netRoundRobinData::Player::kHasQuit) != 0;
                setCounts(row, player);
            }
        }
    } else {
        for (int i = 0; i < playerCount; ++i) {
            const netRoundRobinData::Player& player = *data.FindPlayer(i);
            Row& row = rows.m_rows[i];
            row.m_pPlayer = FindGamer(i);
            row.m_rank = -1;
            setCounts(row, player);
        }
    }

    for (int i = 0; i < playerCount; ++i) {
        const Row& row = rows.m_rows[i];
        SetLine("gamerTags", i, row.m_pPlayer->m_name);
        if (row.m_rank > 0 && !row.m_hasQuit) {
            SetLine("online_RANK", i, row.m_rank);
            SetLine("online_RW", i, row.m_roundsWon);
            SetLine("online_RL", i, row.m_roundsLost);
            SetLine("online_RT", i, row.m_roundsTied);
            SetLine("online_GW", i, row.m_gamesWon);
            SetLine("online_GL", i, row.m_gamesLost);
            continue;
        }
        if (row.m_rank > 0) {
            SetLine("online_RANK", i, row.m_rank);
        } else {
            SetLine("online_RANK", i, kNothing);
        }
        SetLine("online_RW", i, kNothing);
        SetLine("online_RL", i, kNothing);
        SetLine("online_RT", i, kNothing);
        SetLine("online_GW", i, kNothing);
        SetLine("online_GL", i, kNothing);
    }
}

/** pongFrontendLive::ShowExhibitionScore @ 0x82303F60 | size: 0x370 — the points of all games, the host first */
void pongFrontendLive::ShowExhibitionScore(RowList& rows) {
    m_pMovie->SetInt("GLOBAL_SHOW_SCORECARDS", 1);
    const MatchData& score = GetExhibition()->GetScore();

    int32_t points[kSideCount][kLineWidth];
    int32_t gamesWon[kSideCount];
    const bool isHost = g_pGameData->m_bHost;
    for (int i = 0; i < kSideCount; ++i) {
        const int line = isHost ? i : 1 - i;
        for (int game = 0; game < kLineWidth; ++game) {
            points[line][game] = score.m_gamePoints[i][game];
        }
        gamesWon[line] = score.m_games[i];
    }

    char variable[kTextSize];
    rage_snprintf(variable, sizeof(variable), kPointsVariable, 0);
    const int gameCount = score.GetPlayedGameCount();
    for (int line = 0; line < kSideCount; ++line) {
        for (int game = 0; game < kLineWidth; ++game) {
            if (game < gameCount) {
                SetLine(variable, line * kLineWidth + game, points[line][game]);
            } else {
                SetLine(variable, line * kLineWidth + game, kNothing);
            }
        }
    }
    SetLine("finalGames", 0, static_cast<int32_t>(score.IsMatchOver()));
    for (int line = 0; line < kSideCount; ++line) {
        SetLine(variable, line * kLineWidth + kTotalColumn, gamesWon[line]);
    }

    const int playerCount = GetPlayerCount();
    rows.m_count = playerCount;
    for (int i = 0; i < playerCount; ++i) {
        rows.m_rows[i].m_pPlayer = FindGamer(i);
    }
    m_pMovie->SetString("t_round", "");
    m_pMovie->SetString("round_val", "");
    m_pMovie->SetInt("maxGame", g_maxGames[g_pGameData->m_gamesSetting] - 1);
}

/** pongFrontendLive::ShowTournamentScore @ 0x823042D0 | size: 0x3A8 — the points of the matches of a round */
void pongFrontendLive::ShowTournamentScore(int round, RowList& rows) {
    m_pMovie->SetInt("GLOBAL_SHOW_SCORECARDS", 1);
    const netRoundRobinData& data = GetTournament()->GetData();
    int maxGameCount = 1;
    rows.m_count = data.m_playerCount;

    int row = 0;
    for (int i = 0; i < data.m_matchesPerRound; ++i) {
        const netRoundRobinData::Match& match =
            data.m_matches[round * netRoundRobinData::kMaxMatchesPerRound + i];
        const int gameCount = match.GetGameCount();
        maxGameCount = std::max(maxGameCount, gameCount);

        int32_t points[kSideCount][netRoundRobinData::kMaxGames];
        int32_t gamesWon[kSideCount];
        for (int side = 0; side < kSideCount; ++side) {
            const int player = match.m_players[side];
            match.GetPoints(player, points[side]);
            gamesWon[side] = static_cast<int8_t>(match.m_gamesWon[match.FindSide(player)]);
            rows.m_rows[row].m_pPlayer = FindGamer(player);
            SetLine("tourneyList_4", row, rows.m_rows[row].m_pPlayer->m_name);
            ++row;
        }

        char variable[kTextSize];
        rage_snprintf(variable, sizeof(variable), kPointsVariable, i);
        SetLine("finalGames", i, static_cast<int32_t>(match.IsFinished()));
        for (int side = 0; side < kSideCount; ++side) {
            for (int game = 0; game < kTotalColumn; ++game) {
                if (game < gameCount) {
                    SetLine(variable, side * kLineWidth + game, points[side][game]);
                } else {
                    SetLine(variable, side * kLineWidth + game, kNothing);
                }
            }
        }
        for (int side = 0; side < kSideCount; ++side) {
            SetLine(variable, side * kLineWidth + kTotalColumn, gamesWon[side]);
        }
    }

    m_pMovie->SetInt("numTourneyGames", data.m_matchesPerRound);
    m_pMovie->SetString("t_round", g_liveTexts.m_round);
    m_pMovie->SetInt("round_val", round + 1);
    m_pMovie->SetInt("maxGame", maxGameCount - 1);
}
