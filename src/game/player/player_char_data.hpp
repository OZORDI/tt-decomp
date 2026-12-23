/**
 * player_char_data.hpp — the character that a player uses
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "game/data/gd_char_data.hpp"
#include "game/data/gd_game_data.hpp"

extern void* plrPlayerMgr_GetCharData(void* slots, uint32_t playerIndex);  // @ 0x821C9C00

inline const gdCharData& GetPlayerCharData(int32_t slot) {
    return *static_cast<const gdCharData*>(plrPlayerMgr_GetCharData(g_pGameData, static_cast<uint32_t>(slot)));
}
