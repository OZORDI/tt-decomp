/**
 * pong_frontend_live.hpp — the online part of the front end
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The pages of the movie are only pictures: everything that they show about the sessions comes from here, and
 * what the user chooses in them is carried out here. The class name comes from the RTTI.
 */
#pragma once

#include <cstdint>

#include "game/data/gd_unlock_internal.hpp"
#include "game/match/pong_context.hpp"
#include "rage/swf.hpp"

class hudFrontEnd;
struct pongMatchProperties;
struct pongMatchQuery;

/** Texts that are needed again and again, in the current language. */
struct frontendLiveTexts {
    enum { kSize = 0x40 };

    char m_oneGame[kSize];          // +0x000  the winner of 1 of 1
    char m_spectatorsOn[kSize];     // +0x040
    char m_round[kSize];            // +0x080
    char m_spectatorsOff[kSize];    // +0x0C0
    char m_threeGames[kSize];       // +0x100  2 of 3
    char m_final[kSize];            // +0x140
    char m_fiveGames[kSize];        // +0x180  3 of 5
};
extern frontendLiveTexts g_liveTexts;       // @ 0x82601E60

/** pongFrontendLive — vtable @ 0x8205DEB4, 0x19F4 bytes. pongFrontendContext has one. */
class pongFrontendLive : public pongMessageSink {
public:
    pongFrontendLive();                             //     @ 0x822FBA38
    ~pongFrontendLive() override;                   // [0] @ 0x822FBCA8
    void Process(const pongMessage* message) override;    // [1] @ 0x822FD3F0

    /** Once per frame, while the movie of the front end is locked. @ 0x822FBD50 */
    void Update(hudFrontEnd* hud);

private:
    /** Pages of the movie, see hudFrontEnd::Page. The names come from what is done there. */
    enum Page : int32_t {
        PAGE_NONE = -3,
        PAGE_KEEP_MATCH = 0,            // given to the movie when the match starts
        PAGE_START = 1,
        PAGE_MAIN_MENU = 3,
        PAGE_TOURNAMENT = 5,
        PAGE_EXHIBITION = 9,
        PAGE_OPTIONS = 0x12,
        PAGE_ONLINE_MENU = 0x24,
        PAGE_LOBBY = 0x2A,
        PAGE_RESULTS = 0x2C,            // the matches that a search has found
        PAGE_JOIN_SYSTEM_LINK = 0x30,
        PAGE_HOST_SYSTEM_LINK = 0x31,
        PAGE_JOIN_RESULT = 0x32,
        PAGE_33 = 0x33,                 // the sessions are left there, and on the next ones
        PAGE_QUICK_MATCH = 0x35,
        PAGE_SEARCH = 0x38,
        PAGE_CREATE_MATCH = 0x3A,
        PAGE_HOST_MATCH = 0x3B,
        PAGE_41 = 0x41,
        PAGE_42 = 0x42,
        PAGE_CUSTOM_MATCH = 0x43,
        PAGE_49 = 0x49,
        PAGE_4A = 0x4A,
        PAGE_AFTER_MATCH = 0x4C,        // results of the match and list of the spectators
        PAGE_QUICK_CONFIRMED = 0x4E,
        PAGE_52 = 0x52,
        PAGE_53 = 0x53,
        PAGE_SPECTATE = 0x56,
        PAGE_SPECTATE_CONFIRMED = 0x57,
        PAGE_58 = 0x58,
        PAGE_CONNECTING = 0x3E8,        // nothing but the ring of lights
    };
    enum SearchState : int32_t { SEARCH_NONE = 0, SEARCH_RUNNING = 1, SEARCH_OVER = 2, SEARCH_PINGS = 3 };
    enum SearchKind : int32_t { SEARCH_NO_KIND = 0, SEARCH_QUICK = 1, SEARCH_CUSTOM = 2, SEARCH_SPECTATE = 3 };
    /** The first four come from the texts of the game. */
    enum LobbyState : int32_t {
        LOBBY_NONE = 0,
        LOBBY_JOINING = 1,
        LOBBY_IN_LOBBY = 2,
        LOBBY_STARTING = 3,
        LOBBY_MATCH = 4,
        LOBBY_AFTER_MATCH = 5,
        LOBBY_FAILED = 6,               // the user is told why
    };
    enum HudJoinStep : int32_t { HUDJOIN_NONE = 0, HUDJOIN_LEAVING = 1, HUDJOIN_READY = 2, HUDJOIN_JOINING = 3 };
    /** Reasons for LOBBY_FAILED. */
    enum Failure : int32_t {
        FAILURE_HOSTING = 0,
        FAILURE_JOINING = 1,
        FAILURE_NOTHING_FOUND = 2,      // the user may make a match himself
        FAILURE_NOTHING_TO_WATCH = 3,
        FAILURE_STARTING = 4,
        FAILURE_MATCH_OVER = 5,         // for somebody who watches
    };
    enum { kMaxFound = pongLiveManager::kMaxFound, kMaxRows = 16, kMaxScreens = 8, kTextSize = 0x40 };
    static constexpr int kNoPing = 999999;

