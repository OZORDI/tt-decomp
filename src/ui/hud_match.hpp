/**
 * hud_match.hpp — the display over the picture of a match
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Sources: hud_match.cpp (life of the screen, messages), hud_match_update.cpp
 * (the work of a frame), hud_match_results.cpp (scores and what comes after a
 * match), hud_match_meters.cpp (meters and gamertags) and
 * hud_match_spectator.cpp (what somebody sees who watches).
 */
#pragma once

#include <cstdint>

#include "game/match/pong_context.hpp"
#include "game/network/pong_net_client.hpp"
#include "hud.hpp"
#include "rage/network/sn_session.hpp"
#include "spectator_hud.hpp"

/** The name that floats over the head of a player. 0x54 bytes. */
class hudGamertag {
public:
    enum { kNameSize = 0x20, kPointCount = 2 };

    /** Forgets the place. The name of the second player starts on the right. @ 0x822F8D10 */
    void Reset(bool isSecond);
    /** Without a movie the name is empty. @ 0x822F8F40 */
    void SetName(const char* name, rage::swfFILE* movie);
    /** Expanded inline in the original. */
    void ClearName();
    /** Adds a place of the head, in pixels. Expanded inline in the original. */
    void AddPoint(float x, float y);
    /** Finds the place beside the mean of the last points. False without a point. @ 0x822F8D70 */
    bool Place(float headX, float headY, int width, int height);
    /** Whether a corner of `other` is inside of `area`. The object itself is not used. @ 0x822F90A0 */
    bool HasCornerInside(const hudGamertag& area, const hudGamertag& other) const;

    char m_name[kNameSize];         // +0x00
    float m_halfWidth;              // +0x20  pixels
    float m_halfHeight;             // +0x24
    struct Point {
        float m_x;
        float m_y;
    } m_points[kPointCount];        // +0x28  a ring
    float m_x;                      // +0x38  of the middle
    float m_y;                      // +0x3C
    bool m_isPlaced;                // +0x40  the two values before are set
    int32_t m_first;                // +0x44  of the ring; empty when both are equal
    int32_t m_end;                  // +0x48
    float m_side;                   // +0x4C  of the head: -1 left, 1 right
    float m_alpha;                  // +0x50  0 to 100

private:
    float KeepOffHead(float x, float headX) const;
};

/**
 * [vtables @ 0x8205C75C, 0x8205C784 (+0x04), 0x8205C794 (+0x60)], 0x1230 bytes.
 * Shows the movie "Pong_HUD_001".
 */
class hudHUD : public hudFlashBase, public msgMsgSink {
public:
    enum { kPlayerCount = 2, kTextSize = 0x20, kLongTextSize = 0x40 };

    /** What a match is at. Except for kPostNetTourney the names are ours. */
    enum Mode : int32_t {
        MODE_NONE = 0,
        MODE_MATCH_INTRO = 1,
        MODE_GAME_PLAY = 2,
        MODE_REPLAY = 3,
        MODE_POST_GAME = 4,
        MODE_POST_MATCH = 5,
        MODE_REMATCH_MENU = 6,
        MODE_POST_TOURNEY = 7,
        MODE_POST_NET_TOURNEY = 8,      // kPostNetTourney
    };
    /** Values of the movie's "SPECTATOR_MODE" are 0 and 1; the names say when the mode is set. */
    enum SpectatorMode : int32_t {
        SPECTATOR_NONE = 0,
        SPECTATOR_WAITING = 1,          // the own match of a tournament is over
        SPECTATOR_WATCHING = 2,
    };
    /** Values of the movie's "showOnlineTourneyResults". */
    enum Results : int32_t {
        RESULTS_NOT_SAVED = -2,         // only for m_savedResults
        RESULTS_UNKNOWN = -1,
        RESULTS_HIDDEN = 0,
        RESULTS_SHOWN = 1,
    };

    hudHUD();                                               //     @ 0x822EDB58
    ~hudHUD() override;                                     // [0] @ 0x822EDE90, body @ 0x822EDEE0; second base @ 0x822F9758
    void Update() override;                                 // [2] @ 0x822EE2F0
    void OnEnter() override;                                // [5] @ 0x822EF778
    void Draw() override;                                   // [6] @ 0x822F0030
    void Process(const pongMessage* message) override;    // sink [1] @ 0x822F0070

