/**
 * pong_loading.cpp — the screens between the menus and a match
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "pong_loading.hpp"

#include "game/audio/pong_audio_manager.hpp"
#include "game/cutscene/pong_cutscene.hpp"
#include "game/cutscene/cutscene_manager.hpp"
#include "game/data/gd_game_data.hpp"
#include "game/data/player_slots.hpp"
#include "pong_overlays.hpp"
#include "pong_states_internal.hpp"
#include "rage/grmodel/grm_shader_group.hpp"
#include "rage/sys_param.hpp"
#include "render_thread.hpp"
#include "ui/hud_loading.hpp"
#include "ui/movies.hpp"
#include "ui/portraits.hpp"

extern void* g_pAudioManager;                   // @ 0x82606410
extern void* g_pLiveManager;                    // @ 0x8271A7B0
extern void* g_pPongNet;                        // @ 0x8271A328
extern void* g_pPlayerMgr;                      // @ 0x82606430
extern void* g_pDrawBucketManager;              // @ 0x826064F4
extern void* g_pLevelMgr;                       // @ 0x82606564
extern uint32_t g_activeBallNodePtr;            // @ 0x82606570
extern void* g_pLightShaftMgr;                  // @ 0x82606684
extern void* lbl_82606688;                      // @ 0x82606688  fxAmbientMgr
extern void* g_pAmbientMgr;                     // @ 0x8260668C
extern void* lbl_8271A7D4;                      // @ 0x8271A7D4  the net data of the tables, "tune/tables/net.xml"
extern pongCutSceneManager* g_pCutSceneManager; // @ 0x8271A824
extern int32_t lbl_825C9198[];                  // @ 0x825C9198  bones of the shadow of the first player
extern int32_t lbl_825C9260[];                  // @ 0x825C9260  the same for the second player

static sysParam s_noLoadingAudio("noloadingaudio");     // @ 0x825D07E0

extern "C" {
void sysIpcSetEvent(void* event) __asm__("_sysIpcSetEvent");                                // @ 0x82566C40
}

void SetMemberPolicies(void* liveManager);      // @ 0x823B2FD8  of the network session
void WaitForOtherMachine(void* net) __asm__("_pg_1888_g");      // @ 0x82391888  until it has loaded, too

/** Gives the second of two equal players another costume. @ 0x82189DD8 */
extern void plrPlayerMgr_9DD8_p33(void* playerManager, int slot);
/** Loads a character. @ 0x8218A698 */
extern void pongPlayer_A698(void* playerManager, int slot, int character, int variation, int stream, bool unk1);
extern void pongPlayer_9EC8_g(void* playerManager);             // @ 0x82189EC8  connects the players with their input
extern void pongPlayer_AF40(void* playerManager);     // @ 0x8218AF40
bool IsCharacterLoaded(const PlayerManagerView* manager, int slot, int character, int costume, int stream);     // @ 0x821882F0
extern void pg_0800_g(void* levelManager, int level, bool unk1);    // @ 0x82240800  loads a level and waits for it
extern void ke_E630(void* ambientManager);      // @ 0x8237E630  loads the bystanders
extern void pg_EAF8_g(void* ambientManager);    // @ 0x8237EAF8
extern void game_0410(void* netDataManager);    // @ 0x821F0410  finds the net data of the level's table
extern void phBoundCapsule_A1F8_p46(void* lightShaftManager, int level);    // @ 0x8237A1F8  collects the light shafts of a level
extern void fxAmbientMgr_D450_p46(void* ambientEffects, int level);         // @ 0x8237D450

namespace {

enum {
    MESSAGE_LOADING_ENTERED = 0x809,
    MESSAGE_LOADING_LEFT = 0x80A,
    MESSAGE_LOADING_DONE = 0x818,
};
const int kWaitForever = -1;
const uint32_t kNoShadowBone = ~0u;

/** The parts of the game's objects used here. */
struct DrawBucketManagerView {
    uint8_t m_unk00[0x68];
    bool m_bWaitForThread;          // +0x68
};

/** The ball, see gmBallNode. */
struct BallView {
    struct Model {
        uint8_t m_unk00[0x60];
        PlayerView::Drawable* m_pDrawable;  // +0x60
    };

