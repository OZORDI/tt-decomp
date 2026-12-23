/**
 * hud_loading_pages.cpp — the pages of the loading screen for tournaments
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "hud_loading.hpp"

#include <algorithm>
#include <cstdio>

#include "game/data/gd_char_data.hpp"
#include "game/data/gd_cr_data.hpp"
#include "game/data/gd_game_data.hpp"
#include "game/data/gd_options_data.hpp"
#include "game/data/gd_unlock_internal.hpp"
#include "game/match/pong_ladder.hpp"
#include "game/network/pong_net_round_robin_data.hpp"
#include "hud_internal.hpp"

extern void* g_pPongNet;                            // @ 0x8271A328
extern "C" uint8_t lbl_825E0AFC[];                  // type descriptor of PongNetGameModeCoordinator
extern "C" uint8_t lbl_825E0B54[];                  // type descriptor of PongNetRoundRobinCoordinator

extern bool pongLiveManager_2BA8(void* manager);    // @ 0x823B2BA8  the gamer only watches
/** Whether a gamer is still in a session. @ 0x823B2810 */
extern bool PongNetRoundRobinCoordinator_2810_g(void* manager, int session, int player);
// @ 0x82430978 — __RTDynamicCast, see net_io_dynamic_cast.cpp
void* rlEvent_Init(void* object, int sourceOffset, void* sourceType, void* targetType, int isReference);

namespace {

const int kGamesPerMatch = 7;               // that the movie can show
const int kRowSize = kGamesPerMatch + 1;    // of the scores; the last column is for the games won
const char* const kQuitter = "Quitter";     // for a gamer who has left
const int kSessionMatch = 0;
const int kSessionWatchers = 1;

struct NetView {
    struct Session {
        uint8_t m_unk00[0x2C];
        void* m_pCoordinator;               // +0x2C  a PongNetGameModeCoordinator
    };

    uint8_t m_unk00[8];
    Session* m_pSession;                    // +0x08
};

struct RoundRobinView {
    uint8_t m_unk00[0x54];
    netRoundRobinData* m_pTournament;       // +0x54
};

netRoundRobinData* GetRoundRobin() {
    void* const coordinator = static_cast<const NetView*>(g_pPongNet)->m_pSession->m_pCoordinator;
    return static_cast<RoundRobinView*>(rlEvent_Init(coordinator, 0, lbl_825E0AFC, lbl_825E0B54, 0))->m_pTournament;
}

const netCachedPlayer* FindGamer(int player) {
    const netPlayerCache& gamers = g_pLiveManager->m_gamerCache;
    for (int i = 0; i < gamers.m_playerCount; ++i) {
        if (gamers.m_players[i].m_unk28 == player) {
            return &gamers.m_players[i];
        }
    }
    return nullptr;
}

/** Copies a text that may be too long. */
void CopyText(char* target, const char* source, int size) {
    for (int left = size - 1; left > 0 && *source != '\0'; --left) {
        *target++ = *source++;
    }
    *target = '\0';
}

rage::swfVALUE MakeString(const char* text) {
    rage::swfVALUE value;
    value.m_string = text;
    value.m_type = rage::SWF_VALUE_STRING;
    return value;
}

}  // namespace

