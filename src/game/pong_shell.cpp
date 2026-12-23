/**
 * pong_shell.cpp — what the game does in each frame besides its state
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "pong_shell.hpp"

#include <cstring>

#include "camera/pong_camera.hpp"
#include "cutscene/cutscene_manager.hpp"
#include "data/gd_game_data.hpp"
#include "data/gd_vibration_data.hpp"
#include "data/player_slots.hpp"
#include "dialog/dialog_manager.hpp"
#include "graphics/grc_device.hpp"
#include "graphics/grc_tiling.hpp"
#include "match/match_timing.hpp"
#include "match/pong_context.hpp"
#include "misc/pong_save_file.hpp"
#include "network/pong_net.hpp"
#include "network/pong_net_clock.hpp"
#include "network/pong_net_events.hpp"
#include "pong_controls.hpp"
#include "pong_draw_bucket.hpp"
#include "pong_graphics_manager.hpp"
#include "pong_motion_blur.hpp"
#include "pong_post_effects.hpp"
#include "rage/audio/aud_control.hpp"
#include "rage/grmodel/grm_geometry.hpp"
#include "rage/io_pad.hpp"
#include "rage/save_game.hpp"
#include "rage/swf_internal.hpp"
#include "rage/time_base.h"
#include "save/mc_memcard.hpp"
#include "screen_capture.hpp"
#include "screen_transition.hpp"
#include "ui/movies.hpp"
#include "xam/input.h"
#include "xam/xapi.h"

extern pongShell* g_pShell;                         // @ 0x825EAB30
extern void* g_pongMatchTiming;                     // @ 0x8271A2E8  a pongMatchTiming
extern void* g_pDrawBucketManager;                  // @ 0x826064F4  a pongDrawBucketManager
extern void* g_pPlayerMgr;                          // @ 0x82606430  a plrPlayerMgr
extern void* g_pAudioManager;                       // @ 0x82606410  a pongAudioManager
extern void* g_pCameraMgr;                          // @ 0x8260641C  a pongCameraMgr
extern ControllerRecords* g_pInputDataMgr;          // @ 0x8271A31C
extern mcMemcardControl* g_pMemcardControl;         // @ 0x8271A7C0
extern uint32_t g_activeBallNodePtr;                // @ 0x82606570  gmBallNode
extern void* g_pHudOverlay;                         // @ 0x825EBAA0  the current cameraViewport
extern "C" {
extern uint32_t g_phFrameIndex;                     // @ 0x826065DC  the frame that is being filled
extern uint32_t g_phFrameCounter;                   // @ 0x825C4898  the frame that is being drawn
}
extern uint32_t g_grmWriteFrame;                    // @ 0x82606348
extern uint32_t g_grmMemExportFrame;                // @ 0x8260634C
extern void nop_8240E6D0(const void* format, ...) __asm__("_nop_8240E6D0");  // @ 0x8240E6D0, prints in a debug build
extern void ControllerRecords_Update(ControllerRecords* records);   // @ 0x821E0B00
void game_2E80(void* pViewport);                    // @ 0x82152E80  sends its matrices to the device

static pongDrawBucketManager* GetDrawBuckets() {
    return static_cast<pongDrawBucketManager*>(g_pDrawBucketManager);
}

static pongGraphicsManager* GetGraphicsManager() {
    return static_cast<pongGraphicsManager*>(g_phShadowState);
}

/** pongShell::pongShell @ 0x822BC2D0 | size: 0x108 (was gameLoop_init_C2D0). The original does not set m_unk23C. */
pongShell::pongShell() : m_unk23C(0) {}

/** pongShell::~pongShell @ 0x822BC3D8 | size: 0x68 — only what the base classes do. */
pongShell::~pongShell() = default;

// ─────────────────────────────────────────────────────────────────────────────
// Update
// ─────────────────────────────────────────────────────────────────────────────

/** pongShell::onBeginUpdate @ 0x822BDC38 | size: 0x44 */
void pongShell::onBeginUpdate() {
    if (!m_bSkipRender && !g_pScreenCaptureMgr->m_captures[0].m_bActive) {
        static_cast<pongMatchTiming*>(g_pongMatchTiming)->Update();
    }
}

