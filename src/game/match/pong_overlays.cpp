/**
 * pong_overlays.cpp — the screens that can appear on top of any other
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "pong_overlays.hpp"

#include "../../ui/hud_internal.hpp"
#include "../data/gd_char_data.hpp"
#include "../data/gd_game_data.hpp"
#include "pong_states_internal.hpp"

extern int g_shellHudVersion;                   // @ 0x8260654C  "ShellHUD" in versions.xml
extern int g_controllerHudVersion;              // @ 0x82606550  "ControllerHUD"
extern int g_unlocksHudVersion;                 // @ 0x82606554  "UnlocksHUD"
extern uint32_t g_phFrameIndex;                 // @ 0x826065DC  the frame that is being filled
extern "C" uint32_t g_phFrameCounter;           // @ 0x825C4898  the frame that is being drawn

pongShellContext* g_pShellContext = nullptr;            // @ 0x8271A7C8
pongControllerContext* g_pControllerContext = nullptr;  // @ 0x8271A82C
pongUnlockContext* g_pUnlockContext = nullptr;          // @ 0x8271A354

namespace {

enum UnlockMessage : uint16_t {
    MESSAGE_JOIN_FROM_HUD_REQUESTED = 0x2019,
    MESSAGE_UNLOCKS_CHANGED = 0x2028,   // carries a controller
};

// gameLoop +0x1ED, set while a dialog is open.
bool IsDialogOpen() {
    return g_pShell->m_bDialogOpen != 0;
}

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// pongShellContext
// ─────────────────────────────────────────────────────────────────────────────

/** pongShellContext::OnDeactivate @ 0x82309958 | size: 0x14 */
bool pongShellContext::OnDeactivate() {
    m_pHud = nullptr;
    return true;
}

/** pongShellContext::OnUpdate @ 0x822FB2F0 | size: 0xB0 */
void pongShellContext::OnUpdate() {
    m_pHud->Update();
    if (!m_pHud->m_bAnimating) {
        GetContextManager()->SetOverlayVisible(this, false);
    }
}

/** pongShellContext::OnDraw @ 0x822FB3A0 | size: 0x18 */
void pongShellContext::OnDraw() {
    m_pHud->Draw();
}

/** pongShellContext::vfn_20 @ 0x822FB3B8 | size: 0x20 */
void pongShellContext::vfn_20() {
    static_cast<pongRenderable*>(m_pHud)->Draw(0);
}

/** pongShellContext::LoadMovie @ 0x822FB258 | size: 0x94 */
void pongShellContext::LoadMovie() {
    rage_debugLog("Loading shell hud...");
    m_pHud = new hudShell;
    m_pHud->Load(g_shellHudVersion + 50);
    rage_debugLog("Shell hud loaded.");
}

/** pongShellContext::ShowStatus @ 0x822FB3D8 | size: 0x98 */
void pongShellContext::ShowStatus(int player, int animation, const char* stringId) {
    m_pHud->SetStatus(player, animation, stringId);
    if (animation != -1) {
        GetContextManager()->SetOverlayVisible(this, true);
    }
}

/** pongShellContext::IsOverlayVisible @ 0x82309BC8. The same function as pongControllerContext's. */
bool pongShellContext::IsOverlayVisible() const {
    return GetContextManager()->IsOverlayVisible(this);
}

// ─────────────────────────────────────────────────────────────────────────────
// pongControllerContext
// ─────────────────────────────────────────────────────────────────────────────

/** pongControllerContext::OnDeactivate @ 0x82309958. The same function as pongShellContext's. */
bool pongControllerContext::OnDeactivate() {
    m_pHud = nullptr;
    return true;
}

/** pongControllerContext::OnUpdate @ 0x82309970 | size: 0x148 */
void pongControllerContext::OnUpdate() {
    if (m_pHud == nullptr) {
        return;
    }
    m_pHud->Update();
    if (!m_pHud->IsShown()) {
        GetContextManager()->SetOverlayVisible(this, false);
    }
    m_bDraw[g_phFrameIndex] = !IsDialogOpen();
}

/** pongControllerContext::OnDraw @ 0x82309AB8 | size: 0x40 */
void pongControllerContext::OnDraw() {
    if (m_pHud != nullptr && m_bDraw[g_phFrameIndex]) {
        m_pHud->Draw();
    }
}

/** pongControllerContext::vfn_20 @ 0x82309AF8 | size: 0x48 */
void pongControllerContext::vfn_20() {
    if (m_pHud != nullptr && m_bDraw[g_phFrameCounter]) {
        static_cast<pongRenderable*>(m_pHud)->Draw(0);
    }
}

/** pongControllerContext::LoadMovie @ 0x823098C0 | size: 0x94 */
void pongControllerContext::LoadMovie() {
    rage_debugLog("Loading controller screen...");
    m_pHud = new hudController;
    m_pHud->Load(g_controllerHudVersion + 50);
    rage_debugLog("Controller screen loaded.");
}

