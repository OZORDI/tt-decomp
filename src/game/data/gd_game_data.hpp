/**
 * gd_game_data.hpp — settings of the match and of the players' profiles
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Only the members whose use is known are named.
 */
#pragma once

#include <cstdint>

namespace rage {
struct Matrix34;
}

/** rage::atSingleton<gdGameData>, object at *0x825EAB28  [vtable @ 0x8203CDF4] */
class gdGameData {
public:
    /** The names are those of gdUnlockConditionSettingsData::xmlNodeStructGameType. */
    enum GameType : int32_t {
        GAME_EXHIBITION_1P = 1,
        GAME_EXHIBITION_2P = 2,
        GAME_TOURNAMENT_1P = 3,
        GAME_NET_EXHIBITION = 4,
        GAME_NET_TOURNAMENT = 5,     // a round robin
    };
    enum { kMaxPlayers = 2 };
    enum ControlMode : int32_t { CONTROL_CPU = 0, CONTROL_HUMAN = 1, CONTROL_REMOTE = 2 };

    /** Settings of one player for the coming match. */
    struct PlayerSetup {
        int32_t m_character = -1;   // +0x00  -1 = none
        int32_t m_variation = -1;   // +0x04  outfit of the character
        int32_t m_lod = 0;          // +0x08  1 in the front end, see plrPlayerMgr
    };
    /** What to wear, instead of the number of a variation. */
    enum VariationChoice : int32_t {
        VARIATION_FIRST = -1,
        VARIATION_KEEP = -2,
        VARIATION_NEXT = -3,
        VARIATION_PREVIOUS = -4,
        VARIATION_RANDOM = -5,
    };

    /** A flag that tells another object before it changes. */
    struct NotifiedFlag {
        bool m_isSet = false;       // +0x00
        void* m_pListener = nullptr;                // +0x04
        void (*m_pOnChange)(void* listener) = nullptr;      // +0x08

        /** The value is read again after the call of the listener. @ 0x82199108 */
        void Set(const bool& isSet) {
            if (m_isSet != isSet) {
                if (m_pOnChange != nullptr) {
                    m_pOnChange(m_pListener);
                }
                m_isSet = isSet;
            }
        }
        void Clear() { Set(false); }
    };
    /** Options of the command line that load everything of a kind, to test the files. */
    enum LoadOption : uint32_t {
        LOAD_ALL_LEVELS = 0x001,
        LOAD_ALL_CHARACTERS = 0x002,
        LOAD_ALL_CHARACTERS_HIGH_RES = 0x004,
        LOAD_ALL_CHARACTERS_LOW_RES = 0x008,
        LOAD_ALL_AMBIENCES = 0x010,
        LOAD_ALL_LEVEL_AMBIENCES = 0x020,
        LOAD_ALL_CHARACTER_AMBIENCES = 0x040,
        LOAD_ALL_PADDLES = 0x080,
        LOAD_ALL_PORTRAITS = 0x100,
        LOGGING_ENABLED = 0x400,
    };

    gdGameData() = default;                     //     @ 0x821C77E8
    virtual ~gdGameData() {}                    // [0] @ 0x821C7900
    /** Makes the managers of all data, see the list of globals in the source. */
    virtual void CreateManagers();              // [1] @ 0x821C7948
    virtual void LoadLevels();                  // [2] @ 0x821C85D0
    /** Reads the files of the other managers. */
    virtual void Load();                        // [3] @ 0x821C85E0
    virtual void DeleteManagers();              // [4] @ 0x821C8918
    /** Settings of the command line, or their defaults. */
    virtual void Reset();                       // [5] @ 0x821C8F00

    /** A match against somebody on another console. @ 0x821C9D68 */
    bool IsOnlineMatch() const;

    /**
     * Gives a player a character and an outfit: number `choice`, or one that is not locked and that the
     * other player does not wear. Returns the outfit. @ 0x821C95A8
     */
    int32_t CalculateVariation(int player, int32_t character, int32_t lod, int32_t choice);

    /** Bias of the speed of the shots, that of a network match or the other. @ 0x821C8E88 */
    float GetGamePaceBias() const;
    /** What the buttons of the player's controller do. @ 0x821C9C60 */
    void SetControllerLayout(int player, uint32_t layout);
    /** Sets one flag of m_onFire and the value that belongs to it. @ 0x821C9870 */
    void SetOnFire(int player, int index);
    /** Clears the flags of the player in m_onFire. @ 0x821C9918 */
    void ResetOnFire(int player);
    /** The rectangle in which the player may stand, as two corners of three floats with a height of 0. @ 0x821C9CD0 */
    void GetPlayerArea(int player, float* lower, float* upper) const;

    /** Takes part in an online session, with or without IsOnlineMatch. */
    bool IsInOnlineSession() const { return m_bXboxLive || m_systemLinkRole != 0; }
    /** Takes a character and an outfit as they are. */
    void SetCharacter(int player, int32_t character, int32_t variation) {
        m_players[player].m_character = m_wishes[player].m_character = character;
        m_players[player].m_variation = m_wishes[player].m_variation = variation;
    }
    /** Where a player stands: his axes and his position, each of four numbers. */
    const float* GetPlayerMatrix(int player) const { return reinterpret_cast<const float*>(m_pPlayerMatrices[player]); }
    bool IsTraining() const { return m_trainingType > 0; }