/** hudLoadingScreen::SetUpTournament @ 0x8231CD60 | size: 0x5A0 */
void hudLoadingScreen::SetUpTournament() {
    const pongLadder* const ladder = g_pTournamentData;
    int32_t level = 0;
    int32_t type = 0;
    const gdDifficultyLadder* const matches = ladder->GetLadder();
    if (const gdLadderMatch* const match = matches->m_matches[ladder->m_currentMatch]) {
        level = match->m_tourneyLevel;
        type = match->m_tourneyType;
    }
    const int32_t currentLevel = level;
    const int32_t currentType = type;

    int32_t matchCount = 0;
    int32_t matchesWon = 0;
    int32_t tourney = 0;
    ladder->GetProgress(matchCount, matchesWon, tourney);
    const int tourneyCount = ladder->GetTourneyCount();
    const bool isLastTourney = tourney >= tourneyCount - 1;
    const bool isFirstMatch = ladder->m_currentMatch <= 0 ||
                              matches->m_matches[ladder->m_currentMatch - 1]->m_tourneyLevel !=
                                  matches->m_matches[ladder->m_currentMatch]->m_tourneyLevel;

    rage::swfCONTEXT* const movie = GetFlashContext();
    movie->SetInt("LOADING_TYPE", 2);
    movie->SetInt("numberofMatches", matchCount);
    movie->SetInt("skipWelcomescreen", isFirstMatch ? 0 : 1);
    movie->SetInt("matchesWon", matchesWon);
    movie->SetInt("circuitMatchesWon", ladder->m_currentMatch);
    movie->SetInt("final_tourney", isLastTourney ? 1 : 0);
    movie->SetInt("currentCircuit", g_pOptionsData->m_values.m_difficulty + 1);
    const int player = g_pGameData->m_controlModes[1] == gdGameData::CONTROL_HUMAN ? 1 : 0;
    movie->SetInt("playerFlag", g_pGameData->m_players[player].m_character);
    SetLocalizedText(movie, "t_tournament_heading",
                     ladder->m_currentMatch > 0 ? "stxt_tournament_heading" : "stxt_first_tourney_heading",
                     m_tournamentHeading);

    const int ladderMatchCount = g_pTournamentData->m_matchCount;
    for (int i = 0; i < ladderMatchCount; ++i) {
        movie->SetArrayElement("flagList", i, rage::swfVALUE(g_pTournamentData->GetMatch(i).m_opponent));
    }

    char stringId[0x20];
    snprintf(stringId, sizeof(stringId), "circuit_%d", g_pOptionsData->m_values.m_difficulty);
    SetLocalizedText(movie, "t_currentCircuit", stringId, m_circuitText);

    char tourneyId[0x20];
    char tourneyName[0x40];
    snprintf(tourneyId, sizeof(tourneyId), "tourney_name_%d_%d", currentLevel, currentType);
    CopyLocalizedText(tourneyId, tourneyName, sizeof(tourneyName));
    snprintf(m_matchInfo, sizeof(m_matchInfo), tourneyName);
    char welcome[0x40];
    CopyLocalizedText("tourney_welcome", welcome, sizeof(welcome));
    snprintf(m_welcomeText, sizeof(m_welcomeText), welcome, tourneyName);
    movie->SetString("t_currentCircuitLevel_sub", m_welcomeText);

    movie->SetInt("currentCircuitLevel", currentLevel);
    const rage::swfVALUE* const tourneyNames = movie->FindVariable("circuitLevel");
    movie->SetInt("numberofTournaments", tourneyCount);

    const int opponent = g_pTournamentData->GetMatch(g_pTournamentData->m_currentMatch).m_opponent;
    snprintf(stringId, sizeof(stringId), "name_%s", g_pCharDataMgr->m_ppCharacters[opponent]->m_pCreature->m_modelNames[0][0]);
    char opponentName[0x40];
    CopyLocalizedText(stringId, opponentName, sizeof(opponentName));
    char nextOpponent[0x40];
    CopyLocalizedText("next_opponent", nextOpponent, sizeof(nextOpponent));
    snprintf(m_nextOpponentText, sizeof(m_nextOpponentText), nextOpponent, opponentName);
    movie->SetString("t_nextopponent", m_nextOpponentText);

    for (int i = 0; i < tourneyCount; ++i) {
        g_pTournamentData->GetTourney(level, type, i);
        snprintf(tourneyId, sizeof(tourneyId), "tourney_name_%d_%d", level, type);
        CopyLocalizedText(tourneyId, m_tourneyNames[i], sizeof(m_tourneyNames[i]));
        SetElement(*tourneyNames, i, MakeString(m_tourneyNames[i]));
    }
}

