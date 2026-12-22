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
    ~pongCreditsContext() override;                 // [0]  @ 0x82309C38
    bool OnActivate() override;                     // [11] @ 0x82309D38
    bool OnDeactivate() override;                   // [12] @ 0x82309E00 (shared with the dialog context)
    void OnUpdate() override;                       // [16] @ 0x82309E18
    void OnDraw() override;                         // [18] @ 0x82309F38
    virtual void LoadMovie();                       // [23] @ 0x82309CA0

    void OnMessage(const pongMessage* message) override;    // sink [1] @ 0x82309FD0

    // Restarts the credits. Without the back prompt the current screen is
    // faded out first.
    void Restart(bool showBackPrompt);              //      @ 0x82309D68

    // the sink base is at +0x14
    hudCredits* m_pHud = nullptr;                   // +0x18
    uint8_t m_bLeaveRequested = 0;                  // +0x1C  set by message 0x2019
};

/** [vtable @ 0x8205EE7C] */
class pongCreditsState : public pongStateBase {
public:
    ~pongCreditsState() override;                   // [0]  @ 0x8230A000
    void onCreate(int argument) override;           // [7]  @ 0x823057E8 (shared) (was OnCreate)
    void onDestroy() override;                      // [8]  @ 0x82306EA8 (shared) (was OnDestroy)
    void onEnterState(int previousState) override;  // [11] @ 0x8230A150 (was OnEnter)
    void onExitState(int nextState) override;       // [12] @ 0x8230A268 (was OnExit)
    const char* GetName() const override;           // [13] @ 0x82309C28
    void Init() override;                           // [14] @ 0x8230A068

    pongCreditsContext* m_pContext = nullptr;       // +0x08
};

// ─────────────────────────────────────────────────────────────────────────────
// pongAttractState  [vtable @ 0x8205E0AC]
//
// Older declaration with only some of the slots; char_view.hpp has another one.
// ─────────────────────────────────────────────────────────────────────────────
struct pongAttractState {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void onCreate();  // [7] @ 0x823057e8 (was Reset)
    virtual void onDestroy();  // [8] @ 0x82306ea8 (was Shutdown)
    virtual void onEnterState();  // [11] @ 0x823058e0 (was OnEnter)
    virtual void onExitState();  // [12] @ 0x823059a8 (was OnExit)
    virtual void GetName();  // [13] @ 0x82305a60
    virtual void ProcessInput();  // [14] @ 0x82305800
};

// ── hsmState  [7 vtables — template/MI] ──────────────────────────
struct hsmState {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~hsmState();                  // [0] @ 0x823b3d30
    virtual void vfn_2();  // [2] @ 0x823ed280
    virtual void Start();  // [3] @ 0x823ed290
    virtual void Stop();  // [4] @ 0x823e8d58
    virtual void OnExit();  // [12] @ 0x823ed3a0

    // Non-virtual methods
    void GetFullStatePath(char* buf, unsigned int bufSize) const;
    void Reset();
};

// ── pongAttractContext  [2 vtables — template/MI] ──────────────────────────
struct pongAttractContext {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~pongAttractContext();                  // [0] @ 0x823055a0
    virtual void OnEnterCredits();  // [16] @ 0x82305600
    virtual void OnExitCredits();  // [18] @ 0x82305790
};

// ── pongBootState  [vtable @ 0x82059684] ──────────────────────────
struct pongBootState {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void onEnterState();  // [11] @ 0x822c1220 (was OnEnter)
    virtual void GetName();  // [13] @ 0x822c1210
};

// pongCharViewContext and pongCharViewState moved to include/game/char_view.hpp
// See that file for full implementation with proper inheritance and structure

// ─────────────────────────────────────────────────────────────────────────────
// Dialog box
// ─────────────────────────────────────────────────────────────────────────────

/** Context of the dialog box, 0x24 bytes.  [vtables @ 0x8205F31C, sink 0x8205F384] */
class pongDialogContext : public pongContextBase, public pongMessageSink {
public:
    ~pongDialogContext() override;                  // [0]  @ 0x8230C7A0
    bool OnActivate() override;                     // [11] @ 0x82308A70 (shared with the pause context)
    bool OnDeactivate() override;                   // [12] @ 0x82309E00 (shared)
    void OnUpdate() override;                       // [16] @ 0x8230C8A8
    void OnDraw() override;                         // [18] @ 0x8230C918
    virtual void LoadMovie();                       // [23] @ 0x8230C808

    // Closes the current dialog when the event it reports makes it pointless.
    void OnMessage(const pongMessage* message) override;    // sink [1] @ 0x8230C9A8

    // the sink base is at +0x14
    hudDialog* m_pHud = nullptr;                    // +0x18
    int32_t m_returnState = -1;                     // +0x1C  state to go back to
    uint8_t m_bSkipDraw = 0;                        // +0x20  leaves out the first draw after entering
};

/** [vtable @ 0x8205F2D4] */
class pongDialogState : public pongStateBase {
public:
    ~pongDialogState() override;                    // [0]  @ 0x8230CC20
    void onCreate(int argument) override;           // [7]  @ 0x8230CC88 (was OnCreate)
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
    void onCreate(int argument) override;           // [7]  @ 0x823057E8 (shared) (was OnCreate)
    void onDestroy() override;                      // [8]  @ 0x82306EA8 (shared) (was OnDestroy)
    void onEnterState(int previousState) override;  // [11] @ 0x82311280 (was OnEnter)
    void onExitState(int nextState) override;       // [12] @ 0x82311368 (was OnExit)
    const char* GetName() const override;           // [13] @ 0x82310EC0
    void Init() override;                           // [14] @ 0x823111A8

