/**
 * pong_loading.cpp — the screens between the menus and a match
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "game/ball/pong_paddle.hpp"
#include "game/creature/pong_creature.hpp"
#include "game/player/pong_player.hpp"
#include "game/pong_drawable.hpp"
#include "pong_loading.hpp"

#include "game/match/pong_message_ids.hpp"
#include "game/network/pong_live_manager.hpp"
#include "game/data/gd_net_data.hpp"
#include "game/audio/pong_audio_manager.hpp"
#include "game/cutscene/pong_cutscene.hpp"
#include "game/cutscene/cutscene_manager.hpp"
#include "game/data/gd_game_data.hpp"
#include "game/data/player_slots.hpp"
#include "game/level/lvl_level_mgr.hpp"
#include "game/network/pong_net.hpp"
#include "game/network/pong_network.hpp"
#include "game/pong_shadow_map.hpp"
#include "graphics/fx_ambient_mgr.hpp"
#include "graphics/fx_light_shaft.hpp"
#include "graphics/pong_light_glow.hpp"
#include "pong_overlays.hpp"
#include "pong_states_internal.hpp"
#include "rage/grmodel/grm_shader_group.hpp"
#include "rage/sys_param.hpp"
#include "render_thread.hpp"
#include "ui/hud_loading.hpp"
#include "ui/movies.hpp"
#include "ui/portraits.hpp"
#include "xam/xapi.h"

struct gmBallNode;
extern void* g_pAudioManager;                   // @ 0x82606410
extern void* g_pPlayerMgr;                      // @ 0x82606430
extern void* g_pDrawBucketManager;              // @ 0x826064F4
extern gmBallNode* g_activeBallNodePtr;         // @ 0x82606570
extern pongCutSceneManager* g_pCutSceneManager; // @ 0x8271A824

static sysParam s_noLoadingAudio("noloadingaudio");     // @ 0x825D07E0


namespace {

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
        pongDrawable* m_pDrawable;  // +0x60
    };

    uint8_t m_unk00[0x7C];
    Model* m_pModel;                // +0x7C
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

void BindTextures(const pongDrawable* drawable) {
    drawable->m_pShaders->BindNamedTextures();
}

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// pongLoadingContext
// ─────────────────────────────────────────────────────────────────────────────

/** pongLoadingContext::OnActivate @ 0x823078A8 | size: 0x38 */
bool pongLoadingContext::OnActivate() {
    m_pHud->OnContextActivated();
    return true;
}

/** pongLoadingContext::OnDeactivate @ 0x82309E00. The same function as pongDialogContext's. */
bool pongLoadingContext::OnDeactivate() {
    m_pHud = nullptr;
    return true;
}

/** pongLoadingContext::LoadMovie @ 0x823078E0 | size: 0xA0 */
void pongLoadingContext::LoadMovie(const char* name) {
    rage_DebugLog("Loading loading screen...");
    m_pHud = CreateScreen<hudLoadingScreen>(name);
    rage_DebugLog("Loading screen loaded");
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
    gameData->m_bFarSideAtStart[0] = true;
    gameData->m_bFarSideAtStart[1] = false;
    for (int i = 0; i < gdGameData::kMaxPlayers; ++i) {
        gameData->m_bFarSide[i] = gameData->m_bFarSideAtStart[i];
    }
    StopRenderThreadForLoading();
    g_pMovieMgr->Play(MOVIE_NONE, false, false, 0.0f);
    g_pMovieMgr->SwitchMovie();
    if (HasRenderThread()) {
        GetDrawBuckets()->m_bWaitForThread = true;
        StartRenderThread(RunLoadingScreen, m_pHud);
    }

    if (g_pGameData->IsOnlineMatch()) {
        pongnet::PongNet* const net = pongnet::PongNet::Get();
        net->m_isSpectatorLoading = true;
        net->m_loadingState = pongnet::PongNet::kLoadingStarted;
        if (g_pLiveManager != nullptr) {
            g_pLiveManager->SetMemberPolicies();
        }
        net->m_loadingThread.Start();
    }

    const int playerCount = g_pGameData->m_playerCount;
    for (int i = 0; i < playerCount; ++i) {
        GetPlayerManager()->AvoidSameVariation(i);
    }
    g_pPortraits->LoadForMatch();
    sysIpcSetEvent(m_pHud->m_hPortraitsLoaded);
    static_cast<pongAudioManager*>(g_pAudioManager)->PrepareMatch();
    if (!s_noLoadingAudio.IsSet()) {
        sysIpcSetEvent(m_pHud->m_hUpdateAudio);
    }
}

