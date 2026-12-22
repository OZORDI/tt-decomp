/**
 * pong_states.cpp — credits screen
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The dialog box is in pong_dialog.cpp, the legal screen in pong_legals.cpp
 * and the XML data nodes in pong_ui_data.cpp.
 */

#include "pong_states_internal.hpp"

#include "../../ui/hud.hpp"

extern "C" void FadePageGroupOut(void* uiContext, float unkF1, int unk1, int unk2, int unk3); // @ 0x823061E8

extern int g_creditsScreenVersion;                  // @ 0x82606520  "CreditsScreen" in versions.xml
extern uint8_t g_creditsRollVisible;                // @ 0x8260660E  set when the credits follow a match
extern const uint8_t g_defaultViewportRect[16];     // @ 0x8261A0C0  16 zero bytes in the image

// Full-screen fade object at 0x8271A320. -1 in both fields means it is idle.
struct ScreenFadeView {
    uint8_t m_unk00[0x10];
    int32_t m_unk10;                                // +0x10
    int32_t m_unk14;                                // +0x14
};
extern void* lbl_8271A320;                          // @ 0x8271A320
extern void util_94B8(void* fade, int unk1, int unk2, const void* rectA, const void* rectB); // @ 0x823794B8

namespace {

// pongScreenCaptureMgr, reached through g_pScreenCaptureMgr.
struct ScreenCaptureView {
    uint8_t m_unk00[0x18];
    uint8_t m_unk18;                                // +0x18
};

// The credits stand still while rendering is skipped or a screen capture sets
// this flag.
bool IsScreenBlocked() {
    return g_pShell->m_bSkipRender != 0 || static_cast<ScreenCaptureView*>(g_pScreenCaptureMgr)->m_unk18 != 0;
}

const uint16_t kMessageCloseMenus = 0x2019;         // also closes most dialogs

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// pongCreditsContext
// ─────────────────────────────────────────────────────────────────────────────

/** pongCreditsContext::~pongCreditsContext @ 0x82309C38. The screen object is not freed. */
pongCreditsContext::~pongCreditsContext() {
    m_pHud = nullptr;
}

/** pongCreditsContext::OnActivate @ 0x82309D38 | size: 0x30 */
bool pongCreditsContext::OnActivate() {
    if (m_pHud != nullptr) {
        m_pHud->LoadCreditsData();
    }
    return true;
}

/** pongCreditsContext::OnDeactivate @ 0x82309E00 | size: 0x14 */
bool pongCreditsContext::OnDeactivate() {
    m_pHud = nullptr;
    return true;
}

/** pongCreditsContext::OnUpdate @ 0x82309E18 | size: 0x120 */
void pongCreditsContext::OnUpdate() {
    if (IsScreenBlocked() || m_pHud == nullptr) {
        return;
    }

    m_pHud->HandleInput();
    m_pHud->Update();
    if (!m_pHud->m_bLeaveRequested && !m_bLeaveRequested) {
        return;
    }

    fsmMachine_SetNextState(g_pShell, GAME_STATE_FRONTEND);

    const ScreenFadeView* fade = static_cast<ScreenFadeView*>(lbl_8271A320);
    if (fade->m_unk10 == -1 && fade->m_unk14 == -1) {
        util_94B8(lbl_8271A320, 2, 1, g_defaultViewportRect, g_defaultViewportRect);
    }
}

/** pongCreditsContext::OnDraw @ 0x82309F38 | size: 0x98 */
void pongCreditsContext::OnDraw() {
    if (IsScreenBlocked()) {
        return;
    }
    DismissPageGroup(g_ui_context);
    if (m_pHud != nullptr) {
        m_pHud->Draw();
    }
}

/** pongCreditsContext::LoadMovie @ 0x82309CA0 | size: 0x94 */
void pongCreditsContext::LoadMovie() {
    rage_debugLog("Loading credits movie...");
    m_pHud = new hudCredits;
    m_pHud->Load(g_creditsScreenVersion + 50);
    rage_debugLog("Credits movie loaded.");
}

/** pongCreditsContext::OnMessage @ 0x82309FD0 | size: 0x2C */
void pongCreditsContext::OnMessage(const pongMessage* message) {
    if (message->m_id == kMessageCloseMenus) {
        m_bLeaveRequested = 1;
    }
}

/** pongCreditsContext::Restart @ 0x82309D68 | size: 0x98 */
void pongCreditsContext::Restart(bool showBackPrompt) {
    if (!showBackPrompt) {
        FadePageGroupOut(g_ui_context, 0.0f, 2, 1, 0);
    }
    if (m_pHud != nullptr) {
        m_pHud->m_bShowBackPrompt = showBackPrompt;
        m_pHud->OnEnter();
    }
    m_bLeaveRequested = 0;
}

// ─────────────────────────────────────────────────────────────────────────────
// pongCreditsState
// ─────────────────────────────────────────────────────────────────────────────

/** pongCreditsState::~pongCreditsState @ 0x8230A000 */
pongCreditsState::~pongCreditsState() {
    DestroyContext(m_pContext);
}

void pongCreditsState::onCreate(int) {
    ActivateContext(m_pContext);
}

void pongCreditsState::onDestroy() {
    DestroyContext(m_pContext);
}

/** pongCreditsState::GetName @ 0x82309C28 */
const char* pongCreditsState::GetName() const {
    return "pongCreditsState";
}

/** pongCreditsState::Init @ 0x8230A068 | size: 0xE4 */
void pongCreditsState::Init() {
    m_pContext = new pongCreditsContext;
    RegisterMessageSink(m_pContext);
    m_pContext->LoadMovie();
}

/** pongCreditsState::onEnterState @ 0x8230A150 | size: 0x114 */
void pongCreditsState::onEnterState(int previousState) {
    SendContextMessage(MESSAGE_CREDITS_ENTERED, kMessageTargetsUi, 0, 0);
    if (m_pContext->m_pHud != nullptr) {
        m_pContext->m_pHud->m_bReportButtons = 1;
    }

    switch (previousState) {
    case GAME_STATE_FRONTEND:
        g_creditsRollVisible = 0;
        GetContextManager()->RequestPush(m_pContext);
        m_pContext->Restart(true);
        break;
    case GAME_STATE_GAME:
        g_creditsRollVisible = 1;
        g_pShell->m_bClearColor = 1;
        GetContextManager()->Push(m_pContext);
        m_pContext->Restart(false);
        break;
    case GAME_STATE_DIALOG:
        break;
    default:
        rage_debugLog("Entering credits state from invalid state %s (%d)",
                      fsmMachine_GetStateName(m_pMachine, previousState), previousState);
        break;
    }
}

/** pongCreditsState::onExitState @ 0x8230A268 | size: 0xA4 */
void pongCreditsState::onExitState(int nextState) {
    SendContextMessage(MESSAGE_CREDITS_LEFT, kMessageTargetsUi, 0, 0);
    if (m_pContext->m_pHud != nullptr) {
        m_pContext->m_pHud->m_bReportButtons = 0;
    }

    switch (nextState) {
    case GAME_STATE_FRONTEND:
        GetContextManager()->RequestPop();
        break;
    case GAME_STATE_DIALOG:
        break;
    default:
        rage_debugLog("Exiting credits state to invalid state %s (%d)",
                      fsmMachine_GetStateName(m_pMachine, nextState), nextState);
        break;
    }
}
