/**
 * hud_tournament.hpp — helpers for the pages that show an online tournament
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "game/data/gd_unlock_internal.hpp"
#include "game/network/pong_live_manager.hpp"
#include "game/network/pong_net.hpp"
#include "game/network/pong_net_game_modes.hpp"
#include "game/network/pong_net_round_robin.hpp"
#include "game/network/pong_net_round_robin_data.hpp"
#include "rage/swf.hpp"

namespace hudTournament {

constexpr int kGamesPerMatch = 7;                   // that the movie can show
constexpr int kRowSize = kGamesPerMatch + 1;        // of the scores; the last column is for the games won
constexpr const char* kQuitter = "Quitter";         // for a gamer who has left

/** The coordinator of round robins, whether it is the one in use or not. */
inline const PongNetRoundRobinCoordinator& GetCoordinator() {
    return *dynamic_cast<const PongNetRoundRobinCoordinator*>(
        PongNet::Get()->m_pGameModes->m_pModes[kRoundRobin]);
}

/** The round robin that is being played. */
inline netRoundRobinData* GetRoundRobin() {
    return GetCoordinator().GetTournament();
}

/** Number of the player for the next match, -1 while it is not known. */
inline int32_t GetNextOpponent() {
    return GetCoordinator().GetNextOpponent();
}

/** Null for a gamer who has left. */
inline const netCachedPlayer* FindGamer(int player) {
    const netPlayerCache& gamers = g_pLiveManager->m_gamerCache;
    for (int i = 0; i < gamers.m_playerCount; ++i) {
        if (gamers.m_players[i].m_sessionPlayer == player) {
            return &gamers.m_players[i];
        }
    }
    return nullptr;
}

/** Copies a text that may be too long. */
inline void CopyText(char* target, const char* source, int size) {
    for (int left = size - 1; left > 0 && *source != '\0'; --left) {
        *target++ = *source++;
    }
    *target = '\0';
}

inline rage::swfVALUE MakeString(const char* text) {
    rage::swfVALUE value;
    value.m_string = text;
    value.m_type = rage::SWF_VALUE_STRING;
    return value;
}

}  // namespace hudTournament
