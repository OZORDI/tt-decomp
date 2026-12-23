/**
 * render_thread.hpp — the thread that draws while the game loads
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The thread object hangs off the game loop at +0x22C. The states test and
 * start it with code expanded inline.
 */
#pragma once

#include <cstdint>

#include "rage/game_loop_types.h"

/** What the thread is told to do. It keeps a copy. 0x10 bytes */
struct renderThreadJob {
    void* m_pArgument;                          // +0x00
    void (*m_pRun)(void* argument);             // +0x04  called for every frame
    void* m_unk08;                              // +0x08
    int32_t m_unk0C;                            // +0x0C
};

struct renderThread {
    uint32_t m_unk00;                           // +0x00
    bool m_bRunning;                            // +0x04
    uint8_t m_unk05[2];                         // +0x05
    uint8_t m_unk07;                            // +0x07
    uint8_t m_unk08[0x0C];                      // +0x08
    void* m_hEvent14;                           // +0x14
    uint32_t m_unk18;                           // +0x18
    void* m_hEvent1C;                           // +0x1C
    uint32_t m_unk20;                           // +0x20
    void* m_hStarted;                           // +0x24
    uint8_t m_unk28[0x0C];                      // +0x28
    void* m_hFlashSemaphore;                    // +0x34  see hudFlashBase::LockFlash
    void* m_hMovieSemaphore;                    // +0x38  see pongMovieMgr
    renderThreadJob m_job;                      // +0x3C
};

extern gameLoop* g_pShell;                      // @ 0x825EAB30
extern "C" uint32_t sysThread_WaitTimeout(void* handle, int timeout) __asm__("_sysThread_WaitTimeout");     // @ 0x8242C3B8
extern "C" void sysIpcReleaseSema(void* semaphore, int32_t count, int32_t* previousCount) __asm__("_sysIpcReleaseSema");  // @ 0x82566DC0

// The field of the game loop is a 32-bit guest pointer.
inline renderThread* GetRenderThread() {
    return reinterpret_cast<renderThread*>(static_cast<uintptr_t>(g_pShell->m_nUnknown556));
}
inline bool HasRenderThread() {
    return GetRenderThread() != nullptr;
}
/** False without a thread. */
inline bool IsRenderThreadRunning() {
    return HasRenderThread() && GetRenderThread()->m_bRunning;
}

void StartRenderThread(void (*run)(void* argument), void* argument);
void StartRenderThread();       // drawing what the game loop would draw
void StopRenderThread();

// The movies are shared with the running thread.
inline void LockMovies() {
    sysThread_WaitTimeout(GetRenderThread()->m_hMovieSemaphore, -1);
}
inline void UnlockMovies() {
    sysIpcReleaseSema(GetRenderThread()->m_hMovieSemaphore, 1, nullptr);
}
