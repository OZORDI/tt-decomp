/**
 * hud_live.cpp — what the display of a match shows about an online tournament
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "hud_live.hpp"

#include <algorithm>
#include <cstdio>

#include "game/data/gd_game_data.hpp"
#include "game/match/pong_message_ids.hpp"
#include "game/network/pong_net_events.hpp"
#include "game/network/pong_net_game_access.hpp"
#include "game/network/pong_net_gamer_data.hpp"
#include "hud_internal.hpp"
#include "hud_match.hpp"
#include "hud_tournament.hpp"

using namespace hudTournament;

namespace {

enum { kSendNow = 0x40 };

}  // namespace

/** Which players of the round can be watched. The name is ours. */
struct WatchList {
    enum { MAX_PLAYERS = 16 };

    void Update(rage::swfCONTEXT* movie);   // @ 0x82312320
    int FindLocalMatch() const;             // @ 0x82312618

    int32_t m_playerCount;                  // +0x00
    int32_t m_players[MAX_PLAYERS];         // +0x04  two for each match
    bool m_canBeWatched[MAX_PLAYERS];       // +0x44
};

WatchList g_watchList;                      // @ 0x8262F5F8

/** WatchList::Update @ 0x82312320 | size: 0x2F8 (was PongNetExhibitionCoordinator_2320_g) */
void WatchList::Update(rage::swfCONTEXT* movie) {
    constexpr int kHasQuit = 0x1C2, kSessionFlagStride = 3;     // in a gamer
    constexpr uint32_t kMaxSessionGamers = 32;

    const netRoundRobinData* const tournament = GetRoundRobin();
    const int round = tournament->m_round;
    void* const localGamer = pongnet::GetLocalGamer();
    m_playerCount = tournament->m_playerCount;
    const int session = pongnet::IsLocalGamerWatching() ? 1 : 0;

    for (int i = 0; i < tournament->m_matchesPerRound; ++i) {
        const netRoundRobinData::Match& match =
            tournament->m_matches[round * netRoundRobinData::kMaxMatchesPerRound + i];
        const bool isLocalMatch = pongnet::GetGamerValue(localGamer, pongnet::kTournamentMatch) == match.m_index;
        bool isWaiting = false;
        bool isIncomplete = false;
        for (int side = 0; side < 2; ++side) {
            const int player = match.m_players[side];
            m_players[i * 2 + side] = player;
            void* const gamer = static_cast<uint32_t>(player) < kMaxSessionGamers
                                    ? pongnet::GetSessionGamer(session, player)
                                    : nullptr;
            if (gamer == nullptr) {
                isIncomplete = true;
            } else if (!isWaiting && pongnet::GetGamerValue(gamer, pongnet::kIsPlaying) == 0) {
                isWaiting = true;
            } else if (pongnet::Field<uint8_t>(gamer, kHasQuit + session * kSessionFlagStride) != 0) {
                isIncomplete = true;
            }
        }
        const bool canBeWatched = !isLocalMatch && !isWaiting && !isIncomplete && !match.IsFinished();
        m_canBeWatched[i * 2] = canBeWatched;
        m_canBeWatched[i * 2 + 1] = canBeWatched;
    }

    for (int i = 0; i < m_playerCount; ++i) {
        movie->SetArrayElement("spectatorJoinFlag", i, rage::swfVALUE(m_canBeWatched[i] ? 1 : 0));
    }
}

/**
 * WatchList::FindLocalMatch @ 0x82312618 | size: 0xE4 (was SinglesNetworkClient_2618_g)
 * Position of the local gamer's match in the round, -1 without one.
 */
int WatchList::FindLocalMatch() const {
    const netRoundRobinData* const tournament = GetRoundRobin();
    const int match = pongnet::GetGamerValue(pongnet::GetLocalGamer(), pongnet::kTournamentMatch);
    for (int i = 0; i < tournament->m_matchesPerRound; ++i) {
        if (tournament->m_matches[tournament->m_round * netRoundRobinData::kMaxMatchesPerRound + i].m_index == match) {
            return i;
        }
    }
    return -1;
}

/** pongHUDLive::Update @ 0x82421330 | size: 0x13C (was SinglesNetworkClient_1330_g) */
void pongHUDLive::Update(hudHUD* hud) {
    FlashLock lock(hud);
    m_pMovie = hud->GetFlashContext();
    if (g_pGameData->m_gameType == gdGameData::GAME_ONLINE_TOURNAMENT) {
        if (hud->m_unkDB4 <= 0) {
            SendResults(hud->m_unkDB0);
        }
        UpdateTournament();
    } else {
        int32_t value;
        m_pMovie->ReadInt("numTourneyGames", &value);
        if (value != 1) {
            m_pMovie->SetInt("numTourneyGames", 1);
        }
        m_pMovie->ReadInt("tourney_currentmatch", &value);
        if (value != 0) {
            m_pMovie->SetInt("tourney_currentmatch", 0);
        }
    }
    m_pMovie = nullptr;
}