    void LoadMovie();                                       // @ 0x822EE010
    void SetSpectatorMode(int mode);                        // @ 0x822F14A8
    /** Moves the needle of the serve meter. @ 0x822F1408 */
    void SetServe(float value);

    /** Texts of m_texts that are not set once and for all. Each number is the first line of the text. */
    enum TextLine {
        LINE_WAITING_FOR_PLAYER = 47,   // +0x0724
        LINE_WAITING = 49,              // +0x0764
        LINE_DROPPED_PLAYER = 53,       // +0x07E4
        LINE_TOURNEY_OVERLAY = 65,      // +0x0964
        LINE_CIRCUIT = 67,              // +0x09A4
        LINE_TOURNEY_WON = 68,          // +0x09C4
        LINE_COUNT = 94,
    };

    rage::snSession::Notifier::NotifyHandler m_matchHandler;       // +0x0064  events of the first session
    rage::snSession::Notifier::NotifyHandler m_spectatorHandler;   // +0x007C  and of the second one
    rage::snConnectionManager::MessageHandler m_messageHandler;    // +0x0094
    int32_t m_reservedBeforeServer;             // +0x00AC  0; purpose unknown
    int32_t m_server;                           // +0x00B0  the player who serves, -1 at first
    float m_skipDelay;                          // +0x00B4  seconds until the page after a game goes on by itself
    int32_t m_challenger;                       // +0x00B8  controller that wants to join, -1 for none
    bool m_bIsShown;                            // +0x00BC
    bool m_bIsFirstEnter;                       // +0x00BD
    float m_replayButtonTimer;                  // +0x00C0  seconds since the point was over, negative: not counting
    bool m_bMetersShown;                        // +0x00C4
    float m_metersAlpha;                        // +0x00C8  0 to 100
    int32_t m_tourneyWinner;                    // +0x00CC  a player
    bool m_bMovieStarted;                       // +0x00D0  the one for the winner of a tournament
    int32_t m_serveMeterScale;                  // +0x00D4  percent
    int32_t m_focusColors[3];                   // +0x00D8  by pongPlayer::m_focusLevel
    int32_t m_specialFocusColor;                // +0x00E4
    int32_t m_winner;                           // +0x00E8  of the last game or match, -1 for none
    bool m_bTourneyFinished;                    // +0x00EC  of the online tournament
    bool m_bLet;                                // +0x00ED
    bool m_bCountsRally;                        // +0x00EE
    bool m_bGamePoint;                          // +0x00EF  these three are told with the next server
    bool m_bMatchPoint;                         // +0x00F0
    bool m_bDeuce;                              // +0x00F1
    float m_serveMeterX;                        // +0x00F4
    float m_serveMeterY;                        // +0x00F8
    bool m_isServerNearCamera;                  // +0x00FC  not read here; named by what it is set to
    float m_reservedBeforeNames;                // +0x0100  0; purpose unknown
    char m_playerNames[kPlayerCount][kTextSize];    // +0x0104
    char m_texts[LINE_COUNT][kTextSize];        // +0x0144  a long text takes more than one
    char m_roundText[kTextSize];                // +0x0D04
    char m_winnerText[kTextSize];               // +0x0D24
    char m_tourneyWinnerName[kTextSize];        // +0x0D44
    char m_roundNumberText[kTextSize];          // +0x0D64
    float m_reservedBeforePulses;               // +0x0D84  0; purpose unknown
    float m_pulsePhases[kPlayerCount];          // +0x0D88
    float m_focusPulsePhases[kPlayerCount];     // +0x0D90
    void* m_pReplayBar;                         // +0x0D98  one byte, owned
    int32_t m_mode;                             // +0x0D9C
    int32_t m_spectatorMode;                    // +0x0DA0
    float m_postMatchDelay;                     // +0x0DA4  seconds until the page after a match goes on by itself
    bool m_bMetersCutOut;                       // +0x0DA8
    bool m_bUnlocksShown;                       // +0x0DA9
    int32_t m_unlockController;                 // +0x0DAC  who has unlocked something, -1 for nobody
    int32_t m_round;                            // +0x0DB0  of an online tournament
    int32_t m_roundDelay;                       // +0x0DB4  frames until the results of the round are shown
    bool m_reservedFlag;                        // +0x0DB8  purpose unknown
    int32_t m_savedResults;                     // +0x0DBC  what to go back to after the page of a game
    uint8_t m_reservedTexts[0x80];              // +0x0DC0  purpose unknown
    char m_onlineNames[kPlayerCount][kLongTextSize];    // +0x0E40
    char m_promptA[kLongTextSize];              // +0x0EC0
    char m_promptB[kLongTextSize];              // +0x0F00
    char m_promptX[kLongTextSize];              // +0x0F40
    char m_promptY[kLongTextSize];              // +0x0F80
    char m_noSpectateText[kLongTextSize];       // +0x0FC0
    SpectatorHudItemPageMgr m_pages;            // +0x1000
    bool m_bGamertagsShown;                     // +0x1068
    bool m_bPostGameDone;                       // +0x1069  the message has been sent
    bool m_bPostMatchDone;                      // +0x106A
    hudGamertag m_gamertags[kPlayerCount];      // +0x106C
    enum { kMaxDropped = 8 };
    char m_droppedNames[kMaxDropped][kTextSize];    // +0x1114  a ring
    int32_t m_droppedEnd;                       // +0x1214
    int32_t m_droppedFirst;                     // +0x1218
    int32_t m_droppedCount;                     // +0x121C
    float m_droppedTimer;                       // +0x1220  seconds for the name that is shown, negative: none
    int32_t m_spectatorCount;                   // +0x1224
    uint8_t m_bTimeIsUp : 1;                    // +0x1228  bit 7
    uint8_t m_bWaitingShown : 1;                //          bit 6
    uint8_t m_bSpectatorsChanged : 1;           //          bit 5
    uint8_t m_reservedBits : 5;  // purpose unknown
    int32_t m_waitingText;                      // +0x122C  a WaitingText

private:
    enum WaitingText : int32_t { WAITING_NONE, WAITING_CHOOSE_INTERNAL, WAITING_CHOOSE_EXTERNAL, WAITING_TO_FINISH };
    /** Values of the movie's "rallyCommand". The names are the original ones, from the script of pong_hud_001. */
    enum RallyCommand : int32_t { RALLY_COMMAND_RESET = 1, RALLY_COMMAND_INC = 2, RALLY_COMMAND_FADEOUT = 3 };