    /** A session that has been found. */
    struct Result {
        int32_t m_index = -1;           // +0x00  in the live manager
        int32_t m_ping = kNoPing;       // +0x04  milliseconds, one way

        static int Compare(const void* a, const void* b);
    };
    /** A line of the results of a match or tournament. */
    struct Row {
        const netCachedPlayer* m_pPlayer;   // +0x00  null for an unknown one
        int32_t m_reservedAfterPlayer;  // +0x04  purpose unknown
        int32_t m_rank;                 // +0x08  from 1, -1 while there is none
        bool m_hasQuit;                 // +0x0C
        int32_t m_gamesWon;             // +0x10
        int32_t m_gamesLost;            // +0x14
        int32_t m_roundsWon;            // +0x18
        int32_t m_roundsLost;           // +0x1C
        int32_t m_roundsTied;           // +0x20
    };
    struct RowList {
        Row m_rows[kMaxRows];           // +0x000
        int32_t m_count = 0;            // +0x240
    };
    /** One of the pictures that the user can page through after a match. */
    struct ResultScreen {
        enum Type : int32_t { EXHIBITION_RESULT = 1, TOURNAMENT_RESULT = 2, EXHIBITION_SCORE = 3, TOURNAMENT_SCORE = 4 };

        int32_t m_type;                 // +0x00
        int32_t m_round;                // +0x04  of a TOURNAMENT_SCORE
    };

    // pong_frontend_live.cpp
    void OnPageChanged(hudFrontEnd* hud);           // @ 0x822FC150
    void OnMainMenu();                              // @ 0x822FC970
    void UpdateSignIn();                            // @ 0x822FD580
    void AskToSignIn();                             // @ 0x822FE0C8
    static void OnSignInAnswered();                 // @ 0x822FE1E0
    void UpdateHudJoin();                           // @ 0x82300A88
    void JoinFromHud(const rage::rlSessionInfo& session, int controller, bool unk);    // @ 0x82300C28
    bool IsPageComplete();                          // @ 0x82303348
    bool LeaveLimbo(int32_t page, int32_t lobbyState);  // @ 0x82302508
    void GoToPage(int32_t page);                    // @ 0x82302670

    // pong_frontend_live_search.cpp
    void StartQuickMatch();                         // @ 0x822FCA80
    void HostMatch();                               // @ 0x822FCC70
    void ApplyProperties(pongMatchProperties& properties, bool isJoined);   // @ 0x822FCD48
    void JoinResult(int number);                    // @ 0x822FD200
    void WatchResult(int number);                   // @ 0x822FD310
    void StartSearch(int32_t kind, const pongMatchQuery& query);    // @ 0x822FD878
    void UpdateSearch();                            // @ 0x822FD930
    void UpdatePings();                             // @ 0x822FDBB8
    bool HavePings();                               // @ 0x822FDDC0
    void UpdateResults();                           // @ 0x822FDF10
    void ShowResult(int found, int line);           // @ 0x82300848
    bool IsRanked();                                // @ 0x82300FF8
    void FillQuery(pongMatchQuery& query, bool isSpectator);        // @ 0x82301098
    void FillProperties(pongMatchProperties& properties);           // @ 0x82301618

    // pong_frontend_live_lobby.cpp
    void ClearLobby();                              // @ 0x822FE240
    void UpdateLobby();                             // @ 0x822FE500
    void ShowExhibitionPlayers();                   // @ 0x822FE7C8
    void ShowTournamentPlayers();                   // @ 0x822FEB38
    void UpdateSpectatorLobby();                    // @ 0x822FEED0
    void ShowWatchedExhibition();                   // @ 0x822FF050
    void ShowWatchedTournament();                   // @ 0x822FF348
    void UpdateCharacter();                         // @ 0x822FF6D0
    void UpdateVariation();                         // @ 0x822FF958
    void UpdateLevel();                             // @ 0x822FFC28
    void ShowConnection(int line, pongLiveManager::Gamer* gamer);    // @ 0x822FFFF0
    static int GetVoiceIcon(pongLiveManager::Gamer* gamer);          // @ 0x823000B8
    void ShowVoice(int line, pongLiveManager::Gamer* gamer);         // @ 0x82300220
    void SetCharacterName(int line, int character);     // @ 0x82300288
    bool WantsGamerCard();                          // @ 0x82300E68
    bool WantsToWatch();                            // @ 0x82300EC8
    void ShowGamerCard(const netGamerId& gamer);    // @ 0x82300F90
    static void PublishCharacter();                 // @ 0x823023A0
    static int GetCharacter();                      // @ 0x823023F8
    static int GetVariation();                      // @ 0x82302480
    void ShowSpectatableMatches(int round);         // @ 0x82304678

