/**
 * dirty_disc.cpp — what the game shows when the disc cannot be read
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage/dirty_disc.hpp"

#include <cstdint>

#include "rage/sys_thread.h"
#include "xam/xam_utils.h"
#include "xam/xapi.h"

extern "C" void rage_DebugLog(const char* format, ...);     // empty in this build @ 0x8240E6D0

fiDirtyDisc* g_dirtyDisc;           // @ 0x82606604

void* g_hDiscError;                 // @ 0x826065F8
void* g_hDiscErrorDone;             // @ 0x826065FC
void* g_hRendererIdle;              // @ 0x82606600

namespace {

int32_t s_threadId = -1;            // @ 0x825D0078

/** The thread's function: waits for an error and then draws for ever. @ 0x822E2598 | size: 0x90 */
void DrawMessageThread(void* parameter) {
    fiDirtyDisc* const dirtyDisc = static_cast<fiDirtyDisc*>(parameter);
    if (dirtyDisc == nullptr) {
        rage_DebugLog("You need to initialize the dirty disc system first");
        return;
    }
    sysThread_WaitTimeout(g_hDiscError, 0xFFFFFFFF);
    sysThread_WaitTimeout(g_hRendererIdle, 0xFFFFFFFF);
    dirtyDisc->Begin();
    for (;;) {
        dirtyDisc->Draw();
    }
}

} // namespace

/** SetupDirtyDisc @ 0x822E2430 | size: 0xDC */
void SetupDirtyDisc() {
    if (g_dirtyDisc == nullptr) {
        rage_DebugLog("You need to initialize the dirty disc system first");
        return;
    }
    g_hDiscError = xam_CreateEvent(nullptr, 1, 0, nullptr);
    g_hDiscErrorDone = xam_CreateEvent(nullptr, 1, 0, nullptr);
    g_hRendererIdle = xam_CreateEvent(nullptr, 1, 1, nullptr);
    s_threadId = static_cast<int32_t>(rage_RegisterThread(
        DrawMessageThread, g_dirtyDisc, 0x18000, 8, "DirtyDiscRenderThread", 1, 0));
}

/** ShowDirtyDiscError @ 0x822E2510 | size: 0x88 */
void ShowDirtyDiscError() {
    if (g_dirtyDisc == nullptr) {
        rage_DebugLog("You need to initialize the dirty disc system first");
        return;
    }
    if (s_threadId == -1) {
        rage_DebugLog("You need to call SetupDirtyDisc() first");
        return;
    }
    sysIpcSetEvent(g_hDiscError);
    sysThread_WaitTimeout(g_hRendererIdle, 0xFFFFFFFF);
    XShowDirtyDiscErrorUI(0);       // XShowDirtyDiscErrorUI: does not return
}
