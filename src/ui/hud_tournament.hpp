/**
 * hud_tournament.hpp — helpers for the pages that show an online tournament
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "game/data/gd_unlock_internal.hpp"
#include "game/network/pong_net_round_robin_data.hpp"
#include "rage/swf.hpp"

extern void* g_pPongNet;                            // @ 0x8271A328
extern "C" uint8_t lbl_825E0AFC[];                  // type descriptor of PongNetGameModeCoordinator
extern "C" uint8_t lbl_825E0B54[];                  // type descriptor of PongNetRoundRobinCoordinator

// @ 0x82430978 — __RTDynamicCast, see net_io_dynamic_cast.cpp
void* rage_DynamicCast(void* object, int sourceOffset, void* sourceType, void* targetType, int isReference);

namespace hudTournament {

constexpr int kGamesPerMatch = 7;                   // that the movie can show
constexpr int kRowSize = kGamesPerMatch + 1;        // of the scores; the last column is for the games won
constexpr const char* kQuitter = "Quitter";         // for a gamer who has left

namespace detail {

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
    uint8_t m_unk58[8];
    int32_t m_nextOpponent;                 // +0x60
};

}  // namespace detail

/** The coordinator must be one for round robins. */
inline const detail::RoundRobinView& GetCoordinator() {
    void* const coordinator = static_cast<const detail::NetView*>(g_pPongNet)->m_pSession->m_pCoordinator;
    return *static_cast<detail::RoundRobinView*>(rage_DynamicCast(coordinator, 0, lbl_825E0AFC, lbl_825E0B54, 0));
}

/** The round robin that is being played. */
inline netRoundRobinData* GetRoundRobin() {
    return GetCoordinator().m_pTournament;
}

/** Number of the player for the next match, -1 while it is not known. */
inline int32_t GetNextOpponent() {
    return GetCoordinator().m_nextOpponent;
}

/** Null for a gamer who has left. */
inline const netCachedPlayer* FindGamer(int player) {
    const netPlayerCache& gamers = g_pLiveManager->m_gamerCache;
    for (int i = 0; i < gamers.m_playerCount; ++i) {
        if (gamers.m_players[i].m_unk28 == player) {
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
