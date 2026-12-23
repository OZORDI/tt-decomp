/**
 * hud_dialog.cpp — modal dialog box
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Plays the "Pong_Popups_001" movie. pongDialogContext in pong_dialog.cpp
 * drives it.
 *
 * Not lifted: 0x82322090 (Update) and 0x82321A20 (SendRequestToMovie).
 */

#include "hud_internal.hpp"

#include <cstring>

/** hudDialog::hudDialog @ 0x82321620 | size: 0x174 */
hudDialog::hudDialog() {
    m_pMovieInfo = new FlashMovieInfo("Pong_Popups_001", 400, 0x1400);
    m_unk50 = 200.0f;
    m_sortKey = 8.0f;
    m_unk60 = 0;
    m_bActive = 0;
}

/** hudDialog::~hudDialog @ 0x823217E8 (scalar deleting wrapper at 0x82321798) */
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

/** hudDialog::PollFinished @ 0x82322470 | size: 0xC0 */
bool hudDialog::PollFinished() {
    if (m_bActive) {
        // The original reads an uninitialised stack word when the movie has no
        // "iDone" variable; OnEnter always creates it.
        int32_t done = 0;
        {
            FlashLock lock(this);
            GetFlashContext()->ReadInt("iDone", &done);
        }
        if (done <= 0) {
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
