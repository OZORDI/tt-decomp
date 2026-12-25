/**
 * hud_loading.hpp — the loading screens
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * While the game loads, the render thread is stopped and a thread of the
 * context runs the screen by calling RunFrame.
 */
#pragma once

#include "hud.hpp"

/** Before a match.  [vtables @ 0x82062174, 0x820621B8] 0x1250 bytes */
class hudLoadingScreen : public hudFlashBase {
public:
    /** Something the player can look at while the game loads. */
    class interactiveState : public rage::datBase {
    public:
        virtual void SetScreen(hudLoadingScreen* screen) { m_pScreen = screen; }    // [1] @ 0x8239CA28
        virtual void Enter(int controller) = 0;     // [2]
        virtual void Update() = 0;                  // [3]
        virtual void Draw() = 0;                    // [4]
        virtual bool IsFinished() = 0;              // [5]
        /** The game is loaded: tells the screen to close. */
        virtual void Close() {}                     // [6]
        virtual void Leave() = 0;                   // [7]

        hudLoadingScreen* m_pScreen;                // +0x04
    };

    /** Reads the help tips, in the dialog screen.  [vtable @ 0x820621C8] 0x18 bytes */
    class interactiveTips : public interactiveState {
    public:
        void Enter(int controller) override;        // [2] @ 0x8231DF60
        void Update() override;                     // [3] @ 0x8231DFF8
        void Draw() override;                       // [4] @ 0x8231E010
        bool IsFinished() override;                 // [5] @ 0x8231E028
        void Leave() override;                      // [7] @ 0x8231E080

        bool m_bWasDialogOpen = false;              // +0x08
        int32_t m_tip;                              // +0x0C  position in helpTipsManager
        int32_t m_controller;                       // +0x10
        bool m_bClose;                              // +0x14

    private:
        /** Orders the dialog of the current tip. @ 0x8231E0A0 */
        void ShowTip();
        /** The gamer has left the dialog: goes to the next or the previous tip. @ 0x8231E240 */
        void OnDialogClosed();
    };

    /** The screen of the unlocked items.  [vtable @ 0x820621F0] 8 bytes */
    class interactiveUnlocks : public interactiveState {
    public:
        void Enter(int controller) override;        // [2] @ 0x8231E2D0
        void Update() override;                     // [3] @ 0x8231E378
        void Draw() override;                       // [4] @ 0x8231E440
        bool IsFinished() override;                 // [5] @ 0x8231E470
        void Close() override;                      // [6] @ 0x8231E480
        void Leave() override;                      // [7] @ 0x8231E498
    };

    /** The statistics.  [vtable @ 0x82062218] 8 bytes */
    class interactiveStats : public interactiveState {
    public:
        void Enter(int controller) override;        // [2] @ 0x8231E530
        void Update() override;                     // [3] @ 0x8231E570
        void Draw() override;                       // [4] @ 0x8231E5E8
        bool IsFinished() override;                 // [5] @ 0x8231E618
        void Close() override;                      // [6] @ 0x8231E6B0
        void Leave() override;                      // [7] @ 0x8231E6C8

    private:
        void UpdateTitle();                         // @ 0x8231E628
    };

    hudLoadingScreen();                 //      @ 0x8231B2C0
    ~hudLoadingScreen() override;       // [0]  @ 0x8231E6E0 (body 0x8231B438)
    void Update() override;             // [2]  @ 0x8231C748
    void OnEnter() override;            // [5]  @ 0x8231B6C8
    void Draw() override;               // [6]  @ 0x8231C9B8
    void Render(int pass) override;       // renderable [0] @ 0x8231E9E0
    /** Empty in the game; named after its only caller, pongLoadingContext::OnActivate. */
    virtual void OnContextActivated() {}  // [8]
    virtual void LoadMovie(const char* name);   // [9]  @ 0x8231B5B0
    /** One frame of the loading thread. */
    virtual void RunFrame();            // [10] @ 0x8231CA20
    virtual void OnLoadComplete();      // [11] @ 0x8231CC58
    /** The movie has ended. */
    virtual bool IsFinished();          // [12] @ 0x8231CD20
    /** Closes the help tips. */
    virtual void CloseTips();           // [13] @ 0x8231CD40
    virtual bool IsReadyToContinue();   // [14] @ 0x8231B2B8

    /** Tells the game once that this player is ready. With `wait` the thread then rests for a while. @ 0x8231DEE8 */
    void PostReady(bool wait);

    enum { PANEL_NONE = -1, PANEL_TIPS = 0, PANEL_UNLOCKS = 1, PANEL_STATS = 2, PANEL_COUNT = 3 };
    enum Phase : int32_t {
        PHASE_LOADING = 0,
        PHASE_CLOSING_PANEL = 1,        // the movie wants to end; waits for the panel
        PHASE_LEAVING = 2,              // the movie runs its last animation
        PHASE_FINISHED = 3,
    };
    enum { kTextSize = 0x40, kTipSize = 0x400, kTourneyCount = 3, kRankCount = 8, kNameSize = 0x20, kGamerCount = 8 };

