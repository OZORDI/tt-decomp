/**
 * pong_frontend_state.cpp — front end state: getting in and out of the menus
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "game/pong_frontend.hpp"

#include "data/player_slots.hpp"
#include "match/pong_states_internal.hpp"
#include "match/render_thread.hpp"

extern uint8_t g_creditsRollVisible;                // @ 0x8260660E  set when the credits follow a match
extern void* g_renderContext;                       // @ 0x826063D4  post effects object
extern void* g_pLightShaftMgr;                      // @ 0x82606684
extern void* lbl_82606688;                          // @ 0x82606688

// Command line options: { name, value, ... }.
extern const char* g_optionNoMultithreadFe[4];      // @ 0x825D07F4  "nomultithreadfe"
extern const char* g_optionNoDof[4];                // @ 0x825CA360  "nodof"

extern "C" {
void pg_SleepYield(int milliseconds);                                   // @ 0x82566C80
void sysIpcResetEvent(void* event) __asm__("_sysIpcResetEvent");        // @ 0x82566ED8
void FadePageGroupOut(void* uiContext, float unkF1, int unk1, int unk2, int unk3);  // @ 0x823061E8
}

// Sets the byte at +0x70 of the screen switcher, without which its fades do
// nothing. @ 0x82306518
extern void pg_6518_g(void* uiContext, int enabled);

namespace {

enum {
    MESSAGE_FRONTEND_ENTERED = 0x801,
    MESSAGE_FRONTEND_LEFT = 0x802,
};
const int kPollMilliseconds = 15;

bool IsOptionSet(const char* const* option) {
    return option[1] != nullptr;
}

template <typename T>
T& FieldAt(void* object, int offset) {
    return *reinterpret_cast<T*>(static_cast<uint8_t*>(object) + offset);
}

// The effects of a match that must not carry over into the menus. Only the
// first is known: it depends on the "nodof" (depth of field) option.
void ResetMatchEffects() {
    if (!IsOptionSet(g_optionNoDof)) {
        FieldAt<uint8_t>(g_renderContext, 0xFC) = 0;
    }
    FieldAt<uint8_t>(g_pLightShaftMgr, 0x64) = 0;
    FieldAt<uint8_t>(lbl_82606688, 0x0C) = 0;
}

void RequestDeactivationOfBothPlayers() {
    PlayerManagerView* const manager = GetPlayerManager();
    for (int slot = 0; slot < PlayerManagerView::SLOT_COUNT; ++slot) {
        RequestPlayerDeactivation(manager, slot);
    }
}

void StopRenderThreadForMenus() {
    if (IsOptionSet(g_optionNoMultithreadFe) && IsRenderThreadRunning()) {
        StopRenderThread();
    }
}

void SendFrontendMessage(int message) {
    SendContextMessage(message, kMessageTargetsUi, 0, 0);
}

// The front end's screens count as visible only while the state is current.
void SetScreensCurrent(pongFrontendContext* context, bool current) {
    if (context->m_pHud != nullptr) {
        context->m_pHud->m_bReportButtons = current;
    }
    if (context->m_pLeaderboards != nullptr && context->m_pLeaderboards->m_pHud != nullptr) {
        context->m_pLeaderboards->m_pHud->m_bReportButtons = current;
    }
}

}  // namespace

void pongFrontendState::onCreate(int) {
    ActivateContext(m_pContext);
}

void pongFrontendState::onDestroy() {
    DestroyContext(m_pContext);
}

/** pongFrontendState::GetName @ 0x82310EA8 | size: 0xC */
const char* pongFrontendState::GetName() const {
    return "pongFrontendState";
}

/** pongFrontendState::Init @ 0x823106E0 | size: 0x70 */
void pongFrontendState::Init() {
    m_pContext = new pongFrontendContext(this);
    m_pContext->Load();
}

/**
 * pongFrontendState::onEnterState @ 0x82310750 | size: 0x3D0
 *
 * The legals screen (state 4) also switches here, but the original's jump
 * table treats that as an invalid previous state.
 */