/** pongHUDLive::SendResults @ 0x82421470 | size: 0x4E4 (was SinglesNetworkClient_1470_gen) */
void pongHUDLive::SendResults(int round) {
    const netRoundRobinData* const tournament = GetRoundRobin();
    int mostGames = 1;
    for (int i = 0; i < tournament->m_matchesPerRound; ++i) {
        const netRoundRobinData::Match& match =
            tournament->m_matches[round * netRoundRobinData::kMaxMatchesPerRound + i];
        if (match.m_isPlaceFree[0] || match.m_isPlaceFree[1]) {
            continue;
        }

        int32_t scores[PLAYER_COUNT][netRoundRobinData::kMaxGames];
        int32_t gamesWon[PLAYER_COUNT];
        for (int side = 0; side < PLAYER_COUNT; ++side) {
            const int player = match.m_players[side];
            match.GetPoints(player, scores[side]);
            gamesWon[side] = match.m_gamesWon[match.FindSide(player)];
        }
        const int gameCount = match.GetGameCount();
        mostGames = std::max(mostGames, gameCount);

        char variable[0x40];
        snprintf(variable, sizeof(variable), "tourneyGame_scores%d", i);
        for (int side = 0; side < PLAYER_COUNT; ++side) {
            for (int game = 0; game < kGamesPerMatch; ++game) {
                m_pMovie->SetArrayElement(variable, side * kRowSize + game,
                                          game < gameCount ? rage::swfVALUE(scores[side][game]) : MakeString("-"));
            }
        }
        for (int side = 0; side < PLAYER_COUNT; ++side) {
            m_pMovie->SetArrayElement(variable, side * kRowSize + kGamesPerMatch, rage::swfVALUE(gamesWon[side]));
        }
        m_pMovie->SetArrayElement("finalGames", i, rage::swfVALUE(match.IsFinished() ? 1 : 0));

        const int session = pongnet::IsLocalGamerWatching() ? 1 : 0;
        for (int side = 0; side < PLAYER_COUNT; ++side) {
            const int player = match.m_players[side];
            const netCachedPlayer* const gamer = pongnet::IsKnownPlayer(session, player) ? FindGamer(player) : nullptr;
            // The original reads through null for a known player who is not in the list.
            CopyText(m_names[i][side], gamer != nullptr ? gamer->m_name : kQuitter, NAME_SIZE);
            m_pMovie->SetArrayElement("tourneyGame_names", i * PLAYER_COUNT + side, MakeString(m_names[i][side]));
        }
    }
    m_pMovie->SetInt("numTourneyGames", tournament->m_matchesPerRound);
    m_pMovie->SetInt("maxGame", mostGames - 1);
}

/** pongHUDLive::UpdateTournament @ 0x82421958 | size: 0x23C (was SinglesNetworkClient_1958_g) */
void pongHUDLive::UpdateTournament() {
    const rage::swfVALUE* const areResultsShown = m_pMovie->FindVariable("showOnlineTourneyResults");
    const int32_t page = areResultsShown != nullptr ? areResultsShown->ToInt() : 0;
    if (page == 1) {
        g_watchList.Update(m_pMovie);
        const int32_t wasSpectating = m_isSpectating;
        m_pMovie->ReadInt("spectating", &m_isSpectating);
        if (m_isSpectating == 0 || wasSpectating != 0) {
            return;
        }

        int32_t player = 0;
        int32_t match = 0;
        m_pMovie->ReadInt("curPlayerSelection", &player);
        m_pMovie->ReadInt("curTourneySelection", &match);
        const bool isWatching = pongnet::IsLocalGamerWatching();
        const netRoundRobinData* const tournament = GetRoundRobin();
        const netRoundRobinData::Match& wanted =
            tournament->m_matches[tournament->m_round * netRoundRobinData::kMaxMatchesPerRound + match];
        if (isWatching) {
            int32_t argument = wanted.m_players[player % PLAYER_COUNT];
            PostGameMessage(msgNet::kRequestExternalSpectatorJoin, kSendNow, 1, &argument);
        } else {
            int32_t argument = wanted.m_index;
            PostGameMessage(msgNet::kRequestInternalSpectatorJoin, kSendNow, 1, &argument);
        }
    } else if (page == 0) {
        int32_t value = 0;
        m_pMovie->ReadInt("hideScorecards", &value);
        if (value != 0) {
            return;
        }
        const int match = g_watchList.FindLocalMatch();
        if (match == -1) {
            return;
        }
        m_pMovie->ReadInt("tourney_currentmatch", &value);
        if (value != match) {
            m_pMovie->SetInt("tourney_currentmatch", match);
        }
    }
}