/** hudLoadingScreen::SetUpRoundRobin @ 0x8231D300 | size: 0x958 */
void hudLoadingScreen::SetUpRoundRobin() {
    rage::swfCONTEXT* const movie = GetFlashContext();
    const netRoundRobinData* const tournament = GetRoundRobin();
    const int session = pongLiveManager_2BA8(g_pLiveManager) ? kSessionWatchers : kSessionMatch;
    const int round = tournament->m_round;
    const int playerCount = tournament->m_playerCount;
    movie->SetInt("LOADING_TYPE", round != 0 ? 4 : 3);
    movie->SetInt("numTourneyGames", playerCount);

    for (int i = 0; i < playerCount; ++i) {
        if (const netCachedPlayer* const gamer = FindGamer(i)) {
            CopyText(m_gamerNames[i], gamer->m_name, kNameSize);
            char stringId[0x20];
            snprintf(stringId, sizeof(stringId), "name_%s",
                     g_pCharDataMgr->m_ppCharacters[gamer->m_character]->m_pCreature->m_modelNames[0][0]);
            CopyLocalizedText(stringId, m_gamerCharacters[i], kNameSize);
        } else {
            CopyText(m_gamerNames[i], kQuitter, kNameSize);
            CopyText(m_gamerCharacters[i], kQuitter, kNameSize);
        }
    }

    if (round > 0) {
        char results[0x40];
        CopyLocalizedText("stxt_roundrobin_round_results", results, sizeof(results));
        snprintf(m_roundResultsText, sizeof(m_roundResultsText) - 1, results, round);
        movie->SetString("t_round_results", m_roundResultsText);

        int mostGames = 1;
        for (int i = 0; i < tournament->m_matchesPerRound; ++i) {
            const netRoundRobinData::Match& match =
                tournament->m_matches[(round - 1) * netRoundRobinData::kMaxMatchesPerRound + i];
            int32_t scores[2][netRoundRobinData::kMaxGames];
            int32_t gamesWon[2];
            for (int side = 0; side < 2; ++side) {
                const int player = match.m_players[side];
                match.GetPoints(player, scores[side]);
                gamesWon[side] = match.m_gamesWon[match.FindSide(player)];
            }
            const int gameCount = match.GetGameCount();
            mostGames = std::max(mostGames, gameCount);
            movie->SetArrayElement("finalGames", i, rage::swfVALUE(match.IsFinished() ? 1 : 0));

            char variable[0x40];
            snprintf(variable, sizeof(variable), "tourneyGame_scores%d", i);
            for (int side = 0; side < 2; ++side) {
                for (int game = 0; game < kGamesPerMatch; ++game) {
                    movie->SetArrayElement(variable, side * kRowSize + game,
                                           game < gameCount ? rage::swfVALUE(scores[side][game]) : MakeString("-"));
                }
            }
            for (int side = 0; side < 2; ++side) {
                movie->SetArrayElement(variable, side * kRowSize + kGamesPerMatch, rage::swfVALUE(gamesWon[side]));
            }
            for (int side = 0; side < 2; ++side) {
                movie->SetArrayElement("tourneyGame_names", i * 2 + side, MakeString(m_gamerNames[match.m_players[side]]));
            }
        }
        movie->SetInt("maxGame", mostGames - 1);

        int line = 0;
        for (int rank = 0; rank < playerCount; ++rank) {
            for (int player = 0; player < playerCount; ++player) {
                const netRoundRobinData::Player* const entry = tournament->FindPlayer(player);
                if (entry->m_rank != rank) {
                    continue;
                }
                movie->SetArrayElement("tourneyGame_standings", line, MakeString(m_gamerNames[player]));
                movie->SetArrayElement("standings_portraits", line, MakeString(m_gamerCharacters[player]));
                movie->SetArrayElement("standings_rank", line, rage::swfVALUE(entry->m_rank + 1));
                movie->SetArrayElement("standings_wins", line, rage::swfVALUE(int32_t(entry->m_winCount)));
                movie->SetArrayElement("standings_losses", line, rage::swfVALUE(int32_t(entry->m_lossCount)));
                movie->SetArrayElement("standings_ties", line, rage::swfVALUE(int32_t(entry->m_tieCount)));
                if (player == g_pLiveManager->m_sessions[session].m_ownPlayer) {
                    movie->SetInt("playerRank", line + 1);
                }
                ++line;
            }
        }
        if (pongLiveManager_2BA8(g_pLiveManager)) {
            movie->SetInt("playerRank", 0);
        }
    }

    char matchUps[0x40];
    CopyLocalizedText("stxt_roundrobin_match_ups", matchUps, sizeof(matchUps));
    snprintf(m_matchUpsText, sizeof(m_matchUpsText) - 1, matchUps, round + 1);
    movie->SetString("t_match_ups", m_matchUpsText);

    int line = 0;
    for (int i = 0; i < tournament->m_matchesPerRound; ++i) {
        const netRoundRobinData::Match& match = tournament->m_matches[round * netRoundRobinData::kMaxMatchesPerRound + i];
        for (int side = 0; side < 2; ++side) {
            const int player = match.m_players[side];
            const bool isPresent = PongNetRoundRobinCoordinator_2810_g(g_pLiveManager, session, player);
            movie->SetArrayElement("tourneyGame_matchups", line, MakeString(isPresent ? m_gamerNames[player] : kQuitter));
            movie->SetArrayElement("matchup_portraits", line, MakeString(isPresent ? m_gamerCharacters[player] : kQuitter));
            const char* const position = round > 0 ? m_rankNames[tournament->FindPlayer(player)->m_rank] : "";
            movie->SetArrayElement("matchup_position", line, MakeString(position));
            ++line;
        }
    }
}
