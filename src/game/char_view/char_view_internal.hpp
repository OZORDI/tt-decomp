/**
 * char_view_internal.hpp — declarations shared by the attract screen and the
 * character viewer
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "game/pong_controls.hpp"
#include "rage/game_loop_types.h"

extern gameLoop* g_pShell;                  // @ 0x825EAB30
extern void* g_ui_context;                  // @ 0x8271A81C  decides which screen is drawn and fades it
extern void* g_pScreenCaptureMgr;           // @ 0x8271A344  pongScreenCaptureMgr
extern void* lbl_8271A320;                  // @ 0x8271A320  full-screen fade
extern ControllerRecords* g_pInputDataMgr; // @ 0x8271A31C
extern const uint8_t g_defaultViewportRect[16];     // @ 0x8261A0C0  16 zero bytes

extern void rage_debugLog(const void* fmt, ...);                    // @ 0x8240E6D0, no-op in the shipped game
extern void fsmMachine_SetNextState(void* machine, int stateIndex); // @ 0x82222800 (was hsmContext_SetNextState)
extern void SendContextMessage(int message, int targets, int argumentCount, int arguments);  // @ 0x8225E6E0
extern void DismissPageGroup(void* uiContext);                      // @ 0x82306000
extern "C" void FadePageGroupOut(void* uiContext, float unkF1, int unk1, int unk2, int unk3);  // @ 0x823061E8
extern void util_94B8(void* fade, int unk1, int unk2, const void* rectA, const void* rectB);   // @ 0x823794B8

constexpr int kMessageTargetsUi = 0x40;
constexpr uint16_t kMessageCloseMenus = 0x2019;

/** True while rendering is skipped or a screen capture asks the screens to stand still. */
inline bool IsScreenBlocked() {
    struct ScreenCaptureView {
        uint8_t m_unk00[0x18];
        uint8_t m_unk18;                    // +0x18
    };
    return g_pShell->m_bSkipRender != 0 ||
           static_cast<const ScreenCaptureView*>(g_pScreenCaptureMgr)->m_unk18 != 0;
}

/** True while the full-screen fade is running. */
inline bool IsScreenFading() {
    struct ScreenFadeView {
        uint8_t m_unk00[0x10];
        int32_t m_unk10;                    // +0x10  -1 in both fields means idle
        int32_t m_unk14;                    // +0x14
    };
    const ScreenFadeView* fade = static_cast<const ScreenFadeView*>(lbl_8271A320);
    return fade->m_unk10 != -1 || fade->m_unk14 != -1;
}

/** Starts the full-screen fade unless one is running. */
inline void StartScreenFade(int unk1, int unk2) {
    if (!IsScreenFading()) {
        util_94B8(lbl_8271A320, unk1, unk2, g_defaultViewportRect, g_defaultViewportRect);
    }
}