    // hud_match.cpp
    void ConnectSpectatorElements();                        // @ 0x822EE0E0
    void SetTexts();                                        // @ 0x822F1558
    void SetPlayerNames();                                  // expanded inline in the original
    void ConnectHandlers();                                 // expanded inline in the original
    void SetMode(const char* constantName);                 // expanded inline in the original
    void OnReplay();                                        // the same, like the next three
    void OnPointOver();
    void OnScore(int player);
    void SetFlag(const char* name);
    /** Draws the movie for the winner of a tournament when the display wants it. @ 0x822EE268 */
    static void DrawMovie(hudHUD* hud, const int32_t* callbackNumber);
    void AskChallenger(int controller);                     // @ 0x822F4B50
    static void OnChallengeAnswer(hudHUD* hud);             // @ 0x822F4C98
    void AskToQuit();                                       // @ 0x822F6288
    static void OnQuitAnswer(hudHUD* hud);                  // @ 0x822F6470

    // hud_match_update.cpp
    void ReadControllers(bool (&isSkipping)[kPlayerCount], int& pausingPlayer, int& replayingPlayer);
    void FindChallenger();
    void UpdatePostGame(bool isSkipping);
    void UpdatePostMatch(bool isSkipping);
    void UpdateRematchMenu();
    void UpdatePostTourney(const bool (&isSkipping)[kPlayerCount]);
    void UpdatePostNetTourney();
    void UpdateReplayControls();                            // @ 0x822F91C8
    void UpdateTimeUp();                                    // @ 0x822F73B8
    void ShowReplayButton(bool isShown);                    // @ 0x822F6130
    void Leave(int message, int argumentCount = 0, void* arguments = nullptr);
    int ReadVariable(const char* name);

    // hud_match_results.cpp
    void SetScore(int player, int points, bool isAnimated); // @ 0x822F2CA8
    void SetGames(int games1, int games2);                  // @ 0x822F4E38
    void SetGameWinner(int player);                         // @ 0x822F2D68
    void SetMatchWinner(int player);                        // @ 0x822F4618
    void SetServer(int player);                             // @ 0x822F4768
    void ShowNet();                                         // @ 0x822F4EE0
    void ShowPostGame();                                    // @ 0x822F2DF8
    void ShowPostMatch();                                   // @ 0x822F3518
    void ShowPostTourney(int winner);                       // @ 0x822F4320
    void ShowTourneyWinner(const char* name);               // @ 0x822F5538
    void UpdateScoreCard();                                 // @ 0x822F76F8
    void UpdateRound(bool isDelayed);                       // @ 0x822F9658
    void ShowWinnerText(rage::swfCONTEXT* movie);           // expanded inline in the original
    int GetGameColumnCount(int gamesPlayed) const;          // the same

