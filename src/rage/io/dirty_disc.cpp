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

/** Event: set while the renderer does not draw, so that the message can take the screen. */
extern "C" void* lbl_82606600;      // @ 0x82606600

namespace {

void* s_errorEvent;                 // @ 0x826065F8
void* s_unk826065FC;                // @ 0x826065FC  an event; nothing found that uses it
int32_t s_threadId = -1;            // @ 0x825D0078

/** The thread's function: waits for an error and then draws for ever. @ 0x822E2598 | size: 0x90 */
void DrawMessageThread(void* parameter) {
    fiDirtyDisc* const dirtyDisc = static_cast<fiDirtyDisc*>(parameter);
    if (dirtyDisc == nullptr) {
        rage_DebugLog("You need to initialize the dirty disc system first");
        return;
    }
    sysThread_WaitTimeout(s_errorEvent, 0xFFFFFFFF);
    sysThread_WaitTimeout(lbl_82606600, 0xFFFFFFFF);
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
    s_errorEvent = xam_CreateEvent(nullptr, 1, 0, nullptr);
    s_unk826065FC = xam_CreateEvent(nullptr, 1, 0, nullptr);
    lbl_82606600 = xam_CreateEvent(nullptr, 1, 1, nullptr);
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
    sysIpcSetEvent(s_errorEvent);
    sysThread_WaitTimeout(lbl_82606600, 0xFFFFFFFF);
    xam_70E0(0);                    // XShowDirtyDiscErrorUI: does not return
}
