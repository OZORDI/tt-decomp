/**
 * pong_overlays.hpp — the screens that can appear on top of any other
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * ctxManager has these as overlays, except for pongUnlockContext, which is
 * pushed like the context of a state but belongs to none.
 */
#pragma once

#include "pong_context.hpp"

class hudController;
class hudShell;
class hudUnlocks;

/** Small messages, "saving" for example.  [vtable @ 0x8205935C], 0x18 bytes */
class pongShellContext : public pongContextBase {
public:
    ~pongShellContext() override { m_pHud = nullptr; }  // [0]  @ 0x822C02A8

    bool OnDeactivate() override;           // [12] @ 0x82309958, shared code
    void OnUpdate() override;               // [16] @ 0x822FB2F0
    void OnDraw() override;                 // [18] @ 0x822FB3A0
    void vfn_20() override;                 // [20] @ 0x822FB3B8  draws at once
    virtual void LoadMovie();               // [23] @ 0x822FB258

    /** See hudShell::SetStatus. The overlay appears unless `animation` is -1. @ 0x822FB3D8 */
    void ShowStatus(int player, int animation, const char* stringId);
    bool IsOverlayVisible() const;          // @ 0x82309BC8, shared code

    hudShell* m_pHud = nullptr;             // +0x14
};

/** Picture of the controller.  [vtable @ 0x820592F4], 0x24 bytes */
class pongControllerContext : public pongContextBase {
public:
    ~pongControllerContext() override { m_pHud = nullptr; }     // [0]  @ 0x822C02A8, shared code

    bool OnDeactivate() override;           // [12] @ 0x82309958, shared code
    void OnUpdate() override;               // [16] @ 0x82309970
    void OnDraw() override;                 // [18] @ 0x82309AB8
    void vfn_20() override;                 // [20] @ 0x82309AF8  draws at once
    virtual void LoadMovie();               // [23] @ 0x823098C0

    /** See hudController::Show. Expanded inline in the original. */
    void Show(int page, int x, int y, int scale);
    /** Expanded inline in the original. */
    void SetPage(int page);
    /** The overlay stays until the picture has faded out. @ 0x82309B40 */
    void Hide();
    bool IsOverlayVisible() const;          // @ 0x82309BC8

    hudController* m_pHud = nullptr;        // +0x14
    bool m_bHidden = false;                 // +0x18  Hide has been called
    int32_t m_page = -1;                    // +0x1C  set by SetPage only
    bool m_bDraw[2] = {};                   // +0x20  for each of the frames that are drawn in parallel
};

/** What has been unlocked.  [vtable @ 0x820593C4, sink @ 0x8205942C], 0x28 bytes */
class pongUnlockContext : public pongContextBase, public pongMessageSink {
public:
    /** Makes the object at 0x8271A354. @ 0x822BFD90 */
    static void Create();

    pongUnlockContext();                    //      expanded inline in Create
    ~pongUnlockContext() override {}        // [0]  @ 0x822C02F8

    bool OnDeactivate() override;           // [12] @ 0x82309E00, shared code
    void OnUpdate() override;               // [16] @ 0x822F9C28
    void OnDraw() override;                 // [18] @ 0x822F9D88
    virtual void LoadMovie();               // [23] @ 0x822F99E0
    void OnMessage(const pongMessage* message) override;    // sink [1] @ 0x822F9CD8

    /** Starts the screen for the player with a controller. The caller pushes the context. @ 0x822F9AF8 */
    void Show(int controller);

    hudUnlocks* m_pHud = nullptr;           // +0x18
    int32_t m_controller;                   // +0x1C
    bool m_bUpdateList = false;             // +0x20
    bool m_bFinished = false;               // +0x21
    bool m_bActive = false;                 // +0x22
    bool m_bSkipDraw = false;               // +0x23
    bool m_bFirstUpdate = false;            // +0x24

    /** Leaves the screen. @ 0x822F9B88 */
    void Finish();

private:
    static bool PausesGame();               // @ 0x822F9E30
};

extern pongShellContext* g_pShellContext;               // @ 0x8271A7C8
extern pongControllerContext* g_pControllerContext;     // @ 0x8271A82C
extern pongUnlockContext* g_pUnlockContext;             // @ 0x8271A354