    pongLegalsContext* m_pContext = nullptr;        // +0x08
};

// ── pongLoadingContext  [vtable @ 0x8205E8BC] ──────────────────────────
struct pongLoadingContext {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void OnEnter();  // [11] @ 0x823078a8
    virtual void OnEnterCredits();  // [16] @ 0x82307a18
    virtual void OnExitCredits();  // [18] @ 0x82307b00
    virtual void vfn_23();  // [23] @ 0x823078e0
    virtual void vfn_24();  // [24] @ 0x82307980
    virtual void vfn_25();  // [25] @ 0x823079c8
    virtual void vfn_26();  // [26] @ 0x823079d8
    virtual void vfn_27();  // [27] @ 0x82307a00
    virtual void vfn_28();  // [28] @ 0x82307b28
    virtual void vfn_29();  // [29] @ 0x82307d30
    virtual void vfn_30();  // [30] @ 0x82307f48
    virtual void vfn_31();  // [31] @ 0x82308008
};

// ── pongLoadingState  [vtable @ 0x8205E874] ──────────────────────────
struct pongLoadingState {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void onCreate();  // [7] @ 0x82308440 (was Reset)
    virtual void onDestroy();  // [8] @ 0x823085a8 (was Shutdown)
    virtual void onEnterState();  // [11] @ 0x82308660 (was OnEnter)
    virtual void onExitState();  // [12] @ 0x823087d8 (was OnExit)
    virtual void GetName();  // [13] @ 0x82308938
    virtual void ProcessInput();  // [14] @ 0x82308498
};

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
    uint8_t m_unk1C = 1;                            // +0x1C
};

// ── pongLogosState  [vtable @ 0x8205E51C] ──────────────────────────
class pongLogosState : public pongStateBase {
public:
    void onCreate(int argument) override;           // [7]  @ 0x823057E8 (shared) (was OnCreate)
    void onDestroy() override;                      // [8]  @ 0x82306EA8 (shared) (was OnDestroy)
    void onEnterState(int previousState) override;  // [11] @ 0x82306F18 (was OnEnter)
    void onExitState(int nextState) override;       // [12] @ 0x82306FD8 (was OnExit)
    const char* GetName() const override;           // [13] @ 0x82306D38
    void Init() override;                           // [14] @ 0x82306DB8

    pongLogosContext* m_pContext = nullptr;         // +0x08
};

// ── pongPauseContext  [2 vtables — template/MI] ──────────────────────────
struct pongPauseContext {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~pongPauseContext();                  // [0] @ 0x82308a08
    virtual void OnEnter();  // [11] @ 0x82308a70
    virtual void OnEnterCredits();  // [16] @ 0x82308b68
    virtual void OnExitCredits();  // [18] @ 0x82308d20
    virtual void vfn_23();  // [23] @ 0x82308ad0
};

// ── pongPauseState  [vtable @ 0x8205EA6C] ──────────────────────────
struct pongPauseState {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~pongPauseState();                  // [0] @ 0x82308fe8
    virtual void onEnterState();  // [11] @ 0x82309108 (was OnEnter)
    virtual void onExitState();  // [12] @ 0x82309250 (was OnExit)
    virtual void GetName();  // [13] @ 0x823089f8
    virtual void ProcessInput();  // [14] @ 0x82309050
};

// ── pongTrainingLoadingContext  [vtable @ 0x8205E944] ──────────────────────────
struct pongTrainingLoadingContext {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void vfn_23();  // [23] @ 0x82308350
    virtual void vfn_28();  // [28] @ 0x823080d0
    virtual void vfn_29();  // [29] @ 0x823081e8
};

// ── pongTrainingUIContext  [2 vtables — template/MI] ──────────────────────────
struct pongTrainingUIContext {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~pongTrainingUIContext();                  // [0] @ 0x82307080
    virtual void OnEnter();  // [11] @ 0x82307120
    virtual void OnExit();  // [12] @ 0x82307180
    virtual void OnEnterCredits();  // [16] @ 0x823071b8
    virtual void OnExitCredits();  // [18] @ 0x823072e0
    virtual void vfn_23();  // [23] @ 0x82307420
};

// ── pongTrainingUIState  [vtable @ 0x8205E68C] ──────────────────────────
struct pongTrainingUIState {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~pongTrainingUIState();                  // [0] @ 0x82307520
    virtual void onDestroy();  // [8] @ 0x823075a8 (was Shutdown)
    virtual void onExitState();  // [12] @ 0x82307728 (was OnExit)
    virtual void GetName();  // [13] @ 0x82307070
    virtual void ProcessInput();  // [14] @ 0x823077e0
};

// ── rlConcreteStatsView  [2 vtables — template/MI] ──────────────────────────
struct rlConcreteStatsView {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~rlConcreteStatsView();                  // [0] @ 0x82336fb0
};

// ─────────────────────────────────────────────────────────────────────────────
// dialogManager  [vtable @ 0x8205B0D0 / secondary @ 0x8205B0DC]
//
// RTTI-declared class with no observable implementation.
// Multiple-inheritance layout (2 vtables) but no virtual methods, field accesses,
// or instantiation sites found in the binary.
//
// This appears to be an unused class - likely a planned feature that was never
// implemented or a development artifact that remained in the RTTI data.
//
// Status: UNUSED - No implementation required (no code references this class)
// ─────────────────────────────────────────────────────────────────────────────
struct dialogManager {
    // Primary vtable @ 0x8205B0D0 (12 bytes)
    // Secondary vtable @ 0x8205B0DC (16 bytes)
    // No virtual methods beyond base class
    // No field accesses observed
    // No global instances
    // No references in recomp output
};
