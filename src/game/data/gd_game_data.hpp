/**
 * gd_game_data.hpp — settings of the match and of the players' profiles
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Only the members whose use is known are named. Other files still have
 * partial views of gdGameData of their own (pongMatchSlots, MatchSettingsView,
 * CreatureSlots).
 */
#pragma once

#include <cstdint>

namespace rage {
struct cmMatrix34;
}

/** rage::atSingleton<gdGameData>, object at *0x825EAB28  [vtable @ 0x8203CDF4] */
class gdGameData {
public:
    enum GameType : int32_t {
        GAME_EXHIBITION_ONE_PLAYER = 1,
        GAME_EXHIBITION_TWO_PLAYERS = 2,
        GAME_TOURNAMENT = 3,
        GAME_ONLINE_EXHIBITION = 4,
        GAME_ONLINE_TOURNAMENT = 5,     // a round robin
    };
    enum { kMaxPlayers = 2 };
    enum ControlMode : int32_t { CONTROL_CPU = 0, CONTROL_HUMAN = 1, CONTROL_REMOTE = 2 };

    /** Settings of one player for the coming match. */
    struct PlayerSetup {
        int32_t m_character;        // +0x00  -1 = none
        int32_t m_variation;        // +0x04  outfit of the character
        int32_t m_lod;              // +0x08  1 in the front end, see plrPlayerMgr
    };
    /** What to wear, instead of the number of a variation. */
    enum VariationChoice : int32_t {
        VARIATION_FIRST = -1,
        VARIATION_KEEP = -2,
        VARIATION_NEXT = -3,
        VARIATION_PREVIOUS = -4,
        VARIATION_RANDOM = -5,
    };

    virtual ~gdGameData() {}                    // [0] @ 0x821C7900

    /** A match against somebody on another console. @ 0x821C9D68 */
    bool IsOnlineMatch() const __asm__("_io_Input_poll_9D68");

    /**
     * Gives a player a character and an outfit: number `choice`, or one that is not locked and that the
     * other player does not wear. Returns the outfit. @ 0x821C95A8
     */
    int32_t CalculateVariation(int player, int32_t character, int32_t lod, int32_t choice);

    /** Takes part in an online session, with or without IsOnlineMatch. */
    bool IsInOnlineSession() const { return m_unk14E || m_unk154 != 0; }
    /** Takes a character and an outfit as they are. */
    void SetCharacter(int player, int32_t character, int32_t variation) {
        m_players[player].m_character = m_wishes[player].m_character = character;
        m_players[player].m_variation = m_wishes[player].m_variation = variation;
    }
    bool IsTraining() const { return m_trainingType > 0; }

    int32_t m_unk04;                // +0x04
    int32_t m_gameType;             // +0x08
    bool m_bTimedPoints;            // +0x0C
    bool m_bCanResume;              // +0x0D  a match is running
    float m_pointTime;              // +0x10  seconds, with m_bTimedPoints
    int32_t m_trainingType;         // +0x14  0 = no training
    uint8_t m_unk18[3];             // +0x18
    bool m_bQuitRequested;          // +0x1B
    bool m_bRestartMatch;           // +0x1C
    bool m_bRestartDrill;           // +0x1D
    bool m_unk1E;                   // +0x1E
    bool m_bShowTrainingMenu;       // +0x1F
    uint8_t m_playerCount;          // +0x20
    int32_t m_unk24;                // +0x24
    int32_t m_level;                // +0x28
    bool m_bLevelForced;            // +0x2C  m_level comes from the command line
    int32_t m_quitReason;           // +0x30  4 = online match left, 1 = other matches
    int32_t m_unk34;                // +0x34
    int32_t m_controlModes[kMaxPlayers];        // +0x38
    bool m_unk40[2];                // +0x40  for each player; given to his ControllerRecords
    bool m_unk42[2];                // +0x42  copied to m_unk40 before a match
    const rage::cmMatrix34* m_pPlayerMatrices[kMaxPlayers];     // +0x44  where the players stand
    PlayerSetup m_players[kMaxPlayers];         // +0x4C
    PlayerSetup m_wishes[kMaxPlayers];          // +0x64  before the locks and the other player were looked at
    bool m_unk7C;                   // +0x7C  set: online the characters stay as they are
    uint8_t m_unk7D[0x17];          // +0x7D
    float m_matchTime;              // +0x94
    float m_tournamentTime;         // +0x98
    uint8_t m_unk9C[0x10];          // +0x9C
    struct Unknown {
        bool m_unk00;               // +0x00  the player's time and points are also counted separately
        uint8_t m_unk01[0x0B];      // +0x01
    };
    Unknown m_unkAC[kMaxPlayers][3];            // +0xAC
    uint8_t m_unkF4[0x30];          // +0xF4
    int32_t m_rallyThreshold;       // +0x124  "RALLY_COUNT_THRESHOLD" of the HUD movie
    int32_t m_unk128;               // +0x128
    int32_t m_pointsSetting;        // +0x12C
    int32_t m_gamesSetting;         // +0x130
    int32_t m_serveSetting;         // +0x134
    int32_t m_pointsToWin;          // +0x138  a game
    int32_t m_gamesToWin;           // +0x13C  a match
    int32_t m_pointsPerServe;       // +0x140
    int32_t m_unk144;               // +0x144  2
    int32_t m_unk148;               // +0x148  part of the version of the network code
    bool m_unk14C;                  // +0x14C  the three members that IsOnlineMatch reads
    bool m_unk14D;                  // +0x14D  this console has made the session
    bool m_unk14E;                  // +0x14E  Xbox Live has been chosen
    bool m_unk14F;                  // +0x14F
    bool m_unk150;                  // +0x150  others may watch
    int32_t m_unk154;               // +0x154  system link: 1 for the host, 2 for the other, 0 without
    bool m_unk158;                  // +0x158  set when the front end has kept the picture behind the menu
};

/** What the numbers of the settings stand for. */
extern const int32_t g_pointsToWin[4];      // @ 0x8202D068
extern const int32_t g_gamesToWin[3];       // @ 0x8202D078
extern const int32_t g_maxGames[3];         // @ 0x8202D084
extern const int32_t g_pointsPerServe[2];   // @ 0x8202D090

extern gdGameData* g_pGameData;             // @ 0x825EAB28
