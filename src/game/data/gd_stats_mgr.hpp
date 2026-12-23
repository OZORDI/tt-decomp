/**
 * gd_stats_mgr.hpp — owner of all statistics
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Not lifted, except for the members that are read elsewhere.
 */
#pragma once

#include <cstdint>

#include "../../ui/hud_list.hpp"
#include "../match/pong_context.hpp"
#include "../save/mc_file_segment.hpp"
#include "gd_stats.hpp"

/**
 * rage::atSingleton<gdStatsMgr>, object at *0x8271A324
 * [vtable @ 0x82041660, segment @ 0x82041670, list @ 0x82041688]
 */
class gdStatsMgr : public pongMessageSink, public mcFileSegment, public hudListSource {
public:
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

    ~gdStatsMgr() override;                                                 // [0] @ 0x821E17B0
    void OnMessage(const pongMessage* message) override;                    // [1] @ 0x821E22E0
    // TODO: the segment's StoreProfile 0x821E6A30, RestoreProfile 0x821E6F38, AddProfileTo 0x821E69A0
    int GetLineCount() override;                                            // list [0] @ 0x821E7170
    void GetLines(int gamer, int firstLine, hudListLine* lines, int count) override;    // list [1] @ 0x821E7180
    float GetFirstRepeatDelay() override;                                   // list [2] @ 0x821E7428
    float GetShortestRepeatDelay() override;                                // list [3] @ 0x821E7438
    float GetRepeatAcceleration() override;                                 // list [4] @ 0x821E7448

    ControllerStats m_controllers[4];   // +0x0C
    uint8_t m_unk6C[0x90];              // +0x6C
    PlayerStats m_players[2];           // +0xFC
    int32_t m_unk10C;                   // +0x10C  a player, probably the server
};

extern gdStatsMgr* g_pStatsMgr;         // @ 0x8271A324
