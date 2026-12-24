/**
 * render_thread.cpp — the thread that draws while the main thread updates the game
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "render_thread.hpp"

#include "game/pong_draw_bucket.hpp"
#include "graphics/d3d_device.hpp"
#include "rage/dirty_disc.hpp"
#include "rage/sys_thread.h"
#include "ui/movies.hpp"

extern "C" {
extern "C" void rage_DebugLog(const char* format, ...);     // @ 0x8240E6D0, prints in a debug build
extern void* g_pDrawBucketManager;              // @ 0x826064F4
}
void grcDevice_AcquireThreadOwnership(void* device);    // @ 0x8235EB30
void grcDevice_ReleaseThreadOwnership(void* device);    // @ 0x8235EB70

static bool s_isFirstSync = true;       // @ 0x825C40FF

namespace {

constexpr uint32_t kForever = 0xFFFFFFFF;

bool IsSet(void* event) {
    return sysThread_WaitTimeout(event, 0) == 0;
}

void* CreateEvent() {
    return xam_CreateEvent(nullptr, 0, 0, nullptr);
}

/** 0x822C03A8 | size: 0x78 — the parts of a frame that draw. */
void DrawFromRenderThread() {
    g_pMovieMgr->SwitchMovie();
    g_pShell->BeginDraw(false);
    g_pShell->Draw();
    g_pShell->EndDraw();
}

void ClearDrawBuckets() {
    static_cast<pongDrawBucketManager*>(g_pDrawBucketManager)->Clear(true);
}

}  // namespace

/** pongRenderThread::pongRenderThread @ 0x822C0420 | size: 0x1B8 (was xam_0420_g) */
pongRenderThread::pongRenderThread(uint32_t stackSize) : m_stackSize(stackSize) {
    m_hFlashSemaphore = CreateSemaphoreA(nullptr, 1, 1, nullptr);
    m_hMovieSemaphore = CreateSemaphoreA(nullptr, 1, 1, nullptr);
    m_hDraw = CreateEvent();
    m_hFinished = CreateEvent();
    m_hAcquireDevice = CreateEvent();
    m_hReleaseDevice = CreateEvent();
    m_hAcquiredDevice = CreateEvent();
    m_hReleasedDevice = CreateEvent();
    m_hExit = CreateEvent();
    m_hExited = CreateEvent();
    m_threadId = rage_RegisterThread(ThreadMain, this, m_stackSize, 8, "pongRenderThread__Thread", 1, 5);
}

/** pongRenderThread::~pongRenderThread @ 0x822C0628 | size: 0xE0 (was pg_0628_g) */
pongRenderThread::~pongRenderThread() {
    if (m_bRunning) {
        sysThread_WaitTimeout(m_hFinished, kForever);
    }
    m_job = renderThreadJob();
    sysIpcSetEvent(m_hExit);
    sysIpcSetEvent(m_hDraw);
    sysThread_WaitTimeout(m_hExited, kForever);
    // The original forgets the four events of the device.
    for (void* const handle : {m_hFlashSemaphore, m_hMovieSemaphore, m_hDraw, m_hFinished, m_hExit, m_hExited}) {
        sysIpcHandle_Close(handle);
    }
}

/** pongRenderThread::Start @ 0x822C0708 | size: 0xD8 */
void pongRenderThread::Start(const renderThreadJob& job, bool isFree) {
    if (m_bRunning) {
        rage_DebugLog("attempting to start thread when it is already running");
        return;
    }
    ClearDrawBuckets();
    sysIpcResetEvent(g_hRendererIdle);
    grcDevice_ReleaseThreadOwnership(g_pD3DDevice);
    m_job = job;
    m_bFree = isFree;
    sysIpcSetEvent(m_hAcquireDevice);
    sysIpcSetEvent(m_hDraw);
    sysThread_WaitTimeout(m_hAcquiredDevice, kForever);
    if (m_bFree) {
        sysIpcSetEvent(m_hDraw);
    }
    m_bRunning = true;
    s_isFirstSync = true;
}