void pongControllerContext::Show(int page, int x, int y, int scale) {
    if (m_pHud != nullptr) {
        m_pHud->Show(page, x, y, scale);
    }
    m_bHidden = false;
    GetContextManager()->SetOverlayVisible(this, true);
}

void pongControllerContext::SetPage(int page) {
    if (m_pHud != nullptr) {
        m_pHud->SetPage(page);
    }
    m_page = page;
}

/** pongControllerContext::Hide @ 0x82309B40 | size: 0x88 */
void pongControllerContext::Hide() {
    if (m_bHidden) {
        return;
    }
    if (m_pHud != nullptr) {
        m_pHud->Hide();
    }
    m_bHidden = true;
}

/** pongControllerContext::IsOverlayVisible @ 0x82309BC8 | size: 0x60 */
bool pongControllerContext::IsOverlayVisible() const {
    return GetContextManager()->IsOverlayVisible(this);
}

// ─────────────────────────────────────────────────────────────────────────────
// pongUnlockContext
// ─────────────────────────────────────────────────────────────────────────────

pongUnlockContext::pongUnlockContext() {
    RegisterMessageSink(this);
}

/** pongUnlockContext::Create @ 0x822BFD90 | size: 0xF8 */
void pongUnlockContext::Create() {
    g_pUnlockContext = new pongUnlockContext;
}

/** pongUnlockContext::OnDeactivate @ 0x82309E00. The same function as pongDialogContext's. */
bool pongUnlockContext::OnDeactivate() {
    m_pHud = nullptr;
    return true;
}

/** pongUnlockContext::LoadMovie @ 0x822F99E0 | size: 0x114 */
void pongUnlockContext::LoadMovie() {
    rage_debugLog("Loading unlock screen...");
    m_pHud = new hudUnlocks;
    m_pHud->Load(g_unlocksHudVersion + 50);
    m_pHud->AllocateNames(g_pCharDataMgr->m_count);
    rage_debugLog("Unlock screen loaded.");
}

/** pongUnlockContext::Show @ 0x822F9AF8 | size: 0x90 */
void pongUnlockContext::Show(int controller) {
    m_controller = controller;
    m_bActive = true;
    m_bFinished = false;
    m_bSkipDraw = true;
    m_bFirstUpdate = true;
    if (PausesGame()) {
        ++g_pShell->m_nPendingUpdates;
    }
    // A button that is still down must not reach the new screen.
    m_pHud->m_bReportButtons = 0;
    m_pHud->m_controller = m_controller;
    m_pHud->OnEnter();
}

/** pongUnlockContext::Finish @ 0x822F9B88 | size: 0x9C */
void pongUnlockContext::Finish() {
    if (!m_bActive) {
        return;
    }
    m_bFinished = true;
    m_bActive = false;
    if (PausesGame()) {
        --g_pShell->m_nPendingUpdates;
    }
    if (g_pShell->m_bClearColor || g_pShell->m_bClearStencil) {
        GetContextManager()->Pop();
    }
}

/** pongUnlockContext::OnUpdate @ 0x822F9C28 | size: 0xAC */
void pongUnlockContext::OnUpdate() {
    if (!IsDialogOpen()) {
        if (m_bUpdateList) {
            m_pHud->UpdateList();
            m_bUpdateList = false;
        }
        m_pHud->Update();
        if (m_pHud->m_bDone) {
            Finish();
        }
    }
    if (m_bFirstUpdate) {
        m_pHud->m_bReportButtons = 1;
        m_bFirstUpdate = false;
    }
}

/** pongUnlockContext::OnMessage @ 0x822F9CD8 | size: 0xB0 */
void pongUnlockContext::OnMessage(const pongMessage* message) {
    if (!m_bActive) {
        return;
    }
    if (message->m_id == MESSAGE_JOIN_FROM_HUD_REQUESTED) {
        m_pHud->m_bCloseRequested = true;
    } else if (message->m_id == MESSAGE_UNLOCKS_CHANGED) {
        int32_t controller;
        Message_ReadArguments(message, "i", &controller);
        if (controller == m_controller) {
            m_bUpdateList = true;
        }
    }
}

/** pongUnlockContext::OnDraw @ 0x822F9D88 | size: 0xA8 */
void pongUnlockContext::OnDraw() {
    if (!IsDialogOpen() && !m_bSkipDraw) {
        m_pHud->Draw();
    }
    m_bSkipDraw = false;
}

/** pongUnlockContext::PausesGame @ 0x822F9E30 | size: 0x74 */
bool pongUnlockContext::PausesGame() {
    // The flags have the names of the renderer's use of them: the front end is
    // up, and the screens after a match are.
    return g_pShell->m_bClearColor || (g_pShell->m_bClearStencil && !g_pGameData->IsOnlineMatch());
}
