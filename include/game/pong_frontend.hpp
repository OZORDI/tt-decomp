/**
 * pong_frontend.hpp — the front end: main menu, character and level choice
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "game/match/pong_context.hpp"
#include "game/match/pong_ui_data.hpp"
#include "ui/hud_front_end.hpp"
#include "ui/hud_list.hpp"

struct pongFrontendState;

/** Xbox Live side of the front end, 0x19F4 bytes.  [vtable @ 0x8205DEB4] Not lifted. */
class pongFrontendLive {
public:
    pongFrontendLive();                             //      @ 0x822FBA38
    virtual ~pongFrontendLive();                    // [0]

    void Update(hudFrontEnd* hud);                  //      @ 0x822FBD50

    uint8_t m_unk04[0x19F0];                        // +0x04
};

/** Leaderboard screen inside the front end.  [vtable @ 0x820629B4, sink vtable @ 0x82062A1C] */
class pongLeaderboardContext : public pongContextBase, public pongMessageSink {
public:
    pongLeaderboardContext() { RegisterMessageSink(this); }     // expanded inline
    ~pongLeaderboardContext() override;             // [0]  @ 0x82322EC8  m_pHud is not freed
    bool OnActivate() override;                     // [11] @ 0x82323020
    bool OnDeactivate() override;                   // [12] @ 0x82309E00  clears m_pHud
    void OnUpdate() override;                       // [16] @ 0x82323050
    void OnDraw() override;                         // [18] @ 0x82323138
    virtual void LoadMovie();                       // [23] @ 0x82322F30  called once after creation
    void OnMessage(const pongMessage* message) override;    // sink [1]  @ 0x82323190

    hudLeaderboard* m_pHud = nullptr;               // +0x18
    bool m_bCloseAtOnce = false;                    // +0x1C  somebody wants to join a match
};

/** Statistics screen, also of the pause menu, 0x7C bytes.  [vtable @ 0x82062914, sink vtable @ 0x82062978] */
class pongStatsContext : public pongContextBase, public pongMessageSink {
public:
    pongStatsContext() {                            // expanded inline
        m_title[0] = '\0';
        RegisterMessageSink(this);
    }
    ~pongStatsContext() override;                   // [0]  @ 0x82322530
    bool OnActivate() override;                     // [11] @ 0x82322598
    void OnUpdate() override;                       // [16] @ 0x82322C10
    void OnDraw() override;                         // [18] @ 0x82322E28
    void OnMessage(const pongMessage* message) override;    // sink [1]  @ 0x82322D78

    /** Starts with the statistics of the gamer at `controller`, who also controls the screen. @ 0x823226E8 */
    void Show(int controller);

    hudList* m_pListHud = nullptr;                  // +0x18  the front end's
    bool m_bCloseAtOnce = false;                    // +0x1C  somebody wants to join a match
    int32_t m_firstLine = 0;                        // +0x20
    int32_t m_lineCount = 0;                        // +0x24
    int32_t m_controller = 0;                       // +0x28
    int32_t m_gamer = 0;                            // +0x2C  whose statistics are shown
    float m_repeatTimer = 0.0f;                     // +0x30  until the next line
    float m_repeatDelay = 0.0f;                     // +0x34
    char m_title[0x40];                             // +0x38
    bool m_bStatsChanged = false;                   // +0x78
    bool m_bFinished = false;                       // +0x79
    bool m_bActive = false;                         // +0x7A
    bool m_bAnyButtonCloses = false;                // +0x7B  A closes the screen too, not only B

private:
    void SetGamer(int gamer);                       // @ 0x823225E8
    void HandleInput();                             // @ 0x823227B0
    void ScrollUp();                                // @ 0x82322AE0
    void ScrollDown();                              // @ 0x82322B70
    void SetLines();                                // expanded inline
};

/** [vtable @ 0x8205F7E4, sink vtable @ 0x8205F848] 0x184 bytes. */
class pongFrontendContext : public pongContextBase, public pongMessageSink {
public:
    explicit pongFrontendContext(pongFrontendState* state);     // @ 0x8230D020
    ~pongFrontendContext() override;                // [0]  @ 0x8230D110

    bool OnActivate() override;                     // [11] @ 0x8230D198
    bool OnDeactivate() override;                   // [12] @ 0x8230D958
    void OnReset() override;                        // [14] @ 0x8230DA70
    void OnUpdate() override;                       // [16] @ 0x8230DB30
    void OnPostUpdate() override;                   // [17] @ 0x8230EAE8
    void OnDraw() override;                         // [18] @ 0x8230EC00
    void OnMessage(const pongMessage* message) override;    // sink [1]  @ 0x8230EE00

    /** Creates the parts and reads the settings. @ 0x8230D278 */
    void Load();
    /** Prepares the menus: at the start of the game, or when it comes back to them. @ 0x8230D770 */
    void Restart(bool isReturning);

    // Whether the player in a slot has a loaded character the game knows.
    static bool HasCharacter(int slot);             // @ 0x8230DA80

