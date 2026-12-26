/**
 * hud_dialog.cpp — modal dialog box
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Plays the "Pong_Popups_001" movie. pongDialogContext in pong_dialog.cpp
 * drives it.
 */

#include "hud_internal.hpp"

#include <cstdio>

#include "../game/data/gd_game_data.hpp"
#include "../game/dialog/dialog_manager.hpp"
#include "../game/pong_controls.hpp"
#include "game/pong_shell.hpp"
#include "platform/host_frame_time.hpp"
#include "rage/time_manager.hpp"
#include "ui/hud.hpp"
#include "localized_text.hpp"

hudDialog* g_pHudDialog = nullptr;  // @ 0x82606628

namespace {

const float kOnlineTimeLimit = 6.0f;    // seconds

/** Buttons for yes, no and cancel, for each of the input modes. @ 0x8202C4EC */
const int kButtons[][hudDialog::kMaxButtons] = {{2, 4, 3}, {21, 4, 20}};

}  // namespace

/** hudDialog::hudDialog @ 0x82321620 | size: 0x174 */
hudDialog::hudDialog() {
    SetMovie("Pong_Popups_001", 400, 400, 400, 400, 0x1400);
    m_reservedBeforeControllers = 200.0f;
    m_sortKey = 8.0f;
    m_bHasPage = false;
    m_bActive = 0;
}

/** hudDialog::~hudDialog @ 0x823217E8, deleting destructor @ 0x82321798 */
hudDialog::~hudDialog() {
    delete m_pMovieInfo;
}

/** hudDialog::OnEnter @ 0x82321858 | size: 0x1C8 */
void hudDialog::OnEnter() {
    m_bActive = 0;
    AdvanceOneFrame();

    {
        FlashLock lock(this);
        const int aspect = GetMovieAspect();
        GetFlashContext()->SetInt("aspect", aspect);
        GetFlashContext()->SetInt("iPopup", 0);
        GetFlashContext()->SetString("iText", "");
        GetFlashContext()->SetInt("iNextPage", 0);
        GetFlashContext()->SetInt("iLastPage", 0);
        GetFlashContext()->SetInt("iDisableHints", 0);
        GetFlashContext()->SetInt("iInputMode", 0);
        GetFlashContext()->SetInt("iDone", 0);
        SendRequestToMovie();
    }

    AdvanceOneFrame();
}

/** hudDialog::SendRequestToMovie @ 0x82321A20 | size: 0x240 */
void hudDialog::SendRequestToMovie() {
    dialogManager* const manager = g_pDialogManager;
    if (manager->Find(m_page, DIALOG_TYPE_ANY, DIALOG_CONTROLLER_ANY)) {
        GetFlashContext()->SetString("iText", m_page.m_text);
        GetFlashContext()->SetString("iTitle", m_page.m_title);
        GetFlashContext()->SetString("iDesc", m_page.m_description);
        GetFlashContext()->SetInt("iTextLines", manager->m_lineCounts[m_page.m_dialogId] + m_page.m_extraLines);
        GetFlashContext()->SetInt("iMESSAGE_TYPE", m_page.m_type);
        GetFlashContext()->SetInt("iIcon", m_page.m_icon);
        GetFlashContext()->SetInt("iInput", m_page.m_inputMode);
        GetFlashContext()->SetInt("iResult", RESULT_UNKNOWN);
        GetFlashContext()->SetInt("ACTIVE_CONTROLLER", m_page.m_controller);
        SetPromptTexts();
        SetPrompts();
        if (m_page.m_pausesGame) {
            ++g_pShell->m_pauseCount;
        }
        m_bHasPage = true;
    } else {
        if (m_bActive) {
            GetFlashContext()->SetInt("iLastPage", 1);
        }
        m_bHasPage = false;
    }
}

/** hudDialog::SetPromptTexts @ 0x82321C60 | size: 0x230 */
void hudDialog::SetPromptTexts() {
    static const struct {
        const char* m_format;
        const char* m_variable;
    } kPrompts[kMaxButtons] = {
        {"prompt_YES_%d", "iPROMPT_YES"},
        {"prompt_NO_%d", "iPROMPT_NO"},
        {"prompt_CANCEL_%d", "iPROMPT_CANCEL"},
    };
    if (m_page.m_buttonCount < 1 || m_page.m_buttonCount > kMaxButtons) {
        return;
    }
    for (int i = 0; i < m_page.m_buttonCount; ++i) {
        char textName[0x40];
        snprintf(textName, sizeof(textName), kPrompts[i].m_format, m_page.m_promptText);
        CopyLocalizedText(textName, m_prompts[i], sizeof(m_prompts[i]));
        GetFlashContext()->SetString(kPrompts[i].m_variable, m_prompts[i]);
    }
}

