/**
 * pong_pause.hpp — screen of a paused match
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "pong_context.hpp"

class hudPause;

/** [vtable @ 0x8205EAB4, sink @ 0x8205EB1C], 0x20 bytes */
class pongPauseContext : public pongContextBase, public msgMsgSink {
public:
    ~pongPauseContext() override;                   // [0]  @ 0x82308A08; second base @ 0x82309350
    bool OnActivate() override;                     // [11] @ 0x82308A70 (shared with the dialog context)
    bool OnDeactivate() override;                   // [12] @ 0x82309E00 (shared with the dialog context)
    void OnUpdate() override;                       // [16] @ 0x82308B68
    void OnDraw() override;                         // [18] @ 0x82308D20
    virtual void LoadMovie();                       // [23] @ 0x82308AD0

    void Process(const pongMessage* message) override;    // sink [1] @ 0x82308ED8

    // the sink base is at +0x14
    hudPause* m_pHud = nullptr;                     // +0x18
    bool m_bDone = false;                           // +0x1C  goes back to the match once nothing has to be saved

private:
    /** Orders to save the options when the gamer goes back from the options to the main page. @ 0x82308D58 */
    void SaveChangedOptions();
    void SaveUnlocks();                             // expanded inline
};

/** [vtable @ 0x8205EA6C], 0x10 bytes */
class pongPauseState : public pongStateBase {
public:
    ~pongPauseState() override;                     // [0]  @ 0x82308FE8
    void onCreate(void* argument) override;           // [7]  @ 0x823057E8 (shared)
    void onDestroy() override;                      // [8]  @ 0x82306EA8 (shared)
    void onEnterState(int previousState) override;  // [11] @ 0x82309108
    void onExitState(int nextState) override;       // [12] @ 0x82309250
    const char* GetName() const override;           // [13] @ 0x823089F8
    void Init() override;                           // [14] @ 0x82309050

    pongPauseContext* m_pContext = nullptr;         // +0x08
    bool m_bPaused = false;                         // +0x0C  this state has stopped the match
};

extern int32_t g_pausingPlayer;  // @ 0x825C478C  who opened the pause menu
