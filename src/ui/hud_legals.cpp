/**
 * hud_legals.cpp — "Rockstar presents" screen at start-up
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Plays the "boot" movie. pongLegalsContext in pong_legals.cpp drives it.
 */

#include "hud_internal.hpp"

extern int g_legalScreenVersion;            // @ 0x8260652C  "LegalScreen" in versions.xml

/** hudLegals::hudLegals @ 0x82309358 */
hudLegals::hudLegals() : m_pContextCopy(nullptr) {
    m_pMovieInfo = new FlashMovieInfo("boot", 200, 0x1400);
    m_sortKey = 1.0f;
}

/** hudLegals::~hudLegals @ 0x82309498 (scalar deleting wrapper at 0x82309448) */
hudLegals::~hudLegals() {
    delete m_pMovieInfo;
    m_pContextCopy = nullptr;
}

/** hudLegals::LoadMovie @ 0x82309510 | size: 0x6C */
void hudLegals::LoadMovie() {
    Load(g_legalScreenVersion + 50);

    FlashLock lock(this);
    m_pContextCopy = GetFlashContext();
}

/** hudLegals::OnEnter @ 0x82309580 */
void hudLegals::OnEnter() {
    m_hEvent1 = CreateManualResetEvent();
    m_hEvent2 = CreateManualResetEvent();

    AdvanceOneFrame();
    m_unkE0 = 0;

    FlashLock lock(this);
    rage::swfCONTEXT* movie = GetFlashContext();
    movie->SetInt("aspect", GetMovieAspect());
    movie->SetInt("ready", 1);
    movie->SetInt("done", 0);
    movie->SetInt("quit", 0);

    CopyLocalizedText("stxt_rockstar_presents", m_presentsText, sizeof(m_presentsText));
    movie->SetString("t_rockstar_presents", m_presentsText);
    CopyLocalizedText("stxt_san_diego_production", m_productionText, sizeof(m_productionText));
    movie->SetString("t_san_diego_production", m_productionText);
}