    // hud_match_meters.cpp
    void UpdateMeters();                                    // @ 0x822F2588
    void PulseAlpha(int player, float unused);              // @ 0x822EF598
    void PulseFocusAlpha(int player, float unused);         // @ 0x822EF688
    void RaiseAlpha(const char* format, int player);        // expanded inline in the original
    void ShowMeters(bool isShown, bool isImmediate);        // @ 0x822F61D0
    void UpdateMetersAlpha();                               // expanded inline in the original
    static bool AreMetersOff();                             // @ 0x822F9478
    void PlaceServeMeter();                                 // @ 0x822F2B80
    void StartServeMeter();                                 // @ 0x822F4938
    void StopServeMeter();                                  // @ 0x822F4AC0
    void ShowServeMeter(rage::swfCONTEXT* movie, bool isShown);     // @ 0x822F95B0
    void SetRallyCommand(rage::swfCONTEXT* movie, int command);     // @ 0x822F94D0
    void SetRallyCount(int count);                          // @ 0x822F4D08
    void ShowGamertags(bool isShown);                       // @ 0x822F6558
    void SetGamertagNames(bool keepsPlaces);                // @ 0x822F65D0
    const char* FindGamertagName(int player, char (&text)[kTextSize]);  // expanded inline in the original
    void UpdateGamertags();                                 // @ 0x822F6A58

    // hud_match_spectator.cpp
    void SetUpSpectator();                                  // @ 0x822F8750
    void UpdateSpectator();                                 // @ 0x822F7D70
    int FindSpectatorPage();                                // @ 0x822F7998
    int GetPageForSelection(int page, int canSpectatePage);  // expanded inline in the original
    void ChangeSpectatorPage(int oldPage, int newPage);     // @ 0x822F8530
    void ReplacePage(int page);                             // expanded inline in the original, like the next two
    int GetPage() const;
    void PopPage();
    bool ShowGamerCard();                                   // @ 0x822F8248
    void ChangeCamera();                                    // @ 0x822F8460
    bool AllowsPause();                                     // @ 0x822F8C40
    void SetResults(int results);                           // @ 0x822F5458
    int GetResults();                                       // @ 0x822F54E8
    void ToggleDisplay();                                   // @ 0x822F6070
    void ShowDisplay();                                     // @ 0x822F5C80
    void ShowWaitingForPlayer(bool isShown);                // @ 0x822F4F70
    void UpdateWaiting();                                   // @ 0x822F74A0
    void UpdateDroppedPlayers();                            // @ 0x822F6F88
    void UpdateSpectatorCount();                            // @ 0x822F71A0
    void ShowText(const char* flag, const char* variable, char (&buffer)[kLongTextSize], const char* text);
    void SetVariable(const char* name, int value);
    // The elements of the pages.
    void ShowLogo();                                        // @ 0x822F5BF0
    void HideLogo();                                        // @ 0x822F5FE0
    void ShowPromptA(const char* text);                     // @ 0x822F5628
    void HidePromptA();                                     // @ 0x822F5D10
    void ShowPromptB(const char* text);                     // @ 0x822F5750
    void HidePromptB();                                     // @ 0x822F5DA0
    void ShowPromptX(const char* text);                     // @ 0x822F5878
    void HidePromptX();                                     // @ 0x822F5E30
    void ShowPromptY(const char* text);                     // @ 0x822F59A0
    void HidePromptY();                                     // @ 0x822F5EC0
    void ShowNoSpectate(const char* text);                  // @ 0x822F5AC8
    void HideNoSpectate();                                  // @ 0x822F5F50

    /** Notes who has left the match and that the number of spectators has changed. @ 0x822F5198 */
    void OnSessionEvent(rage::snSession* session, rage::snSession::NotifyCode code, rage::snNotifyBase* notification);
    /** A combination of rage::netMessageResult. @ 0x822F53F0 */
    uint32_t OnNetMessage(const rage::rlPeerDescriptor& from, int connection, rage::datBitBuffer& message);
};

extern hudHUD* g_pMatchHud;  // @ 0x82606610
