/**
 * pong_states.hpp — screen states and their contexts
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Credits (pong_states.cpp), dialog box (pong_dialog.cpp) and legal screen
 * (pong_legals.cpp) are typed. The other classes are generated skeletons:
 * vtable slots and addresses only, no parameters or base classes.
 */
#pragma once
#include <stdint.h>

// charViewCharData and charViewData moved to include/game/char_view.hpp
// See that file for full implementation

// The XML data nodes (creditsData, creditsSettings, frontendData, dialogData)
// are in pong_ui_data.hpp.

#include "pong_context.hpp"

class hudCredits;
class hudDialog;
class hudLegals;
class hudLogosScreen;

// ─────────────────────────────────────────────────────────────────────────────
// Credits
// ─────────────────────────────────────────────────────────────────────────────

/** Context of the credits screen, 0x20 bytes.  [vtables @ 0x8205EE04, sink 0x8205EE6C] */
class pongCreditsContext : public pongContextBase, public pongMessageSink {
public:
    pongCreditsContext() { RegisterMessageSink(this); }     // expanded inline in pongCreditsState::Init
    ~pongCreditsContext() override;                 // [0]  @ 0x82309C38; second base @ 0x8230A310
    bool OnActivate() override;                     // [11] @ 0x82309D38
    bool OnDeactivate() override;                   // [12] @ 0x82309E00 (shared with the dialog context)
    void OnUpdate() override;                       // [16] @ 0x82309E18
    void OnDraw() override;                         // [18] @ 0x82309F38
    virtual void LoadMovie();                       // [23] @ 0x82309CA0

    void Process(const pongMessage* message) override;    // sink [1] @ 0x82309FD0

    // Restarts the credits. Without the back prompt the current screen is
    // faded out first.
    void Restart(bool showBackPrompt);              //      @ 0x82309D68

    // the sink base is at +0x14
    hudCredits* m_pHud;                             // +0x18  not initialised, LoadMovie sets it
    uint8_t m_bLeaveRequested = 0;                  // +0x1C  set by message 0x2019
};

/** [vtable @ 0x8205EE7C] */
class pongCreditsState : public pongStateBase {
public:
    ~pongCreditsState() override;                   // [0]  @ 0x8230A000
    void onCreate(void* argument) override;           // [7]  @ 0x823057E8 (shared) (was OnCreate)
    void onDestroy() override;                      // [8]  @ 0x82306EA8 (shared) (was OnDestroy)
    void onEnterState(int previousState) override;  // [11] @ 0x8230A150 (was OnEnter)
    void onExitState(int nextState) override;       // [12] @ 0x8230A268 (was OnExit)
    const char* GetName() const override;           // [13] @ 0x82309C28
    void Init() override;                           // [14] @ 0x8230A068

    pongCreditsContext* m_pContext = nullptr;       // +0x08
};

/** The first state of the game after shInit.  [vtable @ 0x82059684] */
class pongBootState : public pongStateBase {
public:
    ~pongBootState() override {}                    // [0]
    void onCreate(void* /*argument*/) override {}   // [7]
    void onDestroy() override {}                    // [8]
    void onEnterState(int previousState) override;  // [11] @ 0x822C1220
    void onExitState(int /*nextState*/) override {}     // [12]
    const char* GetName() const override;           // [13] @ 0x822C1210
    void Init() override {}                         // [14]

private:
    /** Loads what the options of the command line ask for, then goes to the front end. @ 0x822C0EE8 */
    void LoadForTest();
};

// pongCharViewContext and pongCharViewState moved to include/game/char_view.hpp
// See that file for full implementation with proper inheritance and structure

// ─────────────────────────────────────────────────────────────────────────────
// Dialog box
// ─────────────────────────────────────────────────────────────────────────────

/** Context of the dialog box, 0x24 bytes.  [vtables @ 0x8205F31C, sink 0x8205F384] */
class pongDialogContext : public pongContextBase, public pongMessageSink {
public:
    ~pongDialogContext() override;                  // [0]  @ 0x8230C7A0; second base @ 0x8230CF88
    bool OnActivate() override;                     // [11] @ 0x82308A70 (shared with the pause context)
    bool OnDeactivate() override;                   // [12] @ 0x82309E00 (shared)
    void OnUpdate() override;                       // [16] @ 0x8230C8A8
    void OnDraw() override;                         // [18] @ 0x8230C918
    virtual void LoadMovie();                       // [23] @ 0x8230C808