    int32_t m_activePanel;              // +0x0060
    interactiveState* m_pPanels[PANEL_COUNT];   // +0x0064
    bool m_reservedFlag;                // +0x0070  cleared by OnEnter; purpose unknown
    void* m_hUpdateAudio;               // +0x0074  event: the loading thread has to update the sounds
    void* m_hPortraitsLoaded;           // +0x0078  event
    bool m_bFirstEnter;                 // +0x007C
    char m_player1Name[kTextSize];      // +0x007D  the movie keeps pointers to all texts
    char m_player2Name[kTextSize];      // +0x00BD
    char m_levelName[kTextSize];        // +0x00FD
    char m_tipText[kTipSize];           // +0x013D
    char m_progressionText[kTextSize];  // +0x053D
    char m_tournamentHeading[kTextSize];    // +0x057D
    char m_loadingText[kTextSize];      // +0x05BD
    char m_continueText[kTextSize];     // +0x05FD
    char m_controlsText[kTextSize];     // +0x063D
    char m_matchUpsText[kTextSize];     // +0x067D
    char m_roundResultsText[kTextSize]; // +0x06BD
    char m_standingsText[kTextSize];    // +0x06FD
    char m_versusText[kTextSize];       // +0x073D
    char m_gamerTagText[kTextSize];     // +0x077D
    char m_winsText[kTextSize];         // +0x07BD
    char m_lossesText[kTextSize];       // +0x07FD
    char m_tiesText[kTextSize];         // +0x083D
    char m_rankText[kTextSize];         // +0x087D
    char m_finalText[kTextSize];        // +0x08BD
    char m_statsPrompt[kTextSize];      // +0x08FD
    char m_unlocksPrompt[kTextSize];    // +0x093D
    char m_tipsPrompt[kTextSize];       // +0x097D
    char m_controllerPrompt[kTextSize]; // +0x09BD
    char m_backPrompt[kTextSize];       // +0x09FD
    char m_nextProfilePrompt[kTextSize];        // +0x0A3D
    char m_previousProfilePrompt[kTextSize];    // +0x0A7D
    char m_nextTipPrompt[kTextSize];    // +0x0ABD
    char m_previousTipPrompt[kTextSize];        // +0x0AFD
    char m_circuitText[kTextSize];      // +0x0B3D
    char m_welcomeText[kTextSize];      // +0x0B7D
    char m_matchInfo[kTextSize];        // +0x0BBD
    char m_nextOpponentText[kTextSize]; // +0x0BFD
    char m_spinText[kTextSize];         // +0x0C3D
    char m_speedText[kTextSize];        // +0x0C7D
    char m_powerText[kTextSize];        // +0x0CBD
    char m_accuracyText[kTextSize];     // +0x0CFD
    char m_tourneyNames[kTourneyCount][kTextSize];  // +0x0D3D
    char m_rankNames[kRankCount][kTextSize];        // +0x0DFD
    char (*m_pCharacterNames)[kTextSize];   // +0x1000  one for each character and "random"
    uint16_t m_characterNameCount;      // +0x1004
    uint16_t m_characterNameCapacity;   // +0x1006
    bool m_bDrawPortraits;              // +0x1008
    bool m_bReadyToContinue;            // +0x1009
    int32_t m_tip;                      // +0x100C  the tip that the movie shows, -1 = none
    bool m_bReadyPosted;                // +0x1010
    Phase m_phase;                      // +0x1014

protected:
    /** What the movie says about the pictures behind it. */
    struct PortraitState {
        int32_t m_slot;                 // +0x00  see PortraitManager
        int32_t m_index;                // +0x04
        int32_t m_otherSlot;            // +0x08  the picture to fade from or to, -1 = none
        int32_t m_otherIndex;           // +0x0C
        float m_blend;                  // +0x10  1 = only the first picture
        float m_blur;               // +0x14
        bool m_bVisible;                // +0x18
    };

    void UpdatePortraits();                     // @ 0x8231C410
    void DrawPortraits();                       // @ 0x8231C5F0
    void ResetPortraits();                      // expanded inline
    /** Values of "LOADING_TYPE". The names are the original ones, from the script of the movie "ladderload". */
    enum LoadingType : int {
        OFFLINE_EXHIBITION = 0,
        ONLINE_EXHIBITION = 1,
        OFFLINE_TOURNAMENT = 2,
        ONLINE_TOURNAMENT_1 = 3,    // before the first round
        ONLINE_TOURNAMENT_2 = 4,    // between the rounds
    };
    void SetLoadingType(int type);              // expanded inline

    PortraitState m_portraits[2];       // +0x1018  for each of the frames that are drawn in parallel
    char m_gamerCharacters[kGamerCount][kNameSize]; // +0x1050  names of the characters in a round robin
    char m_gamerNames[kGamerCount][kNameSize];      // +0x1150

private:
    void LoadTexts();                           // @ 0x8231BD58
    void SetUpTournament();                     // @ 0x8231CD60
    void SetUpRoundRobin();                     // @ 0x8231D300
    void UpdatePanels();                        // @ 0x8231DC58
    void UpdateThread();                        // @ 0x8231CA58
    void DrawThread();                          // @ 0x8231CB78
    interactiveState* GetActivePanel() const {
        return m_activePanel >= 0 && m_activePanel < PANEL_COUNT ? m_pPanels[m_activePanel] : nullptr;
    }
};

/** Before the training mode.  [vtables @ 0x82062244, 0x82062288] 0x1510 bytes */
class hudTrainingLoadScreen : public hudLoadingScreen {
public:
    void Update() override;             // [2]  @ 0x8231E990
    void OnEnter() override;            // [5]  @ 0x8231E730
    void LoadMovie(const char* name) override;  // [9]  @ 0x8231ECA8
    void RunFrame() override;           // [10] @ 0x8231EA20
    void OnLoadComplete() override;     // [11] @ 0x8231EBB0
    bool IsFinished() override;         // [12] @ 0x8231EC38

private:
    void UpdateThread();                        // @ 0x8231EAB8

    char m_modeText[kTextSize];         // +0x1250
    char m_descriptionText[0x200];      // +0x1290
    char m_trainingLoadingText[kTextSize];      // +0x1490
    char m_trainingLevelText[kTextSize];        // +0x14D0
};
