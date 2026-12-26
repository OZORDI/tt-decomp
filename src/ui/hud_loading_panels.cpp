/**
 * hud_loading_panels.cpp — what the player can look at while the game loads
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Each of these runs a screen that also exists outside of the loading screen.
 */

#include "hud_loading.hpp"

#include "game/dialog/dialog_manager.hpp"
#include "game/drill/help_tips.hpp"
#include "game/match/pong_overlays.hpp"
#include "game/pong_frontend.hpp"
#include "hud_internal.hpp"

extern hudDialog* g_pHudDialog;                 // @ 0x82606628
extern pongStatsContext* g_pStatsContext;       // @ 0x8260662C

namespace {

// shShell::m_bDialogOpen, set while a dialog is open.
bool IsDialogOpen() {
    return g_pShell->m_bDialogOpen != 0;
}

void SetDialogOpen(bool isOpen) {
    g_pShell->m_bDialogOpen = isOpen;
}

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// Help tips
// ─────────────────────────────────────────────────────────────────────────────

/** hudLoadingScreen::interactiveTips::Enter @ 0x8231DF60 | size: 0x98 */
void hudLoadingScreen::interactiveTips::Enter(int controller) {
    m_bWasDialogOpen = IsDialogOpen();
    if (!m_bWasDialogOpen) {
        SetDialogOpen(true);
    }
    m_controller = controller;
    m_bClose = false;
    m_tip = g_pHelpTipsManager->FindReviewable(-1, 1, false);
    ShowTip();
    g_pHudDialog->OnEnter();
}

/** hudLoadingScreen::interactiveTips::Update @ 0x8231DFF8 | size: 0x18 */
void hudLoadingScreen::interactiveTips::Update() {
    g_pHudDialog->Update();
}

/** hudLoadingScreen::interactiveTips::Draw @ 0x8231E010 | size: 0x18 */
void hudLoadingScreen::interactiveTips::Draw() {
    static_cast<hudFlashBase*>(g_pHudDialog)->Draw();
}

/** hudLoadingScreen::interactiveTips::IsFinished @ 0x8231E028 | size: 0x58 */
bool hudLoadingScreen::interactiveTips::IsFinished() {
    return g_pHudDialog->PollFinished() || m_bClose;
}

/** hudLoadingScreen::interactiveTips::Leave @ 0x8231E080 | size: 0x20 */
void hudLoadingScreen::interactiveTips::Leave() {
    if (!m_bWasDialogOpen) {
        SetDialogOpen(false);
    }
}

/** hudLoadingScreen::interactiveTips::ShowTip @ 0x8231E0A0 | size: 0x1A0 */
void hudLoadingScreen::interactiveTips::ShowTip() {
    if (m_tip < 0) {
        return;
    }
    void (interactiveTips::*const onClosed)() = &interactiveTips::OnDialogClosed;
    dialogRequest request;
    request.m_controller = m_controller;
    request.m_dialogId = g_pHelpTipsManager->m_tips[m_tip]->GetDialogId();
    request.m_callback.m_object = this;
    request.m_callback.m_function = reinterpret_cast<void* const&>(onClosed);
    request.m_callback.m_kind = netCallback::kPlain;

    // The buttons depend on whether there are tips before and after this one.
    request.m_type = DIALOG_TYPE_HELP_TIP;
    if (g_pHelpTipsManager->FindReviewable(m_tip, 1, false) < 0) {
        request.m_promptText = 12;
        request.m_buttonCount = 3;
    } else if (g_pHelpTipsManager->FindReviewable(m_tip, -1, false) < 0) {
        request.m_promptText = 11;
        request.m_buttonCount = 2;
    } else {
        request.m_promptText = 11;
        request.m_buttonCount = 3;
    }
    g_pDialogManager->Add(request, true, nullptr);
}

/** hudLoadingScreen::interactiveTips::OnDialogClosed @ 0x8231E240 | size: 0x90 */
void hudLoadingScreen::interactiveTips::OnDialogClosed() {
    const int answer = g_pDialogManager->m_answer;
    if (answer == RESULT_YES) {             // next
        m_tip = g_pHelpTipsManager->FindReviewable(m_tip, 1, false);
        ShowTip();
    } else if (answer == RESULT_CANCEL) {   // previous
        m_tip = g_pHelpTipsManager->FindReviewable(m_tip, -1, false);
        ShowTip();
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Unlocked items
// ─────────────────────────────────────────────────────────────────────────────

/** hudLoadingScreen::interactiveUnlocks::Enter @ 0x8231E2D0 | size: 0xA8 */
void hudLoadingScreen::interactiveUnlocks::Enter(int controller) {
    g_pUnlockContext->Show(controller);

    FlashLock lock(m_pScreen);
    rage::swfCONTEXT* const movie = m_pScreen->GetFlashContext();
    movie->SetString("t_prompt_nextprofile", g_pUnlockContext->m_pHud->m_nextPageText);
    movie->SetString("t_prompt_prevprofile", g_pUnlockContext->m_pHud->m_previousPageText);
}

/** hudLoadingScreen::interactiveUnlocks::Update @ 0x8231E378 | size: 0xC8 */
void hudLoadingScreen::interactiveUnlocks::Update() {
    if (IsDialogOpen()) {
        return;
    }
    static_cast<pongContextBase*>(g_pUnlockContext)->Update();

    FlashLock lock(m_pScreen);
    const hudUnlocks* const unlocks = g_pUnlockContext->m_pHud;
    const bool hasCharacter = unlocks->m_character >= 0 && unlocks->m_character < unlocks->m_names.GetCount();
    const char* const title = hasCharacter ? unlocks->m_names[unlocks->m_character].m_text : unlocks->m_unlockablesText;
    m_pScreen->GetFlashContext()->SetString("t_unlockables", title);
}

/** hudLoadingScreen::interactiveUnlocks::Draw @ 0x8231E440 | size: 0x30 */
void hudLoadingScreen::interactiveUnlocks::Draw() {
    if (!IsDialogOpen()) {
        static_cast<pongContextBase*>(g_pUnlockContext)->Draw();
    }
}

/** hudLoadingScreen::interactiveUnlocks::IsFinished @ 0x8231E470 | size: 0x10 */
bool hudLoadingScreen::interactiveUnlocks::IsFinished() {
    return g_pUnlockContext->m_bFinished;
}

/** hudLoadingScreen::interactiveUnlocks::Close @ 0x8231E480 | size: 0x18 */
void hudLoadingScreen::interactiveUnlocks::Close() {
    g_pUnlockContext->m_pHud->m_bCloseRequested = true;
}

/** hudLoadingScreen::interactiveUnlocks::Leave @ 0x8231E498 | size: 0x98 */
void hudLoadingScreen::interactiveUnlocks::Leave() {
    FlashLock lock(m_pScreen);
    rage::swfCONTEXT* const movie = m_pScreen->GetFlashContext();
    movie->SetString("t_prompt_nextprofile", m_pScreen->m_nextProfilePrompt);
    movie->SetString("t_prompt_prevprofile", m_pScreen->m_previousProfilePrompt);
}

// ─────────────────────────────────────────────────────────────────────────────
// Statistics
// ─────────────────────────────────────────────────────────────────────────────

/** hudLoadingScreen::interactiveStats::Enter @ 0x8231E530 | size: 0x40 */
void hudLoadingScreen::interactiveStats::Enter(int controller) {
    g_pStatsContext->Show(controller);
    UpdateTitle();
}

/** hudLoadingScreen::interactiveStats::Update @ 0x8231E570 | size: 0x78 */
void hudLoadingScreen::interactiveStats::Update() {
    if (IsDialogOpen()) {
        return;
    }
    g_pStatsContext->m_bAnyButtonCloses = m_pScreen->IsReadyToContinue();
    static_cast<pongContextBase*>(g_pStatsContext)->Update();
    UpdateTitle();
}

/** hudLoadingScreen::interactiveStats::Draw @ 0x8231E5E8 | size: 0x30 */
void hudLoadingScreen::interactiveStats::Draw() {
    if (!IsDialogOpen()) {
        static_cast<pongContextBase*>(g_pStatsContext)->Draw();
    }
}

/** hudLoadingScreen::interactiveStats::IsFinished @ 0x8231E618 | size: 0x10 */
bool hudLoadingScreen::interactiveStats::IsFinished() {
    return g_pStatsContext->m_bFinished;
}

/** hudLoadingScreen::interactiveStats::UpdateTitle @ 0x8231E628 | size: 0x88 */
void hudLoadingScreen::interactiveStats::UpdateTitle() {
    FlashLock lock(m_pScreen);
    m_pScreen->GetFlashContext()->SetString("t_stats", g_pStatsContext->m_title);
}

/** hudLoadingScreen::interactiveStats::Close @ 0x8231E6B0 | size: 0x18 */
void hudLoadingScreen::interactiveStats::Close() {
    g_pStatsContext->m_pListHud->m_bCloseRequested = true;
}

/** hudLoadingScreen::interactiveStats::Leave @ 0x8231E6C8 | size: 0x18 */
void hudLoadingScreen::interactiveStats::Leave() {
    g_pStatsContext->m_bAnyButtonCloses = false;
}