    // Closes the current dialog when the event it reports makes it pointless.
    void Process(const pongMessage* message) override;    // sink [1] @ 0x8230C9A8

    // the sink base is at +0x14
    hudDialog* m_pHud = nullptr;                    // +0x18
    int32_t m_returnState = -1;                     // +0x1C  state to go back to
    uint8_t m_bSkipDraw = 0;                        // +0x20  leaves out the first draw after entering
};

/** [vtable @ 0x8205F2D4] */
class pongDialogState : public pongStateBase {
public:
    ~pongDialogState() override;                    // [0]  @ 0x8230CC20
    void onCreate(void* argument) override;           // [7]  @ 0x8230CC88 (was OnCreate)
    void onDestroy() override;                      // [8]  @ 0x8230CD60 (was OnDestroy)
    void onEnterState(int previousState) override;  // [11] @ 0x8230CDD0 (was OnEnter)
    void onExitState(int nextState) override;       // [12] @ 0x8230CED0 (was OnExit)
    const char* GetName() const override;           // [13] @ 0x8230C790
    void Init() override;                           // [14] @ 0x8230CCA0

    uint8_t m_bWasDialogOpen = 0;                   // +0x08  gameLoop +0x1ED as found on entry
    pongDialogContext* m_pContext = nullptr;        // +0x0C
};

// ─────────────────────────────────────────────────────────────────────────────
// Legal screen
// ─────────────────────────────────────────────────────────────────────────────

/** Context of the legal screen, 0x1C bytes.  [vtable @ 0x8205F8FC] */
class pongLegalsContext : public pongContextBase {
public:
    ~pongLegalsContext() override;                  // [0]  @ 0x82310ED0
    bool OnDeactivate() override;                   // [12] @ 0x82310F60
    void OnUpdate() override;                       // [16] @ 0x82310FB8
    void OnDraw() override;                         // [18] @ 0x82311070

    hudLegals* m_pHud = nullptr;                    // +0x14
    uint8_t m_bQuitSent = 0;                        // +0x18  a button was pressed, the movie was told to end

private:
    void PollButtons();                             //      @ 0x82311098
};

/** [vtable @ 0x8205F964] */
class pongLegalsState : public pongStateBase {
public:
    void onCreate(void* argument) override;           // [7]  @ 0x823057E8 (shared) (was OnCreate)
    void onDestroy() override;                      // [8]  @ 0x82306EA8 (shared) (was OnDestroy)
    void onEnterState(int previousState) override;  // [11] @ 0x82311280 (was OnEnter)
    void onExitState(int nextState) override;       // [12] @ 0x82311368 (was OnExit)
    const char* GetName() const override;           // [13] @ 0x82310EC0
    void Init() override;                           // [14] @ 0x823111A8

    pongLegalsContext* m_pContext = nullptr;        // +0x08
};

// pongLoadingContext and pongLoadingState are in pong_loading.hpp.

// ── pongLogosContext  [vtable @ 0x8205E564] ──────────────────────────
class pongLogosState;

class pongLogosContext : public pongContextBase {
public:
    explicit pongLogosContext(pongLogosState* state) : m_pState(state) {}

    void OnReset() override;                        // [14] @ 0x82306D48
    void OnUpdate() override;                       // [16] @ 0x82306D58
    void OnDraw() override;                         // [18] @ 0x82306DA8

    pongLogosState* m_pState;                       // +0x14
    hudLogosScreen* m_pHud = nullptr;               // +0x18
    uint8_t m_reservedFlag = 1;                     // +0x1C  purpose unknown; only ever set
};

// ── pongLogosState  [vtable @ 0x8205E51C] ──────────────────────────
class pongLogosState : public pongStateBase {
public:
    void onCreate(void* argument) override;           // [7]  @ 0x823057E8 (shared) (was OnCreate)
    void onDestroy() override;                      // [8]  @ 0x82306EA8 (shared) (was OnDestroy)
    void onEnterState(int previousState) override;  // [11] @ 0x82306F18 (was OnEnter)
    void onExitState(int nextState) override;       // [12] @ 0x82306FD8 (was OnExit)
    const char* GetName() const override;           // [13] @ 0x82306D38
    void Init() override;                           // [14] @ 0x82306DB8

    pongLogosContext* m_pContext = nullptr;         // +0x08
};