/** Part of OnBeforeUpdate. The window of the console pauses a match. */
void pongShell::UpdateNotifications() {
    enum : uint32_t { kSystemUi = 9, kStorageDevicesChanged = 0xB };
    enum { EVENT_SYSTEM_PAUSE = 0x819, EVENT_SYSTEM_RESUME = 0x81A, TARGET_40 = 0x40 };

    if (m_hNotifications == nullptr) {
        return;
    }
    uint32_t notification;
    uint32_t argument;
    while (XNotifyGetNext(m_hNotifications, 0, &notification, &argument) != 0) {
        nop_8240E6D0("Received system notification: %d %d", notification, argument);
        if (notification == kSystemUi) {
            m_bSystemUIOpen = argument != 0;
            if (m_bSystemUIOpen) {
                g_pVibMgr->StopAll();
            }
        }
        if (notification == kStorageDevicesChanged) {
            for (saveGameUser& user : g_saveGameUsers) {
                user.ForgetDevice();
            }
        }
    }

    if (m_bSystemUIOpen) {
        if (m_bClearStencil && !m_bClear5) {
            if (g_pGameData->IsOnlineMatch()) {
                ++g_pScreenCaptureMgr->m_onlinePauseCount;
            } else {
                ++m_nPendingUpdates;
            }
            PostGameMessage(EVENT_SYSTEM_PAUSE, TARGET_40, 0, nullptr);
            m_bClear5 = true;
        }
    } else if (m_bClear5) {
        if (!g_pGameData->IsOnlineMatch()) {
            --m_nPendingUpdates;
        } else if (g_pScreenCaptureMgr->m_onlinePauseCount > 0) {
            --g_pScreenCaptureMgr->m_onlinePauseCount;
        }
        PostGameMessage(EVENT_SYSTEM_RESUME, TARGET_40, 0, nullptr);
        m_bClear5 = false;
    }
}

/** pongShell::OnBeforeUpdate @ 0x822BCF08 | size: 0x31C */
void pongShell::OnBeforeUpdate() {
    DispatchQueuedGameEvents();
    for (int32_t i = 0; i < rage::g_audNumListeners; ++i) {
        rage::audListener& listener = rage::g_audListeners[i];
        listener.m_previousPosition = listener.m_position;
        listener.m_unk70 = listener.m_matrix;
        listener.m_unk00 = false;
    }
    rage::g_audNumListeners = 0;

    pongnet::PongNet::Get()->UpdateClocks();
    pongnet::PongNet::Get()->Update();
    g_pCutScenePlayer->Update();
    g_pMemcardControl->Update();
    g_pSaveFile->Update();
    UpdateNotifications();
}

/** Part of OnAfterUpdate: asks for a controller that was taken away in a match on this console. */
void pongShell::CheckControllers() {
    enum { DIALOG_CONTROLLER_LOST = 0x2E, CONTROL_MODE_PAD = 1 };

    const bool isLocalMatch = !g_pGameData->IsOnlineMatch() && m_bClearStencil;
    if (g_pDialogManager->Contains(9, DIALOG_CONTROLLER_LOST) || !isLocalMatch) {
        return;
    }
    for (int player = 0; player < 2; ++player) {
        const uint32_t controller = static_cast<uint32_t>(g_pInputDataMgr->m_playerControllers[player]);
        if (g_pGameData->m_controlModes[player] != CONTROL_MODE_PAD || controller > 3 ||
            g_ioPads[controller].m_bConnected) {
            continue;
        }
        dialogRequest request;
        request.m_timeLeft = -1.0f;
        request.m_priority = 2;
        request.m_type = 9;
        request.m_dialogId = DIALOG_CONTROLLER_LOST;
        request.m_promptText = 3;
        request.m_buttonCount = 1;
        request.m_controller = static_cast<int32_t>(controller);
        request.m_unk34 = true;
        g_pDialogManager->Add(request, true, nullptr);
        g_pDialogManager->EnterDialogState();
        return;
    }
}

