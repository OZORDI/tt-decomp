/**
 * pong_game_context.hpp — the match: its context, its state, and what they own
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "physics/ph_demo_world.hpp"
#include "pong_context.hpp"

class hudHUD;
class hudTrainingHUD;
class pongGameState;
class pongHUDLive;

/** The rules a match is played by. msgGame::kSetGameLogicType sets it. */
enum gameLogicType : int32_t {
    GAME_LOGIC_NONE = -1,
    GAME_LOGIC_MATCH = 0,       // gmLogicSinglesMatch
    GAME_LOGIC_TRAINING = 1,    // gmLogicSwingPractice
    GAME_LOGIC_SPECTATOR = 2,   // gmLogicSpectator
};

/** [vtable @ 0x82071B9C], 0x10 bytes. Prepares the world of the match. */
class pongGame : public pongMessageSink {
public:
    explicit pongGame(phDemoWorld* world);              // expanded inline in the original
    void OnMessage(const pongMessage*) override {}      // [1]

    phDemoWorld* m_pWorld = nullptr;    // +0x04
    uint32_t m_unk08 = 0;               // +0x08
};

/** [vtables @ 0x82071AEC and 0x82071B50 (+0x14)], 0x38 bytes */
class pongGameContext : public pongContextBase, public pongMessageSink {
public:
    explicit pongGameContext(pongGameState* state) : m_pState(state) {      // expanded inline in the original
        RegisterMessageSink(this, 0x92);
    }
    ~pongGameContext() override {}                          // [0]  @ 0x823D5328; through the sink 0x823D7928
    bool OnDeactivate() override;                           // [12] @ 0x823D5388 (was OnExit)
    void OnReset() override;                                // [14] @ 0x823D5440 (was ProcessInput)
    void OnUpdate() override;                               // [16] @ 0x823D54E8
    void OnPostUpdate() override;                           // [17] @ 0x823D5720 (was OnRender)
    void OnDraw() override;                                 // [18] @ 0x823D58F0 (was OnShutdown)
    void vfn_22() override;                                 // [22] @ 0x823D5A30 (was PostLoadChildren)
    void OnMessage(const pongMessage* message) override;    // sink [1] @ 0x823D5B00 (was Process)

    /** Makes the world of the match and its displays. @ 0x823D6650 */
    void Load();

    pongGameState* m_pState;                    // +0x18
    phDemoWorld* m_pWorld = nullptr;            // +0x1C
    pongGame* m_pGame = nullptr;                // +0x20
    hudHUD* m_pHud = nullptr;                   // +0x24
    pongHUDLive* m_pLiveHud = nullptr;          // +0x28
    hudTrainingHUD* m_pTrainingHud = nullptr;   // +0x2C
    bool m_bResetDone = false;                  // +0x30  cleared by OnReset, not read
    bool m_bTournamentPageOpen = false;         // +0x31  the display is not drawn under an open dialog
    bool m_bJoinRequested = false;              // +0x32  the gamer wants to join another game
    bool m_bFrozen = false;                     // +0x33  a kept picture is shown instead of the match
    bool m_bOnlinePictureShown = false;         // +0x34  the same with the picture for online matches

private:
    /** The world goes on. It does not while it is paused, but for a single step. */
    bool IsWorldRunning() const {               // expanded inline in the original
        return !m_bFrozen && (!m_pWorld->m_isPaused || m_pWorld->m_runsOneStep);
    }
    bool IsWorldVisible() const;                // @ 0x823D6970
    void StartNextTournamentMatch();            // this and the next two are part of OnMessage in the original
    void AskToJoin();
    void TellSignInChange(const pongMessage* message);
    void Quit(int reason);                      // @ 0x823D6B40

    // Called when a dialog has been closed.
    static void OnJoinAnswer(pongGameContext* context);             // @ 0x823D69E0
    static void OnSignInChangeAnswer(pongGameContext* context);     // @ 0x823D6BD0
    static void OnSignedOfflineSeen(pongGameContext* context);      // @ 0x823D6BF0
};

/** [vtable @ 0x82071AA4], 0x18 bytes */
class pongGameState : public pongStateBase {
public:
    ~pongGameState() override;                              // [0]  @ 0x823D6BF8
    void onCreate(int) override { ActivateContext(m_pContext); }    // [7]  @ 0x823057E8
    void onDestroy() override { DestroyContext(m_pContext); }       // [8]  @ 0x82306EA8
    void vfn_10() override;                                 // [10] @ 0x823D6C80  once per frame
    void onEnterState(int previousState) override;          // [11] @ 0x823D6EC8 (was OnEnter)
    void onExitState(int nextState) override;               // [12] @ 0x823D72D8 (was OnExit)
    const char* GetName() const override;                   // [13] @ 0x823D5318
    void Init() override;                                   // [14] @ 0x823D7598

    /** Saves the gamers' profiles; the state is left when that is done. @ 0x823D7858 */
    void SaveAndLeave();

    pongGameContext* m_pContext = nullptr;  // +0x08
    float m_trainingMenuDelay = -1.0f;      // +0x0C  seconds until the menu of the training opens, negative: never
    int32_t m_nextLogic = GAME_LOGIC_NONE;  // +0x10  gameLogicType after the loading screen
    bool m_bWaitsForSaveFile = false;       // +0x14
    // What comes next, if set.
    bool m_bLoadNextMatch = false;          // +0x15
    bool m_bGoToFrontEnd = false;           // +0x16
    bool m_bGoToCredits = false;            // +0x17

private:
    void Restart();                         // @ 0x823D76A8
    void GoToFrontEnd();                    // @ 0x823D7788
};