    /** What is known of the saved game of the gamer at a controller. */
    struct Gamer {
        bool m_bMustLoad = false;                   // +0x00  he has signed in or out
        bool m_bLoaded = false;                     // +0x01  "Profile loaded" has come for him
        bool m_bActive = false;                     // +0x02  he has played, and his file was asked for
    };
    /** Clips of a character, as names in m_clipNames. */
    enum Clip : int32_t {
        CLIP_NONE = -1,
        CLIP_IDLE = 0,
        CLIP_READY = 1,                             // the character has been confirmed
    };

    Gamer m_gamers[4];                              // +0x18  by controller
    pongFrontendState* m_pState;                    // +0x24
    hudFrontEnd* m_pHud = nullptr;                  // +0x28
    pongFrontendLive* m_pLive = nullptr;            // +0x2C
    pongLeaderboardContext* m_pLeaderboards = nullptr;  // +0x30
    hudList* m_pListHud = nullptr;                  // +0x34
    pongStatsContext* m_pStats = nullptr;           // +0x38
    int32_t m_startDelay = 0;                       // +0x3C  frames until the movie may start a match
    bool m_bMenuWaits = false;                      // +0x40  the movie waits for the save file to enter the menu
    bool m_bMustLoadSettings = true;                // +0x41
    int32_t m_continuedController = -1;             // +0x44  whose saved tournament is to go on
    bool m_bInTournamentMenu = false;               // +0x48
    bool m_bMustAskToContinue = false;              // +0x49  about the saved tournament, once the page is complete
    bool m_bPastStart = false;                      // +0x4A  somebody has pressed Start
    uint8_t m_unk4B = 0;                            // +0x4B  no use found
    int32_t m_framesStalled[2];                     // +0x4C  compared with "DrawCharacterStall", not initialised
    bool m_bShowPlayer[2] = {};                     // +0x54
    char m_clipNames[2][0x80];                      // +0x56  only the first byte is cleared
    int32_t m_shotSet;                              // +0x158 index of the camera shot set "Frontend", set by OnActivate
    bool m_bStartRequested = false;                 // +0x15C the match starts once the picture is dark
    int32_t m_playersShown = 0;                     // +0x160
    XmlTree m_settingsTree;                         // +0x164
    frontendData* m_pSettings = nullptr;            // +0x174 node inside m_settingsTree
    int32_t m_skippedFrames = 0;                    // +0x178 nothing is drawn from 2 up
    int32_t m_clips[2] = { CLIP_NONE, CLIP_NONE };  // +0x17C

private:
    int32_t GetCharacterStall() const { return m_pSettings != nullptr ? m_pSettings->m_drawCharacterStall : 2; }

    void LoadSettings();                            // expanded inline
    void UpdatePlayers();                           // expanded inline
    void UpdateClip(int slot);                      // expanded inline
    void PageChanged(int32_t page);                 // expanded inline
    bool IsMatchWanted();                           // expanded inline
    void StartMatch();                              // expanded inline
    void SetUpOfflineMatch(int32_t& character, int32_t& opponent);      // expanded inline
    void SetUpTournament(bool isContinued);         // expanded inline
    void SetUpOnlineMatch();                        // expanded inline
    void RunCommands();                             // expanded inline
    void SetJoiningPlayer(int32_t controller);      // expanded inline
    void SignInChanged(int32_t controller);         // expanded inline

    /** Where the clip of a slot starts, so that two players do not move alike. @ 0x8230F290 */
    float GetClipStartTime(int slot);
    void PlayCharacterClip(int slot, bool isRepeat);        // @ 0x8230F408
    /** Shows the movie that belongs to the page. @ 0x8230FB00 */
    void UpdateMovie();
    static void StartTransition();                  // @ 0x823104A8
    /** Takes the number of characters from the page. @ 0x82310528 */
    void UpdatePlayersShown(bool isForced);

    // pong_frontend_dialogs.cpp
    void ShowAchievements();                        // @ 0x8230F770
    void SaveOrLoad(bool isSaving);                 // @ 0x8230F908
    void UpdateGamers();                            // @ 0x8230FC20
    void UpdateSaveFile();                          // @ 0x8230FD28
    void AskToContinueTournament(int controller);   // @ 0x8230FF30
    void AskToDeleteTournament(int controller);     // @ 0x82310210
    void LoadPendingProfiles();                     // @ 0x823103D0

    // Called when a dialog has been closed.
    static void OnSignInAnswer(pongFrontendContext* context);       // @ 0x8230FAD8
    static void OnContinueAnswer(pongFrontendContext* context);     // @ 0x82310160
    static void OnDeleteAnswer(pongFrontendContext* context);       // @ 0x82310358
};

/** [vtable @ 0x8205F79C] */
struct pongFrontendState : public pongStateBase {
    void onCreate(int argument) override;           // [7]  @ 0x823057E8 (was OnCreate)
    void onDestroy() override;                      // [8]  @ 0x82306EA8 (was OnDestroy)
    void onEnterState(int previousState) override;  // [11] @ 0x82310750 (was OnEnter)
    void onExitState(int nextState) override;       // [12] @ 0x82310B20 (was OnExit)
    const char* GetName() const override;           // [13] @ 0x82310EA8
    void Init() override;                           // [14] @ 0x823106E0

    // Blocks until no character is loading and both players are gone.
    static void WaitForCharLoadToEnd();             // @ 0x82310D00

    pongFrontendContext* m_pContext = nullptr;      // +0x08
};
