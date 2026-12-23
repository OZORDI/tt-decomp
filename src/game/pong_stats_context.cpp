/**
 * pong_stats_context.cpp — screen with the statistics of a gamer
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The statistics manager writes the lines; hudList shows them.
 */

#include "game/pong_frontend.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "game/audio/pong_audio_manager.hpp"
#include "game/data/gd_stats_mgr.hpp"
#include "game/data/gd_unlock_internal.hpp"
#include "game/match/pong_states_internal.hpp"
#include "game/screen_capture.hpp"
#include "ui/hud_internal.hpp"
#include "ui/movies.hpp"

extern void* g_pAudioManager;                   // @ 0x82606410
extern bool pongLiveManager_IsGamerSignedIn(const LiveManagerUnlocks::Gamer* gamer);    // @ 0x823695A8

namespace {

enum Message : uint16_t {
    MESSAGE_JOIN_FROM_HUD_REQUESTED = 0x2019,
    MESSAGE_STATS_CHANGED = 0x2029,             // carries a gamer
};

enum Button {
    BUTTON_ACCEPT = 2,
    BUTTON_BACK = 4,
    BUTTON_UP = 18,
    BUTTON_DOWN = 19,
    BUTTON_PREVIOUS = 26,
    BUTTON_NEXT = 27,
};

void PlayHudSound(const char* name) {
    pongAudioManager* const sounds = static_cast<pongAudioManager*>(g_pAudioManager);
    sounds->Play2dSound(name, sounds->m_pHudGroup, 0, 1.0f, 0.0f);
}

/** Nothing is drawn, or the last picture is shown again. */
bool IsPictureKept() {
    return g_pShell->m_bSkipRender != 0 || g_pScreenCaptureMgr->m_captures[0].m_bActive;
}

hudListSource* GetStatistics() {
    return g_pStatsMgr;
}

/** Null unless the controller belongs to somebody with a name. */
const char* GetGamerName(int gamer) {
    if (gamer < 0 || gamer >= kControllerCount) {
        return nullptr;
    }
    const LiveManagerUnlocks::Gamer* const live = &g_pLiveManager->m_gamers[gamer];
    if (live == nullptr || !pongLiveManager_IsGamerSignedIn(live)) {
        return nullptr;
    }
    return strlen(live->m_name) != 0 ? live->m_name : nullptr;
}

int WrapGamer(int gamer) {
    const int remainder = gamer % kControllerCount;
    return gamer < 0 ? remainder + kControllerCount : remainder;
}

}  // namespace

/** pongStatsContext::~pongStatsContext @ 0x82322530 | size: 0x68 */
pongStatsContext::~pongStatsContext() {}

/** pongStatsContext::OnActivate @ 0x82322598 | size: 0x50 */
bool pongStatsContext::OnActivate() {
    m_lineCount = GetStatistics()->GetLineCount();
    return true;
}

void pongStatsContext::SetLines() {
    m_pListHud->SetLines(m_title, GetStatistics(), m_firstLine, m_gamer);
}

/** pongStatsContext::SetGamer @ 0x823225E8 | size: 0x100 */
void pongStatsContext::SetGamer(int gamer) {
    char title[0x40];
    m_gamer = gamer;
    m_bStatsChanged = false;
    CopyLocalizedText("stxt_statscreen_title", title, sizeof(title));

    char number[0x40];
    const char* name = GetGamerName(m_gamer);
    if (name == nullptr) {
        char noName[0x40];
        CopyLocalizedText("stxt_no_name", noName, sizeof(noName));
        snprintf(number, sizeof(number), noName, m_gamer + 1);
        name = number;
    }
    snprintf(m_title, sizeof(m_title), title, name);
}

/** pongStatsContext::Show @ 0x823226E8 | size: 0xC8 */
void pongStatsContext::Show(int controller) {
    m_controller = controller;
    m_bFinished = false;
    m_bActive = true;
    m_firstLine = 0;
    SetGamer(controller);

    m_pListHud->OnEnter();
    {
        hudList* const screen = m_pListHud;
        const int activeController = m_controller;
        FlashLock lock(screen);
        screen->GetFlashContext()->SetInt("ACTIVE_CONTROLLER", activeController);
    }
    SetLines();
    m_bCloseAtOnce = false;
}

