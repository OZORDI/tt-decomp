/**
 * render_thread.cpp — starting and stopping the thread that draws while the
 * game loads
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "render_thread.hpp"

#include <cstdint>

#include "rage/game_loop_types.h"

extern gameLoop* g_loop_obj_ptr;                    // @ 0x825EAB30
extern void* g_ui_context;                          // @ 0x8271A81C

extern void pg_5D50_g(void* uiContext);             // @ 0x82305D50
extern void pg_0708_g(void* thread, const void* params, uint8_t flag);  // @ 0x822C0708  takes four 32-bit words
extern "C" void rage_scene_cleanup(void* thread);   // @ 0x822C07E0  stops the thread, despite the name

namespace {

struct RenderThreadParams {
    uint32_t m_unk00;
    uint32_t m_function;        // guest pointer: truncated on a 64-bit host
    uint32_t m_unk08;
    uint32_t m_unk0C;
};

// The part of the thread object looked at here.
struct RenderThreadView {
    uint32_t m_unk00;
    uint8_t m_bRunning;         // +0x04
};

RenderThreadView* GetRenderThread() {
    return reinterpret_cast<RenderThreadView*>(static_cast<uintptr_t>(g_loop_obj_ptr->m_nUnknown556));
}

/**
 * 0x822C03A8 | size: 0x74 — the drawing itself.
 * Slots 25, 27 and 29 of the game loop object are not identified.
 */
void DrawFromRenderThread() {
    typedef void (*LoopMethodInt)(gameLoop* loop, int argument);
    typedef void (*LoopMethod)(gameLoop* loop);

    pg_5D50_g(g_ui_context);
    reinterpret_cast<LoopMethodInt>(g_loop_obj_ptr->vtable[25])(g_loop_obj_ptr, 0);
    reinterpret_cast<LoopMethod>(g_loop_obj_ptr->vtable[27])(g_loop_obj_ptr);
    reinterpret_cast<LoopMethod>(g_loop_obj_ptr->vtable[29])(g_loop_obj_ptr);
}

}  // namespace

bool HasRenderThread() {
    return GetRenderThread() != nullptr;
}

bool IsRenderThreadRunning() {
    return HasRenderThread() && GetRenderThread()->m_bRunning != 0;
}

void StartRenderThread() {
    const RenderThreadParams params = {
        0, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&DrawFromRenderThread)), 0, 1
    };
    pg_0708_g(GetRenderThread(), &params, 0);
}

void StopRenderThread() {
    rage_scene_cleanup(GetRenderThread());
}
