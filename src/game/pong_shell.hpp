/**
 * pong_shell.hpp — the shell of the game: its states and what it does in each frame
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "rage/core/sh_shell.hpp"

class pongRenderThread;
struct cameraViewport;

/** The object at 0x825EAB30, 0x250 bytes. [vtable @ 0x82059154] : shShell */
class pongShell : public shShell {
public:
    pongShell();                                        // @ 0x822BC2D0
    ~pongShell() override;                              // [0]  @ 0x822BC3D8

    void CreateStates(void* params) override;           // [8]  @ 0x822BC590  also creates most of the managers
    void DestroyStates() override;                      // [9]  @ 0x822BC850
    void OnBeforeUpdate() override;                     // [11] @ 0x822BCF08
    void OnAfterUpdate() override;                      // [12] @ 0x822BD228
    bool onIsStateChangeOK(int state) override;         // [13] @ 0x822BD948

    void onBeginUpdate() override;                      // [16] @ 0x822BDC38
    void onBeginRender() override;                      // [22] @ 0x822BD500
    void onEndRender() override;                        // [24] @ 0x822BD598
    void onDraw() override;                             // [26] @ 0x822BD6C0
    void onAfterDraw() override;                        // [28] @ 0x822BD7B0

    /** Makes the frame that was updated the one to draw. @ 0x822C08D8 */
    static void NextFrame();

    cameraViewport* m_pViewport = nullptr;              // +0x224  for what the screens draw in space
    void* m_reservedAfterViewport = nullptr;            // +0x228  purpose unknown
    pongRenderThread* m_pRenderThread = nullptr;        // +0x22C  null with "nomultithreaddraw"
    void* m_pBootScreen = nullptr;                      // +0x230  hudBoot, see hud_boot.cpp
    void* m_pLegalsScreen = nullptr;                    // +0x234  hudLegals
    bool m_bThreadStopped = false;                      // +0x238  the boot screen has stopped the render thread
    int32_t m_playerUpdateFrame;                        // +0x23C  last frame in which the players were updated; not read
    bool m_bInFrontEnd = false;                         // +0x240  the menus or the pictures before them are shown
    bool m_bInCharacterView = false;                    // +0x241  the screen with the characters is shown
    bool m_bInMatch = false;                            // +0x242  a match or a drill is shown
    bool m_bInPauseMenu = false;                        // +0x243  the pause menu is shown
    bool m_reservedAfterPauseMenu = false;              // +0x244  never used, purpose unknown
    bool m_bPausedBySystemUI = false;                   // +0x245  a match is paused by the console's own window
    bool m_bWasPaused = false;                          // +0x246  paused in the last frame
    void* m_hNotifications = nullptr;                   // +0x248  what the console tells

private:
    void UpdateNotifications();                         // inlined in the original
    void CheckControllers();                            // inlined in the original
    void ShowIntroMovie();                              // inlined in the original

    void CreateGraphics();                              // @ 0x822BDC80
    void CreateFirstStates();                           // @ 0x822BC1B8
    void CreateStatesAndData(const shShellParams& params);  // @ 0x822BE268
    void CreateManagers(const shShellParams& params);   // @ 0x822BEAA0
    void StopLegalsScreen();                            // @ 0x822BF5F0
};

extern pongShell* g_pShell;  // @ 0x825EAB30
