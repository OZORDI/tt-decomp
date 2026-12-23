/**
 * gd_stats_mgr.hpp — owner of all statistics
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Only the members the unlock conditions read.
 */
#pragma once

#include <cstdint>

#include "gd_stats.hpp"

/** rage::atSingleton<gdStatsMgr>, object at *0x8271A324 */
struct gdStatsMgr {
    /** Statistics that are saved with a profile. */
    struct ControllerStats {
        gdStatsOfflineGeneral* m_pOfflineGeneral;       // +0x00
        void* m_unk04;                                  // +0x04
        gdStatsOfflineHumanCPU* m_pOfflineHumanCPU;     // +0x08
        void* m_unk0C;                                  // +0x0C
        gdStatsOfflineCharacter* m_pOfflineCharacter;   // +0x10
        gdStatsOnlineGeneral* m_pOnlineGeneral;         // +0x14
    };
    /** Statistics of the match that is being played. */
    struct PlayerStats {
        gdStatsMatch* m_pMatch;     // +0x00
        gdStatsGame* m_pGame;       // +0x04
    };

    void* m_pVtable;                    // +0x00
    void* m_unk04[2];                   // +0x04
    ControllerStats m_controllers[4];   // +0x0C
    uint8_t m_unk6C[0x90];              // +0x6C
    PlayerStats m_players[2];           // +0xFC
    int32_t m_unk10C;                   // +0x10C  a player, probably the server
};

extern gdStatsMgr* g_pStatsMgr;         // @ 0x8271A324