void pongLoadingContext::PrepareLevel() {
    GetAmbientManager()->LoadLevel();
    for (int i = 0; i < g_pCutSceneManager->m_scenes.m_count; ++i) {
        pongCSAction* const scene = g_pCutSceneManager->m_scenes[i];
        scene->SelectAnimations();
    }
    g_pNetDataMgr->SelectNet();
    static_cast<fxLightShaftMgr*>(g_pLightShaftMgr)->SetLevel(g_pGameData->m_level);
    g_pLightGlowMgr->SetLevel(g_pGameData->m_level);
    g_shadowBones[0][0] = -1;
    g_shadowBones[1][0] = -1;
    GetPlayerManager()->SetUpPlayers();
    GetAmbientManager()->PrepareMatch();
}

/** pongLoadingContext::EndLoading @ 0x82307D30 | size: 0x218 */
void pongLoadingContext::EndLoading() {
    PrepareLevel();

    if (g_pGameData->IsOnlineMatch()) {
        pongnet::PongNet* const net = pongnet::PongNet::Get();
        net->m_loadingThread.Stop();
        net->m_isSpectatorLoading = false;
        if (g_pLiveManager != nullptr) {
            g_pLiveManager->SetMemberPolicies();
        }
        pongnet::PongNet::Get()->WaitForLoading();
    }
    SendContextMessage(msgGame::kLoadingStateDone, kMessageTargetsUi, 0, 0);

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
            rage_DebugLog("loading Player[%d] from game data: Character[%d], Variation[%d]", i, character, variation);
            GetPlayerManager()->RequestPlayerLoad(i, character, variation, 0, true);
        }
    }
    GetPlayerManager()->StartReplay();
}

/** pongLoadingContext::LoadLevel @ 0x82308008 | size: 0xC8 */
void pongLoadingContext::LoadLevel() {
    static_cast<lvlLevelMgr*>(g_pLevelMgr)->LoadLevel(g_pGameData->m_level);
    for (const pongPlayer* const player : static_cast<PlayerManagerView*>(g_pPlayerMgr)->m_pPlayers) {
        if (player != nullptr) {
            const pongCreatureType* const type = player->m_creature->m_type;
            BindTextures(type != nullptr ? type->m_drawable : nullptr);
            BindTextures(player->m_pPaddle->m_pDrawable);
        }
    }
    BindTextures(reinterpret_cast<BallView*>(g_activeBallNodePtr)->m_pModel->m_pDrawable);
}

// ─────────────────────────────────────────────────────────────────────────────
// pongTrainingLoadingContext
// ─────────────────────────────────────────────────────────────────────────────

/** pongTrainingLoadingContext::LoadMovie @ 0x82308350 | size: 0xA8 */
void pongTrainingLoadingContext::LoadMovie(const char* name) {
    rage_DebugLog("Loading training mode loading screen...");
    m_pHud = CreateScreen<hudTrainingLoadScreen>(name);
    rage_DebugLog("Loaded trainging mode loading screen");
}

/** pongTrainingLoadingContext::BeginLoading @ 0x823080D0 | size: 0x118 */
void pongTrainingLoadingContext::BeginLoading() {
    StopRenderThreadForLoading();
    if (HasRenderThread()) {
        StartRenderThread(RunLoadingScreen, m_pHud);
    }

    const int playerCount = g_pGameData->m_playerCount;
    for (int i = 0; i < playerCount; ++i) {
        GetPlayerManager()->AvoidSameVariation(i);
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
    SendContextMessage(msgGame::kLoadingStateDone, kMessageTargetsUi, 0, 0);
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
void pongLoadingState::onCreate(void* argument) {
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
        SendContextMessage(msgGame::kEnterLoadingState, kMessageTargetsUi, 0, 0);
        context->StartScreen();
        GetContextManager()->RequestPush(context);
        break;
    case GAME_STATE_GAME:
        SendContextMessage(msgGame::kEnterLoadingState, kMessageTargetsUi, 0, 0);
        context->StartScreen();
        GetContextManager()->Push(context);
        break;
    case GAME_STATE_DIALOG:
        break;
    default:
        rage_DebugLog("entered loading state from invalid state %s (%d)",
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
        SendContextMessage(msgGame::kExitLoadingState, kMessageTargetsUi, 0, 0);
        GetContextManager()->Pop();
        break;
    case GAME_STATE_DIALOG:
        context->OnDialogOpened();
        break;
    default:
        rage_DebugLog("exiting loading state to invalid state %s (%d)",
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
    if (g_pShell->m_currentState != GAME_STATE_LOADING) {
        return;
    }
    fsmMachine_SetNextState(m_pMachine, GAME_STATE_GAME);
    if (!g_pScreenTransitions->IsRunning()) {
        g_pScreenTransitions->Start(pongScrnTransitionMgr::TRANSITION_FREEZE_AND_CROSS_FADE, true);
    }
}
