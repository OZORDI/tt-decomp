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

extern const uint8_t g_defaultViewportRect[16];     // @ 0x8261A0C0  16 zero bytes in the image
extern void* g_pDialogManager;                      // @ 0x8271A33C

// Takes the next waiting dialog out of the queue. Returns false when there is
// none. Both callers seen pass -1 for the last two arguments. @ 0x822ECD68
extern bool dialogQueue_TakeNext(void* queue, hudDialog::Request* request, int unk1, int unk2);

/** hudDialog::hudDialog @ 0x82321620 | size: 0x174 */
hudDialog::hudDialog() {
    m_request.m_timeLeft = -1.0f;
    m_request.m_unk68 = 0;
    m_request.m_mode = 0;
    m_request.m_dialogId = 0;
    m_request.m_unk74 = 0;
    m_request.m_unk78 = 1;
    std::memcpy(m_request.m_unk7C, g_defaultViewportRect, sizeof(m_request.m_unk7C));
    m_request.m_unk8C = 0;
    m_request.m_playerIndex = -1;
    m_request.m_unk94 = 0;
    m_request.m_unk98 = 0;
    m_request.m_unk9C = 0;
    m_request.m_unkA0 = 0;

    m_pMovieInfo = new FlashMovieInfo("Pong_Popups_001", 400, 0x1400);
    m_unk50 = 200.0f;
    m_unk08 = 8.0f;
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
        FlashContext* movie = GetFlashContext();
        FlashContext_SetInt(movie, "aspect", GetMovieAspect());
        FlashContext_SetInt(movie, "iPopup", 0);
        FlashContext_SetString(movie, "iText", "");
        FlashContext_SetInt(movie, "iNextPage", 0);
        FlashContext_SetInt(movie, "iLastPage", 0);
        FlashContext_SetInt(movie, "iDisableHints", 0);
        FlashContext_SetInt(movie, "iInputMode", 0);
        FlashContext_SetInt(movie, "iDone", 0);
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
            FlashContext_ReadInt(GetFlashContext(), "iDone", &done);
        }
        if (done <= 0) {
            return false;
        }
    }

    Request nextRequest;
    if (!dialogQueue_TakeNext(g_pDialogManager, &nextRequest, -1, -1)) {
        return true;
    }
    OnEnter();
    return false;
}
