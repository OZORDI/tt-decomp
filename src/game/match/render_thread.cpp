/**
 * render_thread.cpp — starting and stopping the thread that draws while the
 * game loads
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "render_thread.hpp"

#include "ui/movies.hpp"

extern void pg_0708_g(void* thread, const void* job, uint8_t flag);     // @ 0x822C0708
extern "C" void rage_scene_cleanup(void* thread);   // @ 0x822C07E0  stops the thread, despite the name

namespace {

/**
 * 0x822C03A8 | size: 0x74 — the drawing itself.
 * Slots 25, 27 and 29 of the game loop object are not identified.
 */
void DrawFromRenderThread(void* argument) {
    (void)argument;
    typedef void (*LoopMethodInt)(gameLoop* loop, int argument);
    typedef void (*LoopMethod)(gameLoop* loop);

    g_pMovieMgr->SwitchMovie();
    reinterpret_cast<LoopMethodInt>(g_pShell->vtable[25])(g_pShell, 0);
    reinterpret_cast<LoopMethod>(g_pShell->vtable[27])(g_pShell);
    reinterpret_cast<LoopMethod>(g_pShell->vtable[29])(g_pShell);
}

}  // namespace

void StartRenderThread() {
    const renderThreadJob job = {nullptr, DrawFromRenderThread, nullptr, 1};
    pg_0708_g(GetRenderThread(), &job, 0);
}

void StartRenderThread(void (*run)(void* argument), void* argument) {
    const renderThreadJob job = {argument, run, nullptr, 1};
    pg_0708_g(GetRenderThread(), &job, 1);
}

void StopRenderThread() {
    rage_scene_cleanup(GetRenderThread());
}
