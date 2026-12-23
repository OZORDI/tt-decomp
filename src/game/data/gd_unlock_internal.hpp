/**
 * gd_unlock_internal.hpp — what the unlock code reads of the rest of the game
 */
#pragma once

#include <cstdint>

#include "../network/net_io_bit_buffer.hpp"
#include "../network/pong_gamer_settings.hpp"
#include "../network/pong_net_message_data.hpp"
#include "../pong_controls.hpp"
#include "rage/game_loop_types.h"
#include "rage/network/rl_gamer_id.hpp"

/** The parts of pongLiveManager used here. */
struct LiveManagerUnlocks {
    /** One local gamer. */
    struct Gamer {
        uint8_t m_unk000[0x4C];
        char m_name[0x10];              // +0x04C  the size is that of XUSER_NAME_SIZE
        uint8_t m_unk05C[4];
        netGamerId m_id;                // +0x060
        uint8_t m_unk078[0x1D4 - 0x78];
        GamerSettings m_settings;           // +0x1D4
        uint8_t m_unk1E0[0x2A8 - 0x1E0];
        XONLINE_FRIEND m_friends[10];   // +0x2A8
        int32_t m_friendCount;          // +0xA50
        uint8_t m_unkA54[8];
        rage::netBitBuffer m_netData;   // +0xA5C
        uint8_t m_unkA84[0xAC4 - 0xA84];
        int32_t m_skills[2];            // +0xAC4  two leaderboards; which is which is not known
        uint8_t m_unkACC[0x14];
    };
    /** XACHIEVEMENT_DETAILS of the Xbox libraries. */
    struct Achievement {
        enum { FLAG_ACHIEVED = 0x20000 };

        uint32_t m_id;                  // +0x00
        uint32_t m_texts[3];            // +0x04  guest pointers to the label and two descriptions
        uint32_t m_imageId;             // +0x10
        uint32_t m_gamerscore;          // +0x14
        uint32_t m_timeAchieved[2];     // +0x18
        uint32_t m_flags;               // +0x20
    };
    /** Achievements of the gamer at one controller, as read from the console. */
    struct AchievementList {
        int32_t m_count;                // +0x00
        uint32_t m_unk04;               // +0x04
        Achievement* m_pAchievements;   // +0x08
        uint8_t m_unk0C[0x4C];          // +0x0C
    };
    /** Things a gamer has earned and the console has not been told yet. */
    struct PendingPictures {
        int32_t m_ids[2];               // +0x00
        int32_t m_count;                // +0x08
    };

    struct Session {
        uint32_t m_unk00;               // +0x00
        int32_t m_ownPlayer;            // +0x04
        uint8_t m_unk08[0x8C];          // +0x08
    };

    uint8_t m_unk00000[0x18DA0];
    Gamer m_gamers[4];                          // +0x18DA0
    uint8_t m_unk1B920[0x6C0];
    AchievementList m_achievements[4];          // +0x1BFE0
    uint8_t m_unk1C140[0x540];
    PendingPictures m_pendingPictures[4];       // +0x1C680
    uint8_t m_unk1C6B0[0x18];
    int32_t m_unk1C6C8;                         // +0x1C6C8  1 before the leaderboards are shown
    uint8_t m_unk1C6CC[0x1DBB8 - 0x1C6CC];
    Session m_sessions[2];                      // +0x1DBB8  of the match, and of those who watch
    netPlayerCache m_gamerCache;                // +0x1DCE0
    uint8_t m_unk1DEA4[0x1F4B4 - 0x1DEA4];
    int32_t m_opponentPlayer;                   // +0x1F4B4  number in the first session, -1 without one
};

extern LiveManagerUnlocks* g_pLiveManager;      // @ 0x8271A7B0
extern ControllerRecords* g_pInputDataMgr;      // @ 0x8271A31C
extern gameLoop* g_pShell;                      // @ 0x825EAB30

extern void rage_debugLog(const void* format, ...);     // @ 0x8240E6D0, no-op in the shipped game

const int kControllerCount = 4;
