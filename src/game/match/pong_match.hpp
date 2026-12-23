/**
 * pong_match.hpp — gmLogicSpectator, the logic of a match that is only watched
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * TODO: only the vtables are listed. Many slots hold functions of the states of gmLogicSinglesMatch
 * (singles_match_states.hpp).
 */
#pragma once
#include <stdint.h>

// ── gmLogicSpectator ──────────────────────────
struct gmLogicSpectator {
    void**      vtable;                 // +0x00
    uint32_t    field_0x04;             // +0x04
    void**      m_stateArray;           // +0x08 - Array of state handlers
    uint32_t    m_currentStateIndex;    // +0x0C - Current state index
    uint32_t    field_0x10;             // +0x10
    uint32_t    field_0x14;             // +0x14
    uint32_t    m_isSpectatingLocalPlayer; // +0x18 - Boolean flag
    uint32_t    field_0x1C;             // +0x1C
    uint32_t    field_0x20;             // +0x20
    uint32_t    field_0x24;             // +0x24
    uint32_t    field_0x28;             // +0x28
    void*       m_pGameObject;          // +0x2C - Pointer to game object
    uint32_t    field_0x30;             // +0x30
    uint32_t    field_0x34;             // +0x34
    uint32_t    m_spectatorModeActive;  // +0x38 - Spectator mode flag

    // ── virtual methods ──
    virtual void Reset();  // [3] @ 0x8238c860 (was vfn_3)
    virtual void Update();  // [4] @ 0x8238c1e0 (was vfn_4)
    virtual void CreateStates();  // [8] @ 0x8238c230 (was vfn_8)
    virtual void onPreUpdate();  // [11] @ 0x8238c0e8 (was OnEnter)
    virtual void onPostUpdate();  // [12] @ 0x8238c1a0 (was vfn_12)
    virtual void onIsStateChangeOK();  // [13] @ 0x8238c958 (was GetName)
    virtual void vfn_17();  // [17] @ 0x8238c8e8
    virtual void Process(void* event);       // [18] @ 0x8238d660 (was ProcessEvent)
    virtual void PostLoadProperties();  // [20] @ 0x8238d990

    // ── non-virtual methods (from debug strings) ──
    void stateReplay();
};