/** pongShell::OnAfterUpdate @ 0x822BD228 | size: 0x2D8 */
void pongShell::OnAfterUpdate() {
    CheckControllers();

    const bool isPaused = m_bSkipRender || g_pScreenCaptureMgr->m_captures[0].m_bActive;
    if (!m_bClear6 && isPaused) {
        g_pVibMgr->StopAll();
    }
    m_bClear6 = isPaused;
    g_pVibMgr->Update();

    ControllerRecords_Update(g_pInputDataMgr);
    g_pSwfInput->Update();
    static_cast<rage::audControlMgr*>(g_pAudioManager)->Update();
    g_pScreenTransitions->Update();

    pongScreenCaptureMgr* const captures = g_pScreenCaptureMgr;
    if (g_pShell->m_nPendingUpdates > 0) {
        captures->m_captures[0].m_bWanted = true;
    } else if (!g_pShell->m_bSkipRender) {
        captures->m_captures[0].m_bWanted = false;
    }
    captures->m_captures[1].m_bWanted = captures->m_onlinePauseCount > 0;
    for (pongScreenCapture& capture : captures->m_captures) {
        capture.Update();
    }
}

/** pongShell::onIsStateChangeOK @ 0x822BD948 | size: 0x2F0 */
bool pongShell::onIsStateChangeOK(int state) {
    switch (m_currentState) {
    case GAME_STATE_BOOT:
        return state == GAME_STATE_FRONTEND;
    case GAME_STATE_ATTRACT:
        return state == GAME_STATE_FRONTEND || state == GAME_STATE_LOADING || state == GAME_STATE_DIALOG;
    case GAME_STATE_FRONTEND:
        return state == GAME_STATE_ATTRACT || state == GAME_STATE_CHAR_VIEW || state == GAME_STATE_LOADING ||
               state == GAME_STATE_CREDITS || state == GAME_STATE_DIALOG;
    case GAME_STATE_CHAR_VIEW:
    case GAME_STATE_CREDITS:
        return state == GAME_STATE_FRONTEND || state == GAME_STATE_DIALOG;
    case GAME_STATE_LOADING:
    case GAME_STATE_PAUSE:
    case GAME_STATE_TRAINING_UI:
        return state == GAME_STATE_GAME || state == GAME_STATE_DIALOG;
    case GAME_STATE_GAME:
        return state == GAME_STATE_FRONTEND || state == GAME_STATE_LOADING ||
               (state >= GAME_STATE_PAUSE && state <= GAME_STATE_TRAINING_UI);
    case GAME_STATE_DIALOG:
        return (state >= GAME_STATE_ATTRACT && state <= GAME_STATE_CREDITS) || state == GAME_STATE_TRAINING_UI;
    default:
        nop_8240E6D0("pongShell::onIsStateChangeOK() - unhandled current state '%s' (%d)",
                     GetStateName(m_currentState), m_currentState);
        return false;
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Drawing
// ─────────────────────────────────────────────────────────────────────────────

/** pongShell::onBeginRender @ 0x822BD500 | size: 0x98 — the frozen picture of a pause is drawn with the texts. */
void pongShell::onBeginRender() {
    GetDrawBuckets()->Clear(false);
    for (pongScreenCapture& capture : g_pScreenCaptureMgr->m_captures) {
        if (!capture.m_bVisible) {
            continue;
        }
        if (pongDrawBucketManager* const buckets = GetDrawBuckets()) {
            pongDrawBucket_AddEntry(buckets, &capture, buckets->m_uiBucketMask);
        } else {
            capture.Draw(0);
        }
    }
}

namespace {

/** A thread that computes something of a player. What it is has not been established. */
struct PlayerTask {
    uint8_t m_unk00[0x58];
    void* m_hDone;              // +0x58
    bool m_isRunning;           // +0x60
};

/** The object at +0x14 of the player's model. */
struct TaskOwner {
    uint8_t m_unk00[0xD8];
    PlayerTask* m_pTasks[2];    // +0xD8
};

}  // namespace

/** pongShell::onEndRender @ 0x822BD598 | size: 0x128 */
void pongShell::onEndRender() {
    pongDrawBucketManager* const buckets = GetDrawBuckets();
    if (buckets->m_bEnabled) {
        for (int i = 0; i < buckets->m_buckets.GetCount(); ++i) {
            buckets->m_buckets[i]->Sort();
        }
    }

    const uint64_t start = ReadTimeBase();
    for (PlayerView* const player : static_cast<plrPlayerMgr*>(g_pPlayerMgr)->m_pPlayers) {
        if (player == nullptr || player->m_pUnk1C4 == nullptr) {
            continue;
        }
        // PlayerView calls this a Drawable, which knows only its shaders.
        TaskOwner* const owner = reinterpret_cast<TaskOwner*>(player->m_pUnk1C4->m_pModel->m_pDrawable);
        for (PlayerTask* const task : owner->m_pTasks) {
            if (task != nullptr && task->m_isRunning) {
                sysThread_WaitTimeout(task->m_hDone, static_cast<uint32_t>(-1));
                task->m_isRunning = false;
            }
        }
    }
    m_fLastSceneTime = static_cast<float>(ReadTimeBase() - start) * TIME_BASE_MILLISECONDS;
}

/** pongShell::onDraw @ 0x822BD6C0 | size: 0xF0 */
void pongShell::onDraw() {
    GetGraphicsManager()->SetPixelRegisters(-1);
    static_cast<pongCameraMgr*>(g_pCameraMgr)->UseFrameViewport();
    GetDrawBuckets()->Draw();
    pongPostEffects* const effects = static_cast<pongPostEffects*>(g_renderContext);
    if (effects->m_bKeepsFrame[g_phFrameCounter]) {
        grcDevice_CopySurfaces(effects->m_pKeptFrame, nullptr);
        effects->m_bKeepsFrame[g_phFrameCounter] = false;
    }
    g_pScreenTransitions->Draw();
    GetContextManager()->DrawOverlays();
}

/** pongShell::onAfterDraw @ 0x822BD7B0 | size: 0xF8 */
void pongShell::onAfterDraw() {
    GetGraphicsManager()->SetPixelRegisters(0);

    const cameraViewport& source = static_cast<pongCameraMgr*>(g_pCameraMgr)->m_pFrameViewports[g_phFrameCounter];
    m_pViewport->SetPerspective(source.m_fieldOfView, source.GetAspectRatio(), source.m_nearClip, source.m_farClip);
    m_pViewport->SetCameraMatrix(&source.m_camera);
    g_pHudOverlay = m_pViewport;
    if (m_pViewport != nullptr) {
        m_pViewport->UpdateScreenMatrix();
        game_2E80(m_pViewport);
        grcDevice_SetViewport(m_pViewport->m_window);
    }
}

/**
 * pongShell::NextFrame @ 0x822C08D8 | size: 0x240 (was rage_render_default)
 *
 * The original also counts at 0x826065E0, 0x826066E8 and 0x826066EC, which nothing reads.
 */
void pongShell::NextFrame() {
    const pongShell& shell = *g_pShell;
    uint32_t effects = 0;
    if (shell.m_bClearColor) {
        effects |= pongDrawBucketManager::kPostEffect2;
    }
    if (shell.m_bClearDepth) {
        effects |= pongDrawBucketManager::kPostEffect4;
    }
    if (shell.m_bClearStencil) {
        effects |= pongDrawBucketManager::kPostEffect1;
    }
    GetDrawBuckets()->m_postEffects[g_phFrameIndex] = effects;

    g_phFrameIndex = (g_phFrameIndex + 1) % 2;
    g_phFrameCounter = (g_phFrameCounter + 1) % 2;
    g_grmMemExportFrame = g_grmWriteFrame;
    g_grmWriteFrame = (g_grmWriteFrame + 1) % static_cast<uint32_t>(g_grmMemExportFrameCount);

    if (shell.m_bClearColor) {
        static_cast<plrPlayerMgr*>(g_pPlayerMgr)->UpdateLoading();
    }
    if (shell.m_bClearColor || shell.m_bClearStencil) {
        g_pMovieMgr->Update();
    }
    g_pScreenTransitions->ApplyNext();

    g_pMotionBlur->m_bActive = shell.m_bClearStencil;
    g_pMotionBlur->m_bDrawsBall = false;
    if (shell.m_bClearStencil) {
        void* const ball = reinterpret_cast<void*>(static_cast<uintptr_t>(g_activeBallNodePtr));
        using IsVisibleFunction = bool (*)(void*);
        g_pMotionBlur->m_bDrawsBall = reinterpret_cast<IsVisibleFunction>((*static_cast<void***>(ball))[34])(ball);
    }

    if (pongnet::PongNet* const net = pongnet::PongNet::Get(); net != nullptr && g_pGameData->IsOnlineMatch()) {
        pongnet::NetPeerTiming& timing = net->m_pMainClock->m_peer;
        if (timing.m_isEnabled) {
            timing.DropFrame();
        }
    }
}
