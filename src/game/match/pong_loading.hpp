/**
 * pong_loading.hpp — the screens between the menus and a match
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The context loads the players and the level in one long update. Meanwhile
 * the render thread runs the loading screen.
 */
#pragma once

#include "pong_context.hpp"

class hudLoadingScreen;
class pongLoadingState;

/** Before a match.  [vtable @ 0x8205E8BC] 0x20 bytes */
class pongLoadingContext : public pongContextBase {
public:
    explicit pongLoadingContext(pongLoadingState* state) : m_pState(state) {}   // expanded inline

    bool OnActivate() override;                     // [11] @ 0x823078A8
    bool OnDeactivate() override;                   // [12] @ 0x82309E00 (shared with the dialog context)
    void OnUpdate() override;                       // [16] @ 0x82307A18
    void OnDraw() override;                         // [18] @ 0x82307B00
    virtual void LoadMovie(const char* name);       // [23] @ 0x823078E0
    virtual void StartScreen();                     // [24] @ 0x82307980
    /** The screen has gone: this player is ready for the match. */
    virtual void OnScreenLeft();                    // [25] @ 0x823079C8
    virtual void OnDialogOpened();                  // [26] @ 0x823079D8
    /** Decides whether players can press buttons on the screen. */
    virtual void SetInputEnabled(bool isEnabled);   // [27] @ 0x82307A00

    pongLoadingState* m_pState;                     // +0x14
    hudLoadingScreen* m_pHud = nullptr;             // +0x18
    bool m_bWasRenderThreadRunning;                 // +0x1C
    bool m_bLoaded = false;                         // +0x1D

protected:
    virtual void BeginLoading();                    // [28] @ 0x82307B28
    virtual void EndLoading();                      // [29] @ 0x82307D30
    virtual void LoadPlayers();                     // [30] @ 0x82307F48
    virtual void LoadLevel();                       // [31] @ 0x82308008

    /** Gives the screen to the render thread. */
    void StopRenderThreadForLoading();              // expanded inline
    static void PrepareLevel();                     // expanded inline
};

/** Before the training mode.  [vtable @ 0x8205E944] 0x20 bytes */
class pongTrainingLoadingContext : public pongLoadingContext {
public:
    using pongLoadingContext::pongLoadingContext;

    void LoadMovie(const char* name) override;      // [23] @ 0x82308350

protected:
    void BeginLoading() override;                   // [28] @ 0x823080D0
    void EndLoading() override;                     // [29] @ 0x823081E8
};

/** [vtable @ 0x8205E874] 0x10 bytes */
class pongLoadingState : public pongStateBase {
public:
    void onCreate(void* argument) override;           // [7]  @ 0x82308440
    void onDestroy() override;                      // [8]  @ 0x823085A8
    void onEnterState(int previousState) override;  // [11] @ 0x82308660
    void onExitState(int nextState) override;       // [12] @ 0x823087D8
    const char* GetName() const override;           // [13] @ 0x82308938
    void Init() override;                           // [14] @ 0x82308498

    /** Goes on to the game, once the screen has faded in from it. @ 0x82308948 */
    void StartGame();

    pongLoadingContext* m_pContext = nullptr;               // +0x08
    pongTrainingLoadingContext* m_pTrainingContext = nullptr;   // +0x0C

private:
    pongLoadingContext* GetContext() const;         // expanded inline
};