namespace gmLogicSpectatorStates {

// ── gmLogicSpectator::stateAwaitReturnHit  [vtable @ 0x8206BBFC] ──────────────────────────
struct stateAwaitReturnHit {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void onEnterState();  // [11] @ 0x8238edb0 (was OnEnter)
    virtual void GetName();  // [13] @ 0x82101f50
    virtual void IsStateChangeOK();  // [15] @ 0x82103ea0 (was vfn_15)
    virtual void Process();  // [16] @ 0x82103ec0 (was vfn_16)
};

// ── gmLogicSpectator::stateInit  [vtable @ 0x8206B97C] ──────────────────────────
struct stateInit {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void onUpdate();  // [10] @ 0x8238dbe8 (was vfn_10)
    virtual void onEnterState();  // [11] @ 0x821036a0 (was OnEnter)
    virtual void onExitState();  // [12] @ 0x82106b18 (was vfn_12)
    virtual void GetName();  // [13] @ 0x823d1958
    virtual void vfn_14();  // [14] @ 0x823d1f70
    virtual void IsStateChangeOK();  // [15] @ 0x821071f0 (was vfn_15)
    virtual void Process();  // [16] @ 0x821037a8 (was vfn_16)
    virtual void SetNextState();  // [17] @ 0x82106bb8 (was vfn_17)
    virtual void vfn_18();  // [18] @ 0x82107040
};

// ── gmLogicSpectator::stateMatchEnded  [vtable @ 0x8206BE2C] ──────────────────────────
struct stateMatchEnded {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void onEnterState();  // [11] @ 0x82390280 (was OnEnter)
    virtual void onExitState();  // [12] @ 0x82390378 (was vfn_12)
    virtual void GetName();  // [13] @ 0x82390448
    virtual void Process();  // [16] @ 0x823903c8 (was vfn_16)
};

// ── gmLogicSpectator::statePostGame  [vtable @ 0x8206BDDC] ──────────────────────────
struct statePostGame {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void onUpdate();  // [10] @ 0x8210bbd8 (was vfn_10)
    virtual void onEnterState();  // [11] @ 0x8210b988 (was OnEnter)
    virtual void GetName();  // [13] @ 0x8210bd48
    virtual void vfn_14();  // [14] @ 0x8210be90
    virtual void IsStateChangeOK();  // [15] @ 0x8210bd20 (was vfn_15)
    virtual void Process();  // [16] @ 0x8210bc70 (was vfn_16)
};

// ── gmLogicSpectator::statePostPoint  [vtable @ 0x8206BCEC] ──────────────────────────
struct statePostPoint {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void onUpdate();  // [10] @ 0x821042b0 (was vfn_10)
    virtual void onEnterState();  // [11] @ 0x821041e8 (was OnEnter)
    virtual void onExitState();  // [12] @ 0x8210a3b8 (was vfn_12)
    virtual void GetName();  // [13] @ 0x82101f70
    virtual void vfn_14();  // [14] @ 0x8210a518
    virtual void IsStateChangeOK();  // [15] @ 0x821044f0 (was vfn_15)
    virtual void Process();  // [16] @ 0x8210a698 (was vfn_16)
};

// ── gmLogicSpectator::statePostPointCS  [vtable @ 0x8206BD8C] ──────────────────────────
struct statePostPointCS {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void onReset();  // [9] @ 0x8210b410 (was vfn_9)
    virtual void onUpdate();  // [10] @ 0x8238fd60 (was vfn_10)
    virtual void onEnterState();  // [11] @ 0x8210b420 (was OnEnter)
    virtual void onExitState();  // [12] @ 0x8238fd58 (was vfn_12)
    virtual void GetName();  // [13] @ 0x8210b690
    virtual void IsStateChangeOK();  // [15] @ 0x8210b670 (was vfn_15)
    virtual void Process();  // [16] @ 0x8210b568 (was vfn_16)
};

// ── gmLogicSpectator::statePreGame  [vtable @ 0x8206BA1C] ──────────────────────────
struct statePreGame {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void onEnterState();  // [11] @ 0x821073e8 (was OnEnter)
    virtual void GetName();  // [13] @ 0x8238df80
    virtual void IsStateChangeOK();  // [15] @ 0x821073d0 (was vfn_15)
};

// ── gmLogicSpectator::statePreGameSync  [vtable @ 0x8206BA6C] ──────────────────────────
struct statePreGameSync {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void onUpdate();  // [10] @ 0x8238e258 (was vfn_10)
    virtual void onEnterState();  // [11] @ 0x8238df90 (was OnEnter)
    virtual void onExitState();  // [12] @ 0x8238e118 (was vfn_12)
    virtual void GetName();  // [13] @ 0x8238e520
    virtual void vfn_14();  // [14] @ 0x8238e530
    virtual void IsStateChangeOK();  // [15] @ 0x8238e4f8 (was vfn_15)
};

// ── gmLogicSpectator::statePreInit  [vtable @ 0x8206B92C] ──────────────────────────
struct statePreInit {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~statePreInit();                  // [0] @ 0x823083f8
    virtual void Create(int flags); // [1] @ 0x82222d48 (was ScalarDtor)
    virtual void Destroy();  // [2] @ 0x82222d68 (was vfn_2)
    virtual void Reset();  // [3] @ 0x82222d78 (was vfn_3)
    virtual void Update();  // [4] @ 0x82222d88 (was vfn_4)
    virtual void EnterState();  // [5] @ 0x82228bd8 (was vfn_5)
    virtual void ExitState();  // [6] @ 0x82494130 (was vfn_6)
    virtual void onEnterState();  // [11] @ 0x82103628 (was OnEnter)
    virtual void onExitState();  // [12] @ 0x8238da18 (was vfn_12)
    virtual void GetName();  // [13] @ 0x82101f10
    virtual void IsStateChangeOK();  // [15] @ 0x82103688 (was vfn_15)
};

// ── gmLogicSpectator::statePreMatch  [vtable @ 0x8206B9CC] ──────────────────────────
struct statePreMatch {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void onEnterState();  // [11] @ 0x82107260 (was OnEnter)
    virtual void GetName();  // [13] @ 0x8238ddc8
    virtual void vfn_14();  // [14] @ 0x821070c0
    virtual void IsStateChangeOK();  // [15] @ 0x8238dd98 (was vfn_15)
    virtual void Process();  // [16] @ 0x82107378 (was vfn_16)
};

// ── gmLogicSpectator::statePreServe  [vtable @ 0x8206BABC] ──────────────────────────
struct statePreServe {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void onEnterState();  // [11] @ 0x82107cd0 (was OnEnter)
    virtual void GetName();  // [13] @ 0x8238e860
    virtual void IsStateChangeOK();  // [15] @ 0x82107cb8 (was vfn_15)
    virtual void Process();  // [16] @ 0x82107d50 (was vfn_16)
};

// ── gmLogicSpectator::stateQuit  [vtable @ 0x8206BE7C] ──────────────────────────
struct stateQuit {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void onUpdate();  // [10] @ 0x82390510 (was vfn_10)
    virtual void onEnterState();  // [11] @ 0x82390458 (was OnEnter)
    virtual void GetName();  // [13] @ 0x82390588
};

// ── gmLogicSpectator::stateReplay  [vtable @ 0x8206BD3C] ──────────────────────────
struct stateReplay {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void onUpdate();  // [10] @ 0x8210b170 (was vfn_10)
    virtual void onExitState();  // [12] @ 0x8210b138 (was vfn_12)
    virtual void GetName();  // [13] @ 0x8210b400
    virtual void vfn_14();  // [14] @ 0x8210af70
    virtual void IsStateChangeOK();  // [15] @ 0x8210b3e0 (was vfn_15)
    virtual void Process();  // [16] @ 0x8210b398 (was vfn_16)
};

// ── gmLogicSpectator::stateReturnHit  [vtable @ 0x8206BC4C] ──────────────────────────
struct stateReturnHit {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void onEnterState();  // [11] @ 0x82109560 (was OnEnter)
    virtual void GetName();  // [13] @ 0x82101f60
    virtual void IsStateChangeOK();  // [15] @ 0x82103fc0 (was vfn_15)
    virtual void Process();  // [16] @ 0x82103fd8 (was vfn_16)
    virtual void PostLoadProperties();  // [20] @ 0x82109a10
};

// ── gmLogicSpectator::stateScoring  [vtable @ 0x8206BC9C] ──────────────────────────
struct stateScoring {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void onEnterState();  // [11] @ 0x8238f150 (was OnEnter)
    virtual void GetName();  // [13] @ 0x8238f1b0
    virtual void IsStateChangeOK();  // [15] @ 0x8238f190 (was vfn_15)
};

// ── gmLogicSpectator::stateServeBounce  [vtable @ 0x8206BBAC] ──────────────────────────
struct stateServeBounce {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void onEnterState();  // [11] @ 0x82106a60 (was OnEnter)
    virtual void GetName();  // [13] @ 0x821086a8
    virtual void IsStateChangeOK();  // [15] @ 0x82108308 (was vfn_15)
    virtual void Process();  // [16] @ 0x82108340 (was vfn_16)
};

// ── gmLogicSpectator::stateServeHit  [vtable @ 0x8206BB5C] ──────────────────────────
struct stateServeHit {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void onEnterState();  // [11] @ 0x82108018 (was OnEnter)
    virtual void GetName();  // [13] @ 0x821082f8
    virtual void IsStateChangeOK();  // [15] @ 0x82108070 (was vfn_15)
    virtual void Process();  // [16] @ 0x821080a0 (was vfn_16)
};

// ── gmLogicSpectator::stateServeToss  [vtable @ 0x8206BB0C] ──────────────────────────
struct stateServeToss {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void onEnterState();  // [11] @ 0x82107dc0 (was OnEnter)
    virtual void GetName();  // [13] @ 0x82108008
    virtual void IsStateChangeOK();  // [15] @ 0x82107e18 (was vfn_15)
    virtual void Process();  // [16] @ 0x82107e38 (was vfn_16)
};

} // namespace gmLogicSpectatorStates