/** pongStatsContext::HandleInput @ 0x823227B0 | size: 0x330 */
void pongStatsContext::HandleInput() {
    hudList* const screen = m_pListHud;
    if (screen->m_bClosing) {
        return;
    }
    const ControllerRecord& controller = g_pInputDataMgr->m_records[m_controller];
    ButtonState* const buttons = controller.m_pButtons;

    if (CheckButtonPressed(&buttons[BUTTON_BACK])) {
        screen->m_bCloseRequested = true;
        PlayHudSound("HUD:BACK");
    } else if (m_bAnyButtonCloses && CheckButtonPressed(&buttons[BUTTON_ACCEPT])) {
        screen->m_bCloseRequested = true;
    } else if (CheckButtonPressed(&buttons[BUTTON_UP])) {
        m_repeatDelay = GetStatistics()->GetFirstRepeatDelay();
        ScrollUp();
    } else if (CheckButtonPressed(&buttons[BUTTON_DOWN])) {
        m_repeatDelay = GetStatistics()->GetFirstRepeatDelay();
        ScrollDown();
    } else if (controller.IsButtonDown(BUTTON_UP)) {
        if (m_repeatTimer == 0.0f) {
            ScrollUp();
        }
    } else if (controller.IsButtonDown(BUTTON_DOWN)) {
        if (m_repeatTimer == 0.0f) {
            ScrollDown();
        }
    } else if (CheckButtonPressed(&buttons[BUTTON_NEXT])) {
        SetGamer(WrapGamer(m_gamer + 1));
        SetLines();
        PlayHudSound("HUD:SELECT");
    } else if (CheckButtonPressed(&buttons[BUTTON_PREVIOUS])) {
        SetGamer(WrapGamer(m_gamer - 1));
        SetLines();
        PlayHudSound("HUD:SELECT");
    }

    m_repeatTimer = std::min(std::max(m_repeatTimer - kFrameSeconds, 0.0f), m_repeatDelay);

    // The longer a button is held, the faster it scrolls.
    const float longest = GetStatistics()->GetFirstRepeatDelay();
    const float shortest = GetStatistics()->GetShortestRepeatDelay();
    const float delay = m_repeatDelay - GetStatistics()->GetRepeatAcceleration() * kFrameSeconds;
    m_repeatDelay = std::min(std::max(delay, shortest), longest);
}

/** pongStatsContext::ScrollUp @ 0x82322AE0 | size: 0x90 */
void pongStatsContext::ScrollUp() {
    if (m_firstLine > 0) {
        m_repeatTimer = m_repeatDelay;
        --m_firstLine;
        SetLines();
        PlayHudSound("HUD:MENU_SCROLL");
    }
}

/** pongStatsContext::ScrollDown @ 0x82322B70 | size: 0xA0 */
void pongStatsContext::ScrollDown() {
    if (m_firstLine + m_pListHud->m_visibleLines < m_lineCount) {
        m_repeatTimer = m_repeatDelay;
        ++m_firstLine;
        SetLines();
        PlayHudSound("HUD:MENU_SCROLL");
    }
}

/** pongStatsContext::OnUpdate @ 0x82322C10 | size: 0x168 */
void pongStatsContext::OnUpdate() {
    if (IsPictureKept()) {
        return;
    }
    HandleInput();
    if (m_bStatsChanged) {
        SetGamer(m_gamer);
        SetLines();
    }
    m_pListHud->m_bCanScrollUp = m_firstLine > 0;
    m_pListHud->m_bCanScrollDown = m_firstLine + m_pListHud->m_visibleLines < m_lineCount;
    m_pListHud->Update();

    if (m_pListHud->m_bClosed || m_bCloseAtOnce) {
        m_bFinished = true;
        m_bActive = false;
        if (g_pShell->m_bClearColor != 0) {
            GetContextManager()->RequestPop();
        }
    }
}

/** pongStatsContext::OnMessage @ 0x82322D78 | size: 0xB0 */
void pongStatsContext::OnMessage(const pongMessage* message) {
    if (!m_bActive) {
        return;
    }
    if (message->m_id == MESSAGE_JOIN_FROM_HUD_REQUESTED) {
        m_bCloseAtOnce = true;
    } else if (message->m_id == MESSAGE_STATS_CHANGED) {
        int gamer;
        Message_ReadArguments(message, "i", &gamer);
        if (gamer == m_gamer) {
            m_bStatsChanged = true;
        }
    }
}

/** pongStatsContext::OnDraw @ 0x82322E28 | size: 0x98 */
void pongStatsContext::OnDraw() {
    if (IsPictureKept()) {
        return;
    }
    if (g_pShell->m_bClearColor != 0) {
        g_pMovieMgr->Draw();
    }
    m_pListHud->Draw();
}