void pongFrontendState::onEnterState(int previousState) {
    g_pShell->m_bClearColor = 1;
    SetScreensCurrent(m_pContext, true);

    switch (previousState) {
    case GAME_STATE_INIT:
    case GAME_STATE_BOOT:
    case GAME_STATE_LOADING:
    case GAME_STATE_GAME: {
        const bool isStartup = previousState == GAME_STATE_INIT || previousState == GAME_STATE_BOOT;
        if (isStartup) {
            if (!IsOptionSet(g_optionNoMultithreadFe) && HasRenderThread() && !IsRenderThreadRunning()) {
                StartRenderThread();
            }
            GetContextStack()->Push(m_pContext);
        }
        StopRenderThreadForMenus();
        SendFrontendMessage(MESSAGE_FRONTEND_ENTERED);
        ResetMatchEffects();
        RequestDeactivationOfBothPlayers();
        m_pContext->Restart(!isStartup);
        break;
    }

    case GAME_STATE_CREDITS:
        if (g_creditsRollVisible) {
            StopRenderThreadForMenus();
            ResetMatchEffects();
            RequestDeactivationOfBothPlayers();
            m_pContext->Restart(true);
        }
        SendFrontendMessage(MESSAGE_FRONTEND_ENTERED);
        break;

    case GAME_STATE_ATTRACT:
        SendFrontendMessage(MESSAGE_FRONTEND_ENTERED);
        break;

    case GAME_STATE_CHAR_VIEW:
        SendFrontendMessage(MESSAGE_FRONTEND_ENTERED);
        RequestDeactivationOfBothPlayers();
        pg_6518_g(g_ui_context, 1);
        break;

    case GAME_STATE_DIALOG:
        break;

    default:
        rage_debugLog("entered frontend state from invalid state %s (%d)",
                      fsmMachine_GetStateName(m_pMachine, previousState), previousState);
        break;
    }
}

/** pongFrontendState::onExitState @ 0x82310B20 | size: 0x1DC */
void pongFrontendState::onExitState(int nextState) {
    SetScreensCurrent(m_pContext, false);

    switch (nextState) {
    case GAME_STATE_END:
        g_pShell->m_bClearColor = 0;
        SendFrontendMessage(MESSAGE_FRONTEND_LEFT);
        GetContextStack()->SetPendingLeave();
        break;

    case GAME_STATE_ATTRACT:
    case GAME_STATE_CREDITS:
        SendFrontendMessage(MESSAGE_FRONTEND_LEFT);
        break;

    case GAME_STATE_CHAR_VIEW:
        SendFrontendMessage(MESSAGE_FRONTEND_LEFT);
        pg_6518_g(g_ui_context, 0);
        break;

    case GAME_STATE_LOADING:
        g_pShell->m_bClearColor = 0;
        SendFrontendMessage(MESSAGE_FRONTEND_LEFT);
        StopAllCharacterLoad(GetPlayerManager());
        RequestDeactivationOfBothPlayers();
        WaitForCharLoadToEnd();
        FadePageGroupOut(g_ui_context, 0.0f, -1, 0, 0);
        break;

    case GAME_STATE_DIALOG:
        break;

    default:
        rage_debugLog("exiting frontend state to invalid state %s (%d)",
                      fsmMachine_GetStateName(m_pMachine, nextState), nextState);
        break;
    }
}

/** pongFrontendState::WaitForCharLoadToEnd @ 0x82310D00 | size: 0x1A4 */
void pongFrontendState::WaitForCharLoadToEnd() {
    typedef void (*ManagerMethod)(PlayerManagerView* manager);

    bool loading;
    do {
        loading = false;
        for (int slot = 0; slot < PlayerManagerView::SLOT_COUNT; ++slot) {
            if (IsCharacterLoading(GetPlayerManager(), slot)) {
                loading = true;
                StopCharacterLoad(GetPlayerManager(), slot);
                rage_debugLog("pongFrontendState::WaitForCharLoadToEnd() - waiting for player[%d] load to finish",
                              slot);
            }
        }
        if (loading) {
            PlayerManagerView* const manager = GetPlayerManager();
            reinterpret_cast<ManagerMethod>(manager->m_pVtable[32])(manager);
            pg_SleepYield(kPollMilliseconds);
        }
    } while (loading);

    for (int slot = 0; slot < PlayerManagerView::SLOT_COUNT; ++slot) {
        PlayerManagerView* const manager = GetPlayerManager();
        sysIpcResetEvent(manager->m_hStopLoadEvents[manager->m_slotPlayers[slot]]);
    }

    bool playersLeft;
    do {
        playersLeft = false;
        PlayerManagerView* const manager = GetPlayerManager();
        for (int slot = 0; slot < PlayerManagerView::SLOT_COUNT; ++slot) {
            DeactivatePlayerIfRequested(manager, slot);
        }
        for (int slot = 0; slot < PlayerManagerView::SLOT_COUNT; ++slot) {
            if (manager->m_pPlayers[manager->m_slotPlayers[slot]] != nullptr) {
                playersLeft = true;
                rage_debugLog("pongFrontendState::WaitForCharLoadToEnd() - need to deactivate player[%d]", slot);
                RequestPlayerDeactivation(manager, slot);
            }
        }
        if (playersLeft) {
            pg_SleepYield(kPollMilliseconds);
        }
    } while (playersLeft);
}
