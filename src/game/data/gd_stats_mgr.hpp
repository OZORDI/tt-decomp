/**
 * gd_stats_mgr.hpp — owner of all statistics
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * It counts what happens in the matches from the game's messages, keeps the results for each controller
 * and stores them in the saved game. It also fills the screen that shows them.
 */
#pragma once

#include <cstdint>

#include "../../ui/hud_list.hpp"
#include "../match/pong_context.hpp"
#include "../save/mc_file_segment.hpp"
#include "gd_stats.hpp"
#include "gd_stats_data.hpp"
#include "gd_stats_profile.hpp"

/**
 * rage::atSingleton<gdStatsMgr>, object at *0x8271A324, 0x148 bytes
 * [vtable @ 0x82041660, segment @ 0x82041670, list @ 0x82041688]
 */
class gdStatsMgr : public pongMessageSink, public mcFileSegment, public hudListSource {
public:
    enum { kControllerCount = 4, kPlayerCount = 2 };

    /** Statistics that are saved with a profile. */
    enum Group : int32_t {
        GROUP_OFFLINE_GENERAL = 0,      // gdStatsOfflineGeneral
        GROUP_OFFLINE_HUMAN = 1,        // gdStatsOfflineHumanCPU, against another human
        GROUP_OFFLINE_CPU = 2,          // gdStatsOfflineHumanCPU
        GROUP_OFFLINE_CIRCUIT = 3,      // gdStatsOfflineCircuit
        GROUP_OFFLINE_CHARACTER = 4,    // gdStatsOfflineCharacter
        GROUP_ONLINE_GENERAL = 5,       // gdStatsOnlineGeneral
        GROUP_COUNT = 6,
    };
    enum { NO_CONTROLLER = -1 };

    // The next three own their groups. The groups have no virtual destructor, so the values of the characters are
    // never freed.

    /** Statistics of the match that is being played. */
    struct PlayerStats {
        gdStatsMatch* m_pMatch = nullptr;   // +0x00
        gdStatsGame* m_pGame = nullptr;     // +0x04

        ~PlayerStats() {
            ::operator delete(m_pMatch);
            m_pMatch = nullptr;
            ::operator delete(m_pGame);
            m_pGame = nullptr;
        }
    };

    struct ControllerGroups {
        gdStatsGroup* m_groups[GROUP_COUNT] = {};

        ~ControllerGroups() {
            for (gdStatsGroup*& group : m_groups) {
                ::operator delete(group);
                group = nullptr;
            }
        }
        gdStatsGroup* operator[](int group) const { return m_groups[group]; }
    };

    struct ControllerSession {
        gdStatsOfflineSession* m_pSession = nullptr;

        ~ControllerSession() {
            ::operator delete(m_pSession);
            m_pSession = nullptr;
        }
        gdStatsOfflineSession& operator*() const { return *m_pSession; }
        gdStatsOfflineSession* operator->() const { return m_pSession; }
    };

    gdStatsMgr();                                                           //     @ 0x821E15B0
    ~gdStatsMgr() override;                                                 // [0] @ 0x821E17B0 (body 0x821E1800; from mcFileSegment: 0x821CAD48); of atSingleton @ 0x821CAA28; second base @ 0x821E7548
    void Process(const pongMessage* message) override;                    // [1] @ 0x821E22E0

    void StoreProfile(int controller) override;                             // segment [1] @ 0x821E6A30
    void RestoreProfile(int controller) override;                           // segment [2] @ 0x821E6F38
    int AddProfileTo(rage::parRTStructure* list, int controller) override;  // segment [3] @ 0x821E69A0

    int GetLineCount() override;                                            // list [0] @ 0x821E7170
    void GetLines(int gamer, int firstLine, hudListLine* lines, int count) override;    // list [1] @ 0x821E7180
    float GetFirstRepeatDelay() override;                                   // list [2] @ 0x821E7428
    float GetShortestRepeatDelay() override;                                // list [3] @ 0x821E7438
    float GetRepeatAcceleration() override;                                 // list [4] @ 0x821E7448

    /** Makes the groups and reads the files. Expanded inline in gdGameData::Load. */
    void Load();
    void LoadThresholds();                      // @ 0x821E1A18
    void LoadList();                            // @ 0x821E1BB0
    // The groups of one controller, the session of one controller and the groups of one player.
    static void CreateGroups(gdStatsGroup* (&groups)[GROUP_COUNT]);     // @ 0x82217FC0
    static void CreateSession(gdStatsOfflineSession*& session);         // @ 0x82218938
    static void CreateMatchGroups(PlayerStats& stats);                  // @ 0x821F2AC0
    /** Gets the memory for the saved form. The groups must exist. */
    void AllocateProfile(int controller);       // @ 0x821E1E40
    /** Counts time that was played, in seconds. */
    void AddPlayTime(float seconds);            // @ 0x821E2168

    gdStatsGroup* GetGroup(int controller, int group) const { return m_groups[controller][group]; }
    gdStatsOfflineCharacter* GetCharacters(int controller) const {
        return static_cast<gdStatsOfflineCharacter*>(m_groups[controller][GROUP_OFFLINE_CHARACTER]);
    }

    ControllerGroups m_groups[kControllerCount];                        // +0x0C
    /** Since the game was started or the main menu was entered. */
    ControllerSession m_sessions[kControllerCount];                     // +0x6C
    gdStatsProfile m_profiles[kControllerCount];                        // +0x7C
    PlayerStats m_players[kPlayerCount];                                // +0xFC
    int32_t m_server = 0;                       // +0x10C  the player who serves
    int32_t m_pointWinner = 0;                  // +0x110
    int32_t m_lastHitter = 0;                   // +0x114
    /** The half of the table that the ball touched last. */
    enum TableSide : int32_t { TABLE_NONE = 0, TABLE_A = 1, TABLE_B = 2 };
    int32_t m_lastBounce;                       // +0x118  not initialised in the original
    bool m_bCircuitCounted;                     // +0x11C  same
    XmlTree m_thresholdTree;                    // +0x120  stats.xml
    statsThresholdData* m_pThresholds = nullptr;    // +0x130
    XmlTree m_listTree;                         // +0x134  list.xml
    listData* m_pList = nullptr;                // +0x144

private:
    /* gd_stats_counting.cpp */
    void OnReturnNet(int player, bool isGraze);     // @ 0x821E3090
    void OnPointWon(int player);                    // @ 0x821E31E0
    void OnGameWon(int player);                     // @ 0x821E43A8
    void OnMatchWon(int player);                    // @ 0x821E4E68
    /** A circuit offline, or a ranked tournament. The argument is not used. */
    void OnTourneyWon(int player);                  // @ 0x821E5428
    void OnServe(int player);                       // @ 0x821E56F0
    void OnHit(int player);                         // @ 0x821E58B8
    void OnMissedBall(int player);                  // @ 0x821E6570
    void OnShotLanded();                            // @ 0x821E6868

    /** Finds the character with the most matches of a kind, for one of the values 30 to 32 of the general group. */
    void UpdateFavorite(int value, int controller);     // @ 0x821E7458

    /* Expanded inline in the original. */
    gdStatValue* GetValue(int controller, Group group, int value) const {
        return m_groups[controller][group]->GetValue(value);
    }
    void ResetPlayers();
    void CountSkunk(int winner);
};

extern gdStatsMgr* g_pStatsMgr;         // @ 0x8271A324