    uint8_t m_unk00[0x7C];
    Model* m_pModel;                // +0x7C
};

struct NetLoadingView {
    enum { STATE_LOADING = 1 };

    uint8_t m_unk00[0x2C];
    bool m_bThreadActive;           // +0x2C  the thread that keeps the connection alive while the game loads
    uint8_t m_unk2D[0x0B];
    void* m_hThreadLock;            // +0x38  semaphore
    void* m_hThreadStart;           // +0x3C  semaphore
    int32_t m_loadingState;         // +0x40
    uint8_t m_unk44[8];
    bool m_bLoading;                // +0x4C

    void StartThread() {
        if (m_bThreadActive) {
            rage_debugLog("attempting to start thread when it is already running");
            return;
        }
        sysThread_WaitTimeout(m_hThreadLock, kWaitForever);
        m_bThreadActive = true;
        sysIpcReleaseSema(m_hThreadLock, 1, nullptr);
        sysIpcReleaseSema(m_hThreadStart, 1, nullptr);
    }
    void StopThread() {
        if (!m_bThreadActive) {
            rage_debugLog("attempting to stop thread when it is already stopped");
            return;
        }
        sysThread_WaitTimeout(m_hThreadStart, kWaitForever);
        sysThread_WaitTimeout(m_hThreadLock, kWaitForever);
        m_bThreadActive = false;
        sysIpcReleaseSema(m_hThreadLock, 1, nullptr);
    }
};

DrawBucketManagerView* GetDrawBuckets() {
    return static_cast<DrawBucketManagerView*>(g_pDrawBucketManager);
}

/** @ 0x823089E8 */
void RunLoadingScreen(void* screen) {
    static_cast<hudLoadingScreen*>(screen)->RunFrame();
}

template <class Screen>
Screen* CreateScreen(const char* movie) {
    Screen* const screen = new Screen;
    screen->LoadMovie(movie);
    return screen;
}

void BindTextures(const PlayerView::Drawable* drawable) {
    drawable->m_pShaderGroup->BindNamedTextures();
}

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// pongLoadingContext
// ─────────────────────────────────────────────────────────────────────────────

/** pongLoadingContext::OnActivate @ 0x823078A8 | size: 0x38 */
bool pongLoadingContext::OnActivate() {
    m_pHud->vfn_8();
    return true;
}

/** pongLoadingContext::LoadMovie @ 0x823078E0 | size: 0xA0 */
void pongLoadingContext::LoadMovie(const char* name) {
    rage_debugLog("Loading loading screen...");
    m_pHud = CreateScreen<hudLoadingScreen>(name);
    rage_debugLog("Loading screen loaded");
}

/** pongLoadingContext::StartScreen @ 0x82307980 | size: 0x48 */
void pongLoadingContext::StartScreen() {
    m_pHud->OnEnter();
    m_bLoaded = false;
}

/** pongLoadingContext::OnScreenLeft @ 0x823079C8 | size: 0x10 */
void pongLoadingContext::OnScreenLeft() {
    m_pHud->PostReady(true);
}

/** pongLoadingContext::OnDialogOpened @ 0x823079D8 | size: 0x28 */
void pongLoadingContext::OnDialogOpened() {
    if (m_pHud != nullptr) {
        m_pHud->CloseTips();
    }
}

/** pongLoadingContext::SetInputEnabled @ 0x82307A00 | size: 0x18 */
void pongLoadingContext::SetInputEnabled(bool isEnabled) {
    if (m_pHud != nullptr) {
        m_pHud->m_bReportButtons = isEnabled;
    }
}

/** pongLoadingContext::OnUpdate @ 0x82307A18 | size: 0xE8 */
void pongLoadingContext::OnUpdate() {
    if (!m_bLoaded) {
        BeginLoading();
        LoadPlayers();
        LoadLevel();
        EndLoading();
        return;
    }
    if (HasRenderThread()) {
        m_pHud->Update();
        if (!m_pHud->IsFinished()) {
            return;
        }
    }
    m_pState->StartGame();
}

/** pongLoadingContext::OnDraw @ 0x82307B00 | size: 0x28 */
void pongLoadingContext::OnDraw() {
    if (m_bLoaded) {
        m_pHud->Draw();
    }
}

void pongLoadingContext::StopRenderThreadForLoading() {
    m_bWasRenderThreadRunning = false;
    if (IsRenderThreadRunning()) {
        StopRenderThread();
        m_bWasRenderThreadRunning = true;
    }
}

/** pongLoadingContext::BeginLoading @ 0x82307B28 | size: 0x208 */
void pongLoadingContext::BeginLoading() {
    gdGameData* const gameData = g_pGameData;
    gameData->m_unk42[0] = true;
    gameData->m_unk42[1] = false;
    for (int i = 0; i < gdGameData::kMaxPlayers; ++i) {
        gameData->m_unk40[i] = gameData->m_unk42[i];
    }
    StopRenderThreadForLoading();
    g_pMovieMgr->Play(MOVIE_NONE, false, false, 0.0f);
    g_pMovieMgr->SwitchMovie();
    if (HasRenderThread()) {
        GetDrawBuckets()->m_bWaitForThread = true;
        StartRenderThread(RunLoadingScreen, m_pHud);
    }

    if (g_pGameData->IsOnlineMatch()) {
        NetLoadingView* const net = static_cast<NetLoadingView*>(g_pPongNet);
        net->m_bLoading = true;
        net->m_loadingState = NetLoadingView::STATE_LOADING;
        if (g_pLiveManager != nullptr) {
            SetMemberPolicies(g_pLiveManager);
        }
        net->StartThread();
    }

    const int playerCount = g_pGameData->m_playerCount;
    for (int i = 0; i < playerCount; ++i) {
        plrPlayerMgr_9DD8_p33(g_pPlayerMgr, i);
    }
    g_pPortraits->LoadForMatch();
    sysIpcSetEvent(m_pHud->m_hPortraitsLoaded);
    static_cast<pongAudioManager*>(g_pAudioManager)->PrepareMatch();
    if (!s_noLoadingAudio.IsSet()) {
        sysIpcSetEvent(m_pHud->m_hUpdateAudio);
    }
}

void pongLoadingContext::PrepareLevel() {
    ke_E630(g_pAmbientMgr);
    for (int i = 0; i < static_cast<int16_t>(g_pCutSceneManager->m_sceneCount); ++i) {
        pongCSAction* const scene = g_pCutSceneManager->m_ppScenes[i];
        scene->SelectAnimations();
    }
    game_0410(lbl_8271A7D4);
    phBoundCapsule_A1F8_p46(g_pLightShaftMgr, g_pGameData->m_level);
    fxAmbientMgr_D450_p46(lbl_82606688, g_pGameData->m_level);
    lbl_825C9198[0] = -1;
    lbl_825C9260[0] = -1;
    pongPlayer_AF40(g_pPlayerMgr);
    pg_EAF8_g(g_pAmbientMgr);
}

/** pongLoadingContext::EndLoading @ 0x82307D30 | size: 0x218 */
void pongLoadingContext::EndLoading() {
    PrepareLevel();

    if (g_pGameData->IsOnlineMatch()) {
        NetLoadingView* const net = static_cast<NetLoadingView*>(g_pPongNet);
        net->StopThread();
        net->m_bLoading = false;
        if (g_pLiveManager != nullptr) {
            SetMemberPolicies(g_pLiveManager);
        }
        WaitForOtherMachine(g_pPongNet);
    }
    SendContextMessage(MESSAGE_LOADING_DONE, kMessageTargetsUi, 0, 0);

    if (IsRenderThreadRunning()) {
        StopRenderThread();
        g_pShell->m_bFramePresented = 1;
    }
    if (m_bWasRenderThreadRunning) {
        StartRenderThread();
    }
    GetDrawBuckets()->m_bWaitForThread = false;
    m_pHud->OnLoadComplete();
    m_bLoaded = true;
}

/** pongLoadingContext::LoadPlayers @ 0x82307F48 | size: 0xC0 */
void pongLoadingContext::LoadPlayers() {
    const int playerCount = g_pGameData->m_playerCount;
    for (int i = 0; i < playerCount; ++i) {
        const int variation = g_pGameData->m_players[i].m_variation;
        const int character = g_pGameData->m_players[i].m_character;
        if (!IsCharacterLoaded(static_cast<PlayerManagerView*>(g_pPlayerMgr), i, character, variation, 0)) {
            rage_debugLog("loading Player[%d] from game data: Character[%d], Variation[%d]", i, character, variation);
            pongPlayer_A698(g_pPlayerMgr, i, character, variation, 0, true);
        }
    }
    pongPlayer_9EC8_g(g_pPlayerMgr);
}

/** pongLoadingContext::LoadLevel @ 0x82308008 | size: 0xC8 */
void pongLoadingContext::LoadLevel() {
    pg_0800_g(g_pLevelMgr, g_pGameData->m_level, true);
    for (const PlayerView* const player : static_cast<PlayerManagerView*>(g_pPlayerMgr)->m_pPlayers) {
        if (player != nullptr) {
            const PlayerView::Unk1C4::Model* const model = player->m_pUnk1C4->m_pModel;
            BindTextures(model != nullptr ? model->m_pDrawable : nullptr);
            BindTextures(player->m_pUnk30->m_pDrawable);
        }
    }
    BindTextures(reinterpret_cast<BallView*>(static_cast<uintptr_t>(g_activeBallNodePtr))->m_pModel->m_pDrawable);
}

// ─────────────────────────────────────────────────────────────────────────────
// pongTrainingLoadingContext
// ─────────────────────────────────────────────────────────────────────────────

/** pongTrainingLoadingContext::LoadMovie @ 0x82308350 | size: 0xA8 */
void pongTrainingLoadingContext::LoadMovie(const char* name) {
    rage_debugLog("Loading training mode loading screen...");
    m_pHud = CreateScreen<hudTrainingLoadScreen>(name);
    rage_debugLog("Loaded trainging mode loading screen");
}

/** pongTrainingLoadingContext::BeginLoading @ 0x823080D0 | size: 0x118 */
void pongTrainingLoadingContext::BeginLoading() {
    StopRenderThreadForLoading();
    if (HasRenderThread()) {
        StartRenderThread(RunLoadingScreen, m_pHud);
    }

    const int playerCount = g_pGameData->m_playerCount;
    for (int i = 0; i < playerCount; ++i) {
        plrPlayerMgr_9DD8_p33(g_pPlayerMgr, i);
    }
    g_pPortraits->LoadForMatch();
    sysIpcSetEvent(m_pHud->m_hPortraitsLoaded);
    static_cast<pongAudioManager*>(g_pAudioManager)->PrepareMatch();
    if (!s_noLoadingAudio.IsSet()) {
        sysIpcSetEvent(m_pHud->m_hUpdateAudio);
    }
}

/** pongTrainingLoadingContext::EndLoading @ 0x823081E8 | size: 0x168 */
void pongTrainingLoadingContext::EndLoading() {
    PrepareLevel();
    m_pHud->PostReady(true);
    SendContextMessage(MESSAGE_LOADING_DONE, kMessageTargetsUi, 0, 0);
    if (IsRenderThreadRunning()) {
        StopRenderThread();
    }
    if (m_bWasRenderThreadRunning) {
        StartRenderThread();
    }
    m_pHud->OnLoadComplete();
    m_bLoaded = true;
}

// ─────────────────────────────────────────────────────────────────────────────
// pongLoadingState
// ─────────────────────────────────────────────────────────────────────────────

/** pongLoadingState::onCreate @ 0x82308440 | size: 0x58 */
void pongLoadingState::onCreate(int argument) {
    (void)argument;
    m_pContext->Activate();
    m_pTrainingContext->Activate();
}

/** pongLoadingState::onDestroy @ 0x823085A8 | size: 0xB8 */
void pongLoadingState::onDestroy() {
    DestroyContext(m_pContext);
    DestroyContext(m_pTrainingContext);
}

pongLoadingContext* pongLoadingState::GetContext() const {
    return g_pGameData->IsTraining() ? m_pTrainingContext : m_pContext;
}

/** pongLoadingState::onEnterState @ 0x82308660 | size: 0x178 */
void pongLoadingState::onEnterState(int previousState) {
    pongLoadingContext* const context = GetContext();
    context->SetInputEnabled(true);
    switch (previousState) {
    case GAME_STATE_INIT:
    case GAME_STATE_ATTRACT:
    case GAME_STATE_FRONTEND:
        SendContextMessage(MESSAGE_LOADING_ENTERED, kMessageTargetsUi, 0, 0);
        context->StartScreen();
        GetContextManager()->RequestPush(context);
        break;
    case GAME_STATE_GAME:
        SendContextMessage(MESSAGE_LOADING_ENTERED, kMessageTargetsUi, 0, 0);
        context->StartScreen();
        GetContextManager()->Push(context);
        break;
    case GAME_STATE_DIALOG:
        break;
    default:
        rage_debugLog("entered loading state from invalid state %s (%d)",
                      fsmMachine_GetStateName(m_pMachine, previousState), previousState);
        break;
    }
}

/** pongLoadingState::onExitState @ 0x823087D8 | size: 0x160 */
void pongLoadingState::onExitState(int nextState) {
    pongLoadingContext* const context = GetContext();
    context->SetInputEnabled(false);
    switch (nextState) {
    case GAME_STATE_END:
    case GAME_STATE_ATTRACT:
    case GAME_STATE_GAME:
        if (g_pControllerContext->IsOverlayVisible()) {
            g_pControllerContext->Hide();
        }
        context->OnScreenLeft();
        SendContextMessage(MESSAGE_LOADING_LEFT, kMessageTargetsUi, 0, 0);
        GetContextManager()->Pop();
        break;
    case GAME_STATE_DIALOG:
        context->OnDialogOpened();
        break;
    default:
        rage_debugLog("exiting loading state to invalid state %s (%d)",
                      fsmMachine_GetStateName(m_pMachine, nextState), nextState);
        break;
    }
}

/** pongLoadingState::GetName @ 0x82308938 | size: 0xC */
const char* pongLoadingState::GetName() const {
    return "pongLoadingState";
}

/** pongLoadingState::Init @ 0x82308498 | size: 0x110 */
void pongLoadingState::Init() {
    m_pContext = new pongLoadingContext(this);
    m_pContext->LoadMovie("LadderLoad");
    m_pTrainingContext = new pongTrainingLoadingContext(this);
    m_pTrainingContext->LoadMovie("trainingLoad");
}

/** pongLoadingState::StartGame @ 0x82308948 | size: 0xA0 */
void pongLoadingState::StartGame() {
    if (g_pShell->_unk00C != GAME_STATE_LOADING) {
        return;
    }
    fsmMachine_SetNextState(m_pMachine, GAME_STATE_GAME);
    if (!g_pScreenTransitions->IsRunning()) {
        g_pScreenTransitions->Start(pongScrnTransitionMgr::TRANSITION_FREEZE_AND_CROSS_FADE, true);
    }
}