/** pongRenderThread::Stop @ 0x822C07E0 | size: 0xF8 */
void pongRenderThread::Stop() {
    if (!m_bRunning) {
        rage_DebugLog("attempting to stop thread when it is already stopped");
        return;
    }
    sysIpcSetEvent(m_hReleaseDevice);
    sysIpcSetEvent(g_hRendererIdle);
    if (!m_bFree) {
        sysIpcSetEvent(m_hDraw);
    }
    sysThread_WaitTimeout(m_hReleasedDevice, kForever);
    sysThread_WaitTimeout(m_hFinished, 0);      // resets it
    m_job = renderThreadJob();
    grcDevice_AcquireThreadOwnership(g_pD3DDevice);
    ClearDrawBuckets();
    m_bRunning = false;
    m_bFree = false;
}

/**
 * pongRenderThread::Sync @ 0x822C0B18 | size: 0x130
 *
 * Unless the byte at 0x8260659A is set, which nothing does, the original does not print how long it waited.
 */
void pongRenderThread::Sync() {
    if (!m_bRunning) {
        rage_DebugLog("attempting to sync thread when it is not running");
        return;
    }
    if (m_bFree) {
        return;
    }
    if (!s_isFirstSync && !IsSet(m_hFinished)) {
        sysThread_WaitTimeout(m_hFinished, kForever);
    }
    pongShell::NextFrame();
    if (s_isFirstSync) {
        s_isFirstSync = false;
    }
    sysIpcSetEvent(m_hDraw);
}

/** pongRenderThread::Run @ 0x822C0C48 | size: 0x2A0 (was pg_0C48_g) — the times it can print are left out, see Sync. */
void pongRenderThread::Run() {
    bool ownsDevice = false;
    bool isFree = false;
    for (;;) {
        sysThread_WaitTimeout(m_hDraw, kForever);
        if (IsSet(m_hReleaseDevice)) {
            grcDevice_ReleaseThreadOwnership(g_pD3DDevice);
            sysIpcSetEvent(m_hReleasedDevice);
            rage_DebugLog("pongRenderThread releasing Device");
            ownsDevice = false;
            continue;
        }
        if (IsSet(m_hAcquireDevice)) {
            grcDevice_AcquireThreadOwnership(g_pD3DDevice);
            isFree = m_bFree;
            sysIpcSetEvent(m_hAcquiredDevice);
            rage_DebugLog("pongRenderThread Aquiring Device");
            ownsDevice = true;
            continue;
        }
        if (IsSet(m_hExit)) {
            break;
        }
        if (IsSet(g_hDiscError)) {
            // The message about the disc is drawn by another thread, for ever.
            if (ownsDevice) {
                grcDevice_ReleaseThreadOwnership(g_pD3DDevice);
            }
            sysIpcSetEvent(g_hRendererIdle);
            sysThread_WaitTimeout(g_hDiscErrorDone, kForever);
        }
        m_job.Invoke(nullptr);
        sysIpcSetEvent(isFree ? m_hDraw : m_hFinished);
    }
    rage_DebugLog("pongRenderThread Exiting");
    if (ownsDevice) {
        grcDevice_ReleaseThreadOwnership(g_pD3DDevice);
    }
    sysIpcSetEvent(m_hExited);
}

/** 0x822C0390 | size: 0x18 (was pg_0390_g) */
void pongRenderThread::ThreadMain(void* thread) {
    static_cast<pongRenderThread*>(thread)->Run();
    ExitThread(0);
}

// ── The shell's thread ──

void StartRenderThread() {
    renderThreadJob job;
    job.m_function = reinterpret_cast<void*>(DrawFromRenderThread);
    job.m_kind = renderThreadJob::kPlain;
    GetRenderThread()->Start(job, false);
}

void StartRenderThread(void (*run)(void* argument), void* argument) {
    renderThreadJob job;
    job.m_object = argument;
    job.m_function = reinterpret_cast<void*>(run);
    job.m_kind = renderThreadJob::kPlain;
    GetRenderThread()->Start(job, true);
}

void StopRenderThread() {
    GetRenderThread()->Stop();
}