    // pong_frontend_live_start.cpp
    void StartCountdown(float time);                // @ 0x82301C48
    void ShowCountdown();                           // @ 0x82301CC8
    float GetCountdown();                           // @ 0x82301DA8
    void EnterSync();                               // @ 0x82301E68
    void UpdateSync();                              // @ 0x82301F38
    void UpdateArbitration();                       // @ 0x823020A0
    void UpdateReady();                             // @ 0x82302278
    void UpdateLobbyState();                        // @ 0x823026E0
    void UpdateJoining();                           // @ 0x823028A8
    void UpdateStarting();                          // @ 0x82302D18
    void Fail(int32_t failure);                     // @ 0x82302EB0
    void UpdateFailure();                           // @ 0x82302FB0
    void ShowFailure();                             // @ 0x82303120
    static void OnFailureAnswered(pongFrontendLive* live);     // @ 0x82303328

    // pong_frontend_live_results.cpp
    void UpdateAfterMatch();                        // @ 0x82300308
    void ShowSpectators();                          // @ 0x823006E0
    void PrepareScreens();                          // @ 0x823033A0
    void ShowScreen(int screen);                    // @ 0x82303480
    void ShowExhibitionResult(RowList& rows);       // @ 0x82303660
    void ShowTournamentResult(RowList& rows);       // @ 0x82303A68
    void ShowExhibitionScore(RowList& rows);        // @ 0x82303F60
    void ShowTournamentScore(int round, RowList& rows);     // @ 0x823042D0

    // Expanded inline in the original, see pong_frontend_live_internal.hpp
    int ReadInt(const char* variable);
    bool ReadBool(const char* variable);
    void SetBool(const char* variable, bool value);
    void SetLine(const char* variable, int line, int32_t value);
    void SetLine(const char* variable, int line, const char* text);
    bool WantsFriends();
    void ShowFriends();
    void ClearCommands();
    void EnterLimbo(int32_t lobbyState);
    static void HideStatus();
    void StopCountdown();
    void SetPreviousPage(int32_t page);
    void ShowLobbyLine(int line, pongLiveManager::Gamer* gamer);
    void ShowSessionCard();

    int32_t m_searchState = SEARCH_NONE;            // +0x0004
    int32_t m_searchKind = SEARCH_NO_KIND;          // +0x0008
    bool m_mustLeave = false;                       // +0x000C  back to m_previousPage. Nothing sets it.
    bool m_hasLostLive = false;                     // +0x000D  the user is not signed in to Xbox Live any more
    int32_t m_lobbyState = LOBBY_NONE;              // +0x0010
    bool m_isQuickMatch;                            // +0x0014  try one result after the other; not initialised
    int32_t m_result;                               // +0x0018  the one that is tried
    uint32_t m_deadline;                            // +0x001C  for that, in ticks
    bool m_isCountdownRunning = false;              // +0x0020
    float m_countdownStart = 0.0f;                  // +0x0024  on the clock of the session
    int32_t m_hudJoinStep = HUDJOIN_NONE;           // +0x0028
    pongLiveManager::JoinRequest* m_pHudJoin;    // +0x002C  somebody wants to join another match from the HUD
    int32_t m_hudJoinDelay = 0;                     // +0x0030  frames
    char m_foundNames[kMaxFound][kTextSize];        // +0x0034
    char m_characterNames[kMaxRows][kTextSize];     // +0x0CB4  the movie keeps these and the next ones
    char m_gamerTags[kMaxRows][kTextSize];          // +0x10B4
    uint8_t m_reservedAfterGamerTags[0x80];         // +0x14B4  purpose unknown
    char m_levelName[kTextSize];                    // +0x1534
    char m_countdownText[kTextSize];                // +0x1574
    rage::swfCONTEXT* m_pMovie = nullptr;           // +0x15B4  null outside of Update
    int32_t m_page = PAGE_NONE;                     // +0x15B8  of the movie
    int32_t m_previousPage;                         // +0x15BC  where to go back to; not initialised
    uint8_t m_reservedAfterPreviousPage[4];         // +0x15C0  purpose unknown
    Result m_results[kMaxFound];                    // +0x15C4
    bool m_areResultsSorted;                        // +0x1754
    bool m_isInLimbo = false;                       // +0x1755  the ring of lights is shown
    int32_t m_failure;                              // +0x1758
    bool m_isFailureShown;                          // +0x175C
    bool m_isFailureAnswered;                       // +0x175D
    int32_t m_failureAnswer;                        // +0x1760  number of the button
    bool m_hasAskedToSignIn[4] = {};                // +0x1764  by controller
    RowList m_rows;                                 // +0x1768
    ResultScreen m_screens[kMaxScreens];            // +0x19AC
    int32_t m_screenCount = 0;                      // +0x19EC
    int32_t m_screen = 0;                           // +0x19F0
};
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
static_assert(sizeof(pongFrontendLive) == 0x19F4, "pongFrontendLive size");
#endif
