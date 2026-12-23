/**
 * hud_boot.cpp — legal text shown while the game boots
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "hud_boot_movie.hpp"

#include "hud_internal.hpp"
#include "graphics/grc_device.hpp"
#include "rage/sys_param.hpp"

extern int g_bootScreenVersion;                 // @ 0x82606528  "BootScreen" in versions.xml
extern "C" void rage_render_default(void);      // @ 0x822C08D8
extern "C" int sysIpcSetEvent(void* event) __asm__("_sysIpcSetEvent");      // @ 0x82566C40
extern void rage_debugLog(const void* format, ...);     // @ 0x8240E6D0, no-op in the shipped game

sysParam g_noBootMovies("nobootmovie");        // @ 0x825CBCAC

/** Written out for both screens in the original. */
void RunBootMovieFrame(hudFlashBase* screen, const BootMovie& movie) {
    sysThread_WaitTimeout(GetRenderThread()->m_hFlashSemaphore, -1);
    if (*movie.m_pIsStopping) {
        int32_t isDone = 0;
        movie.m_pContext->ReadInt("done", &isDone);
        if (isDone > 0) {
            rage_debugLog(movie.m_stoppedLog);
            sysIpcSetEvent(movie.m_hStoppedEvent);
        }
    } else if (sysThread_WaitTimeout(movie.m_hStopEvent, 0) == 0) {
        rage_debugLog(movie.m_stoppingLog);
        movie.m_pContext->SetInt("ready", 1);
        *movie.m_pIsStopping = true;
    }
    // One frame of the movie each time.
    movie.m_pContext->Advance(256.0f / static_cast<float>(movie.m_pContext->m_pFile->m_frameRateFixed), true, true);
    sysIpcReleaseSema(GetRenderThread()->m_hFlashSemaphore, 1, nullptr);

    rage_render_default();
    grcDevice_BeginFrame();
    grcClear(true, 0xFF000000, true, 1.0f, 0);
    static_cast<pongRenderable*>(screen)->Draw(0);
    grcDevice_EndFrame(nullptr);
}

/** hudBoot::hudBoot @ 0x82306898 | size: 0xEC */
hudBoot::hudBoot() : m_pContextCopy(nullptr) {
    m_pMovieInfo = new FlashMovieInfo("legals", 200, 0x1400);
    m_sortKey = 1.0f;
}

/** hudBoot::~hudBoot @ 0x823069D8 (scalar deleting wrapper at 0x82306988) */
hudBoot::~hudBoot() {
    delete m_pMovieInfo;
    m_pContextCopy = nullptr;
}

/** hudBoot::OnEnter @ 0x82306A50 | size: 0x164 */
void hudBoot::OnEnter() {
    m_hStopMovieEvent = CreateManualResetEvent();
    m_hStoppedMovieEvent = CreateManualResetEvent();

    AdvanceOneFrame();
    m_bIsStopping = false;

    FlashLock lock(this);
    rage::swfCONTEXT* movie = GetFlashContext();
    movie->SetInt("aspect", GetMovieAspect());
    movie->SetInt("ready", 0);
    movie->SetInt("done", 0);

    CopyLocalizedText("stxt_legals", m_legalText, sizeof(m_legalText));
    movie->SetString("t_legals", m_legalText);
}

/** hudBoot::RunFrame @ 0x82306BB8 | size: 0x180 */
void hudBoot::RunFrame(void* argument) {
    hudBoot* const screen = static_cast<hudBoot*>(argument);
    RunBootMovieFrame(screen, {screen->m_pContextCopy, &screen->m_bIsStopping, screen->m_hStopMovieEvent,
                               screen->m_hStoppedMovieEvent,
                               "[Boot Movie] Movie stopped, setting StoppedMovieEvent...",
                               "[Boot Movie] StopMovieEvent received, stopping movie..."});
}

/** StartBootScreen @ 0x822BE040 | size: 0x140 — method of the game loop, unless -nobootmovie is given. */
void StartBootScreen(gameLoop* loop) {
    if (g_noBootMovies.IsSet()) {
        return;
    }
    if (loop->m_pBootScreen == nullptr) {
        rage_debugLog("Loading boot screen...");
        hudBoot* const screen = new hudBoot;
        loop->m_pBootScreen = screen;
        screen->Load(g_bootScreenVersion + 50);
        {
            FlashLock lock(screen);
            screen->m_pContextCopy = screen->GetFlashContext();
        }
        static_cast<hudBoot*>(loop->m_pBootScreen)->OnEnter();
        rage_debugLog("Boot screen loaded");
    }
    loop->m_bThreadStopped = false;
    if (IsRenderThreadRunning()) {
        StopRenderThread();
        loop->m_bThreadStopped = true;
    }
    if (HasRenderThread()) {
        StartRenderThread(hudBoot::RunFrame, loop->m_pBootScreen);
    }
}
