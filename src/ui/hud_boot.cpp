/**
 * hud_boot.cpp — legal text shown while the game boots
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "hud_internal.hpp"

/** hudBoot::~hudBoot @ 0x823069D8 (scalar deleting wrapper at 0x82306988) */
hudBoot::~hudBoot() {
    delete m_pMovieInfo;
    m_pUnk6C = nullptr;
}

/** hudBoot::OnEnter @ 0x82306A50 | size: 0x164 */
void hudBoot::OnEnter() {
    m_hEvent1 = CreateManualResetEvent();
    m_hEvent2 = CreateManualResetEvent();

    AdvanceOneFrame();
    m_unk60 = 0;

    FlashLock lock(this);
    FlashContext* movie = GetFlashContext();
    FlashContext_SetInt(movie, "aspect", GetMovieAspect());
    FlashContext_SetInt(movie, "ready", 0);
    FlashContext_SetInt(movie, "done", 0);

    CopyLocalizedText("stxt_legals", m_legalText, sizeof(m_legalText));
    FlashContext_SetString(movie, "t_legals", m_legalText);
}