/** hudDialog::SetPrompts @ 0x82321E90 | size: 0x200 */
void hudDialog::SetPrompts() {
    // The movie wants one less than there are. The first one is always active.
    const bool isValid = m_page.m_buttonCount >= 1 && m_page.m_buttonCount <= kMaxButtons;
    const int count = isValid ? m_page.m_buttonCount : 1;
    GetFlashContext()->SetInt("numberOfPrompts", count - 1);
    for (int i = 0; i < kMaxButtons; ++i) {
        GetFlashContext()->SetArrayElement("iButtonActive", i, rage::swfVALUE(i < count ? 1 : 0));
    }
}

/** hudDialog::Update @ 0x82322090 | size: 0x240 */
void hudDialog::Update() {
    Advance(g_timeManager.m_realFrameTime);
    if (!m_bHasPage) {
        return;
    }

    FlashLock lock(this);
    UpdateButtons();

    // The dialog closes when it is over, when the time is up, or for a more important one.
    const bool isReplaced = g_pDialogManager->m_bIsMoreImportant;
    bool isTimeUp = false;
    int32_t value = 0;
    if (!isReplaced) {
        if (g_pGameData->m_bCanResume) {
            if (m_page.m_timeLeft < 0.0f || m_page.m_timeLeft > kOnlineTimeLimit) {
                m_page.m_timeLeft = kOnlineTimeLimit;
            }
        }
        if (m_page.m_timeLeft >= 0.0f) {
            m_page.m_timeLeft -= g_timeManager.m_realFrameTime;
            if (m_page.m_timeLeft <= 0.0f) {
                m_page.m_timeLeft = 0.0f;
                isTimeUp = true;
            }
        }
        if (!isTimeUp) {
            GetFlashContext()->ReadInt("iNextPage", &value);
        }
    }

    if (!isReplaced && !isTimeUp && value != 1) {
        if (!m_bActive) {
            GetFlashContext()->SetInt("iPopup", 1);
            m_bActive = true;
        }
        return;
    }

    GetFlashContext()->SetInt("iNextPage", 0);
    if (!isReplaced) {
        g_pDialogManager->Remove(m_page.m_type, m_page.m_dialogId);
        GetFlashContext()->ReadInt("iResult", &value);
        g_pDialogManager->m_answer = value;
        g_pDialogManager->m_controller = m_page.m_controller;
        if (m_page.m_callback.m_kind != netCallback::kNone) {
            m_page.m_callback.Invoke(m_page.m_pCallbackEvent);
        }
    }
    if (m_page.m_pausesGame) {
        --g_pShell->m_pauseCount;
    }
    SendRequestToMovie();
}

/** Part of UpdateButtons. */
void hudDialog::ReleaseButtons() {
    for (int i = 0; i < kMaxButtons; ++i) {
        GetFlashContext()->SetArrayElement("iButtonPressed", i, rage::swfVALUE(0));
    }
}

/** hudDialog::UpdateButtons @ 0x823222D0 | size: 0x1A0 — tells the movie which button goes down. */
void hudDialog::UpdateButtons() {
    if (hostFrameTime_IsConsoleStep()) {
        ReleaseButtons();
    }
    for (int controller = 0; controller < 4; ++controller) {
        if (m_page.m_controller != controller && m_page.m_controller < 4) {
            continue;
        }
        const gdInputData& record = g_pInputDataMgr->m_records[controller];
        for (int i = 0; i < kMaxButtons; ++i) {
            const int button = record.RemapButton(kButtons[m_page.m_inputMode][i]);
            if (CheckButtonPressed(&record.m_pButtons[button])) {
                GetFlashContext()->SetArrayElement("iButtonPressed", i, rage::swfVALUE(1));
                return;
            }
        }
    }
}

/** Part of PollFinished. */
bool hudDialog::IsMovieDone() {
    // The original reads an uninitialised stack word when the movie has no
    // "iDone" variable; OnEnter always creates it.
    int32_t done = 0;
    FlashLock lock(this);
    GetFlashContext()->ReadInt("iDone", &done);
    return done > 0;
}

/** hudDialog::PollFinished @ 0x82322470 | size: 0xC0 */
bool hudDialog::PollFinished() {
    if (m_bActive) {
        if (!IsMovieDone()) {
            return false;
        }
    }

    dialogPage next;
    if (!g_pDialogManager->Find(next, DIALOG_TYPE_ANY, DIALOG_CONTROLLER_ANY)) {
        return true;
    }
    OnEnter();
    return false;
}
