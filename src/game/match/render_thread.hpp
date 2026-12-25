/**
 * render_thread.hpp — the thread that draws while the main thread updates the game
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The shell owns it. While it runs it owns the graphics device too. The screens
 * start it with a function of their own while they load something.
 */
#pragma once

#include <cstdint>

#include "rage/game_loop_types.h"
#include "rage/net_callback.hpp"
#include "xam/xapi.h"

/** What the thread does for each frame. */
using renderThreadJob = netCallback;

/** 0x4C bytes [vtable @ 0x82059634] */
class pongRenderThread {
public:
    explicit pongRenderThread(uint32_t stackSize);  // @ 0x822C0420
    virtual ~pongRenderThread();                    // [0] @ 0x822C05D8, body @ 0x822C0628

    /**
     * Hands the device over to the thread. With isFree it repeats the job on its own;
     * otherwise it does it once for each call of Sync. @ 0x822C0708 (was pg_0708_g)
     */
    void Start(const renderThreadJob& job, bool isFree);
    /** Waits for the end of the frame and takes the device back. @ 0x822C07E0 (was rage_scene_cleanup) */
    void Stop();
    /** Waits until the last frame is drawn, and starts the next one. @ 0x822C0B18 (was rage_render_scene) */
    void Sync();

    bool IsRunning() const { return m_bRunning; }

    // vtable                                       // +0x00
    bool m_bRunning = false;                        // +0x04
    bool m_reservedAfterRunning = false;            // +0x05  purpose unknown; never read
    bool m_reservedBeforeFree = true;               // +0x06  purpose unknown; never read
    bool m_bFree = false;                           // +0x07  see Start
    uint32_t m_stackSize;                           // +0x08  the original always sets 0x50000
    uint32_t m_reservedAfterStackSize = 0;          // +0x0C  purpose unknown; never read
    uint32_t m_threadId = 0;                        // +0x10
    // Events. Each wait for one resets it.
    void* m_hDraw;                                  // +0x14  start with the next frame
    void* m_hFinished;                              // +0x18  the frame is drawn
    void* m_hAcquireDevice;                         // +0x1C
    void* m_hReleaseDevice;                         // +0x20
    void* m_hAcquiredDevice;                        // +0x24  (was m_hStarted)
    void* m_hReleasedDevice;                        // +0x28
    void* m_hExit;                                  // +0x2C
    void* m_hExited;                                // +0x30
    void* m_hFlashSemaphore;                        // +0x34  see hudFlashBase::LockFlash
    void* m_hMovieSemaphore;                        // +0x38  see pongMovieMgr
    renderThreadJob m_job;                          // +0x3C

private:
    static void ThreadMain(void* thread);           // @ 0x822C0390
    void Run();                                     // @ 0x822C0C48
};

extern gameLoop* g_pShell;                      // @ 0x825EAB30

// ── The shell's thread. The following is expanded inline in the original. ──

inline pongRenderThread* GetRenderThread() {
    return g_pShell->m_pRenderThread;
}
inline bool HasRenderThread() {
    return GetRenderThread() != nullptr;
}
/** False without a thread. */
inline bool IsRenderThreadRunning() {
    return HasRenderThread() && GetRenderThread()->IsRunning();
}

void StartRenderThread(void (*run)(void* argument), void* argument);
void StartRenderThread();       // drawing what the game loop would draw
void StopRenderThread();

// The movies are shared with the running thread.
inline void LockMovies() {
    sysThread_WaitTimeout(GetRenderThread()->m_hMovieSemaphore, 0xFFFFFFFF);
}
inline void UnlockMovies() {
    sysIpcReleaseSema(GetRenderThread()->m_hMovieSemaphore, 1, nullptr);
}
