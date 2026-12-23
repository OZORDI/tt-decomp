/**
 * hud_legals.cpp — "Rockstar presents" screen at start-up
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Plays the "boot" movie. pongLegalsContext in pong_legals.cpp drives it.
 */

#include "hud_boot_movie.hpp"
#include "hud_internal.hpp"
#include "rage/sys_param.hpp"

extern void rage_debugLog(const void* format, ...);     // @ 0x8240E6D0, no-op in the shipped game
extern sysParam g_noBootMovies;             // @ 0x825CBCAC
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
    m_hStopMovieEvent = CreateManualResetEvent();
    m_hStoppedMovieEvent = CreateManualResetEvent();

    AdvanceOneFrame();
    m_bIsStopping = false;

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

/** hudLegals::RunFrame @ 0x82309740 | size: 0x180 */
void hudLegals::RunFrame(void* argument) {
    hudLegals* const screen = static_cast<hudLegals*>(argument);
    RunBootMovieFrame(screen, {screen->m_pContextCopy, &screen->m_bIsStopping, screen->m_hStopMovieEvent,
                               screen->m_hStoppedMovieEvent,
                               "[Rockstar Presents Movie] Movie stopped, setting StoppedMovieEvent...",
                               "[Rockstar Presents Movie] StopMovieEvent received, stopping movie..."});
}

/** StartLegalsScreen @ 0x822BE180 | size: 0xE8 — method of the game loop, unless -nobootmovie is given. */
void StartLegalsScreen(gameLoop* loop) {
    if (g_noBootMovies.IsSet()) {
        return;
    }
    if (loop->m_pLegalsScreen == nullptr) {
        rage_debugLog("Loading Rockstar Presents screen...");
        hudLegals* const screen = new hudLegals;
        loop->m_pLegalsScreen = screen;
        screen->LoadMovie();
        screen->OnEnter();
        rage_debugLog("Rockstar Presents screen loaded");
    }
    if (HasRenderThread()) {
        StartRenderThread(hudLegals::RunFrame, loop->m_pLegalsScreen);
    }
}