    uint32_t m_loadOptions = 0;     // +0x04  LoadOption
    int32_t m_gameType;             // +0x08
    bool m_bTimedPoints;            // +0x0C
    bool m_bCanResume;              // +0x0D  a match is running
    float m_timeLimit;              // +0x10  seconds, of a match with m_bTimedPoints
    int32_t m_trainingType;         // +0x14  0 = no training
    uint8_t m_bRematchChosen;       // +0x18  or to go on with the tournament
    uint8_t m_bShowRematchMenu;     // +0x19  after the match
    uint8_t m_bPauseAllowed;        // +0x1A
    bool m_bQuitRequested;          // +0x1B
    bool m_bRestartMatch;           // +0x1C
    bool m_bRestartDrill;           // +0x1D
    bool m_bMatchRestarted;         // +0x1E
    bool m_bShowTrainingMenu;       // +0x1F
    uint8_t m_playerCount;          // +0x20
    int32_t m_reservedAfterPlayerCount;  // +0x24  purpose unknown
    int32_t m_level;                // +0x28
    bool m_bLevelForced;            // +0x2C  m_level comes from the command line
    int32_t m_quitReason;           // +0x30  4 = online match left, 1 = other matches
    int8_t m_reservedAfterQuitReason;  // +0x34  set to -1 only, purpose unknown
    int32_t m_controlModes[kMaxPlayers];        // +0x38
    bool m_bFarSide[2];             // +0x40  for each player: he stands on the side of positive z; given to his gdInputDataMgr
    bool m_bFarSideAtStart[2];      // +0x42  copied to m_bFarSide before a match
    const rage::Matrix34* m_pPlayerMatrices[kMaxPlayers];     // +0x44  where the players stand
    PlayerSetup m_players[kMaxPlayers];         // +0x4C
    PlayerSetup m_wishes[kMaxPlayers];          // +0x64  before the locks and the other player were looked at
    bool m_bCharactersForced;       // +0x7C  they come from the command line, and there is no front end
    float m_areaWidth;              // +0x80  of the area where a player may stand
    float m_areaLength;             // +0x84
    float m_areaDistance;           // +0x88  from the end of the table
    float m_middleWidth;            // +0x8C  a player this near to the middle stands on its right side
    float m_logicTime;              // +0x90  seconds since the match began, with the time between the rallies
    float m_matchTime;              // +0x94  of the rallies only, as the next one
    float m_tournamentTime;         // +0x98
    float m_gamePace[kMaxPlayers];  // +0x9C  0 after each point
    float m_gamePaceDelta[kMaxPlayers];  // +0xA4
    NotifiedFlag m_onFire[kMaxPlayers][3];      // +0xAC  one set: time and points are also counted separately
    float m_onFireTimeLeft[kMaxPlayers];  // +0xF4
    float m_onFireStartTime[kMaxPlayers];  // +0xFC
    float m_gamePaceFactor;         // +0x104  speed of a shot with full force
    float m_gamePaceNormalBias;     // +0x108
    float m_gamePaceNetworkBias;    // +0x10C
    int32_t m_gamePaceStart;        // +0x110
    float m_minGamePaceDelta;       // +0x114
    float m_maxGamePaceDelta;       // +0x118
    float m_fastestBallTravelTime;  // +0x11C  in a network match
    bool m_bGotOnFire[kMaxPlayers];  // +0x120  set when message 0x1022 was sent for m_onFire; they also choose who
                                    //         is shown before the serve
    int32_t m_rallyThreshold;       // +0x124  "RALLY_COUNT_THRESHOLD" of the HUD movie
    int32_t m_minRallyDepthDifferential;  // +0x128  from pongAudioTuning
    int32_t m_pointsSetting;        // +0x12C
    int32_t m_gamesSetting;         // +0x130
    int32_t m_serveSetting;         // +0x134
    int32_t m_pointsToWin;          // +0x138  a game
    int32_t m_gamesToWin;           // +0x13C  a match
    int32_t m_pointsPerServe;       // +0x140
    int32_t m_winningMargin;        // +0x144  2
    int32_t m_networkVersion = 1000;  // +0x148  part of the version of the network code
    bool m_bNetworkMatch = false;   // +0x14C  the three members that IsOnlineMatch reads
    bool m_bHost = false;           // +0x14D  this console has made the session
    bool m_bXboxLive = false;       // +0x14E  Xbox Live has been chosen
    bool m_bSyncRunning = false;    // +0x14F
    bool m_bHasSpectators = false;  // +0x150  others may watch
    int32_t m_systemLinkRole = 0;   // +0x154  system link: 1 for the host, 2 for the other, 0 without
    bool m_bUseKeptFrame;           // +0x158  set when the front end has kept the picture behind the menu
    bool m_bAIBattle;               // +0x159
};

/** What the numbers of the settings stand for. */
extern const int32_t g_pointsToWin[4];      // @ 0x8202D068
extern const int32_t g_gamesToWin[3];       // @ 0x8202D078
extern const int32_t g_maxGames[3];         // @ 0x8202D084
extern const int32_t g_pointsPerServe[2];   // @ 0x8202D090

extern gdGameData* g_pGameData;  // @ 0x825EAB28  match settings

extern const float g_onFireTimes[3];  // @ 0x825C76DC  for the flags of m_onFire
