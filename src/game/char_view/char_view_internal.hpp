/**
 * char_view_internal.hpp — declarations shared by the attract screen and the
 * character viewer
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "game/pong_controls.hpp"
#include "game/screen_capture.hpp"
#include "game/screen_transition.hpp"
#include "rage/game_loop_types.h"

extern gameLoop* g_pShell;                  // @ 0x825EAB30
extern void* g_ui_context;                  // @ 0x8271A81C  decides which screen is drawn and fades it
extern ControllerRecords* g_pInputDataMgr; // @ 0x8271A31C

extern void rage_debugLog(const void* fmt, ...);                    // @ 0x8240E6D0, no-op in the shipped game
extern void fsmMachine_SetNextState(void* machine, int stateIndex); // @ 0x82222800 (was hsmContext_SetNextState)
extern void SendContextMessage(int message, int targets, int argumentCount, int arguments);  // @ 0x8225E6E0
extern void DismissPageGroup(void* uiContext);                      // @ 0x82306000
extern "C" void FadePageGroupOut(void* uiContext, float unkF1, int unk1, int unk2, int unk3);  // @ 0x823061E8

constexpr int kMessageTargetsUi = 0x40;
constexpr uint16_t kMessageCloseMenus = 0x2019;

/** True while rendering is skipped or a screen capture asks the screens to stand still. */
inline bool IsScreenBlocked() {
    return g_pShell->m_bSkipRender != 0 || g_pScreenCaptureMgr->m_captures[0].m_bActive;
}

/** Starts a full-screen effect unless one is running. */
inline void StartTransition(pongScrnTransitionMgr::Transition transition, bool capture) {
    if (!g_pScreenTransitions->IsRunning()) {
        g_pScreenTransitions->Start(transition, capture);
    }
}
