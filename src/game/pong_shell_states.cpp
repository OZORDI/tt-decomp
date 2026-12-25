/**
 * pong_shell_states.cpp — start and end of the game: its states and what they need
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * While the files are loaded, the render thread shows the legal texts, then the names of the companies.
 */

#include "pong_shell.hpp"

#include <cstring>

#include "audio/pong_audio_manager.hpp"
#include "audio/pong_control_group.hpp"
#include "audio/pong_music_player.hpp"
#include "ball/ball_spin.hpp"
#include "ball/ball_splash.hpp"
#include "cutscene/cutscene_manager.hpp"
#include "data/gd_char_data.hpp"
#include "data/gd_char_emotion.hpp"
#include "data/gd_game_data.hpp"
#include "data/gd_level_data.hpp"
#include "data/gd_options_data.hpp"
#include "data/gd_shot_data.hpp"
#include "data/player_slots.hpp"
#include "dialog/dialog_manager.hpp"
#include "drill/help_tips.hpp"
#include "game/char_view.hpp"
#include "game/gd_cutscene.hpp"
#include "game/gm_scene_graph.hpp"
#include "game/pong_frontend.hpp"
#include "graphics/fx_ambient_mgr.hpp"
#include "graphics/fx_ball_trail.hpp"
#include "graphics/fx_light_shaft.hpp"
#include "graphics/grc_device.hpp"
#include "graphics/grc_texture.hpp"
#include "graphics/pong_light_glow.hpp"
#include "level/lvl_level_mgr.hpp"
#include "match/pong_context.hpp"
#include "match/pong_game_context.hpp"
#include "match/pong_ladder.hpp"
#include "match/pong_loading.hpp"
#include "match/pong_overlays.hpp"
#include "match/pong_pause.hpp"
#include "match/pong_states.hpp"
#include "match/pong_training_ui.hpp"
#include "match/render_thread.hpp"
#include "misc/asset_versions.hpp"
#include "misc/pong_config.hpp"
#include "misc/pong_save_file.hpp"
#include "network/pong_net.hpp"
#include "network/pong_network_props.hpp"
#include "physics/frag_manager.hpp"
#include "physics/ph_material_mgr.hpp"
#include "player/plyr_intensity_mgr.hpp"
#include "pong_graphics_manager.hpp"
#include "pong_shadow_map.hpp"
#include "rage/at_singleton.hpp"
#include "rage/fiAssetManager.hpp"
#include "rage/network/rl_voice.hpp"
#include "rage/string_table.hpp"
#include "rage/swf_internal.hpp"
#include "rage/sys_param.hpp"
#include "save/mc_memcard.hpp"
#include "screen_capture.hpp"
#include "screen_transition.hpp"
#include "ui/console_banner.hpp"
#include "ui/flash_setup.hpp"
#include "ui/hud.hpp"
#include "ui/hud_boot_movie.hpp"
#include "ui/movies.hpp"
#include "ui/portraits.hpp"
#include "xam/input.h"
#include "xam/xapi.h"
#include "rage/misc/rage_cm_types.hpp"

extern void* g_pPlayerMgr;                          // @ 0x82606430  a plrPlayerMgr
extern void* g_pAudioManager;                       // @ 0x82606410  a pongAudioManager
extern void* g_pIntensityMgr;                       // @ 0x8271A308  a plyrIntensityMgr
extern void* g_pHudOverlay;                         // @ 0x825EBAA0  the current cameraViewport
extern void* g_pShotDataMgr;                        // @ 0x8271A314  a gdShotDataMgr
extern int32_t g_cutSceneShotSetIndex;              // @ 0x825C46C4
extern uint8_t g_canSkipCutScenes;                  // @ 0x825C2CDB
extern int32_t g_rallyCount;                        // @ 0x82606490
extern int32_t g_lastPointWinner;                   // @ 0x825C76B8
extern int32_t g_tieCount;                          // @ 0x82606494
extern pongCutSceneManager* g_pCutSceneManager;     // @ 0x8271A824
extern mcMemcardControl* g_pMemcardControl;         // @ 0x8271A7C0
extern sysParam PARAM_nomovies;                     // @ 0x825D07CC
extern sysParam g_noBootMovies;                     // @ 0x825CBCAC
extern void rage_DebugLog(const void* format, ...) __asm__("_rage_DebugLog");  // @ 0x8240E6D0 (was nop_8240E6D0), prints in a debug build
void grcViewport_SetShaderConstants(void* pViewport);  // @ 0x82152E80 (was game_2E80)  sends its matrices to the device

static sysParam s_noThreadedDrawOption("nomultithreaddraw");    // @ 0x825CBC84

static ConsoleBanner* g_pConsoleBanner = nullptr;   // @ 0x8271A830

/** A folder of the asset manager for a scope. The original expands it inline. */
class AssetFolder {
public:
    explicit AssetFolder(const char* path) { fiAssetManager_PushFolder(&g_assetManager, path); }
    ~AssetFolder() { --g_assetManager.m_folderDepth; }
};

template <class T> static void DeleteAndClear(T*& object) {
    delete object;
    object = nullptr;
}

// ─────────────────────────────────────────────────────────────────────────────
// pongBootState
// ─────────────────────────────────────────────────────────────────────────────

/** pongBootState::GetName @ 0x822C1210 | size: 0xC */
const char* pongBootState::GetName() const {
    return "pongBootState";
}

/** pongBootState::onEnterState @ 0x822C1220 | size: 0x64 */
void pongBootState::onEnterState(int previousState) {
    if (previousState != GAME_STATE_INIT) {
        rage_DebugLog("entered boot state from invalid state %s (%d)",
                      static_cast<pongnet::StateMachine*>(m_pMachine)->GetStateName(previousState), previousState);
        return;
    }
    LoadForTest();
}

/** pongBootState::LoadForTest @ 0x822C0EE8 | size: 0x328 */
void pongBootState::LoadForTest() {
    const auto isAskedFor = [](uint32_t option) { return (g_pGameData->m_loadOptions & option) != 0; };

    if (isAskedFor(gdGameData::LOAD_ALL_LEVELS)) {
        rage_DebugLog("----- Loading All Levels ------");
        lvlLevelMgr* const levels = g_pLevelMgr;
        const int32_t count = g_pLevelDataManager->m_levelCount;
        for (int32_t i = 0; i < count; ++i) {
            if (i != 0) {
                rage_DebugLog("");
            }
            levels->LoadLevel(i);
        }
        rage_DebugLog("----- Level Load Complete -----");
    }

    plrPlayerMgr* const players = static_cast<plrPlayerMgr*>(g_pPlayerMgr);
    if (isAskedFor(gdGameData::LOAD_ALL_CHARACTERS)) {
        rage_DebugLog("\n----- Loading All Characters -----");
        players->LoadAllCharacters();
        players->LoadAllLowResCharacters();
        rage_DebugLog("----- Character Load Complete -----\n");
    } else {
        if (isAskedFor(gdGameData::LOAD_ALL_CHARACTERS_HIGH_RES)) {
            players->LoadAllCharacters();
        }
        if (isAskedFor(gdGameData::LOAD_ALL_CHARACTERS_LOW_RES)) {
            players->LoadAllLowResCharacters();
        }
    }

    fxAmbientMgr* const ambients = static_cast<fxAmbientMgr*>(g_pAmbientMgr);
    if (isAskedFor(gdGameData::LOAD_ALL_AMBIENCES)) {
        ambients->LoadAllAmbients();
        for (int32_t i = 0; i < g_pLevelDataManager->m_levelCount; ++i) {
            if (const gdLevelData* const level = g_pLevelDataManager->GetLevel(i)) {
                ambients->LoadCrowd(*level);
            }
        }
    }
    if (isAskedFor(gdGameData::LOAD_ALL_LEVEL_AMBIENCES)) {
        ambients->LoadAllAmbients();
    }
    if (isAskedFor(gdGameData::LOAD_ALL_PADDLES)) {
        for (int32_t i = 0; i < g_pCharDataMgr->m_count; ++i) {
            g_pPlrPropMgr->LoadPaddle(0, i);
        }
    }
    if (isAskedFor(gdGameData::LOAD_ALL_PORTRAITS)) {
        g_pPortraits->LoadAll();
    }
    static_cast<pongnet::StateMachine*>(m_pMachine)->SetNextState(GAME_STATE_FRONTEND);
}

// ─────────────────────────────────────────────────────────────────────────────
// Start
// ─────────────────────────────────────────────────────────────────────────────

/** pongShell::CreateGraphics @ 0x822BDC80 | size: 0x3C0 (was rage_DC80) */
void pongShell::CreateGraphics() {
    SetUpFlash();
    pongScrnTransitionMgr::Create();
    g_pScreenTransitions->Init();
    if (!s_noThreadedDrawOption.IsSet()) {
        m_pRenderThread = new pongRenderThread(0x50000);
    }
    rage_DebugLog("using asset path: \"%s\"", g_assetManager.m_roots[0]);
    LoadAssetVersions();

    m_pViewport = new cameraViewport;
    m_pViewport->SetPerspective(45.0f, GetDisplayAspectRatio(), 0.5f, 50.0f);
    m_pViewport->SetWorldMatrix(g_identityMatrix, g_identityMatrix);
    g_pHudOverlay = m_pViewport;
    m_pViewport->UpdateScreenMatrix();
    grcViewport_SetShaderConstants(m_pViewport);
    grcDevice_SetViewport(m_pViewport->m_window);

    g_pGameData->LoadLevels();
    fxLightShaftMgr* const lightShafts = new fxLightShaftMgr;
    g_pLightShaftMgr = lightShafts;
    lightShafts->LoadTunes();
    pongLightGlowMgr::Create();
    g_pLightGlowMgr->LoadGlows();

    pongShadowMap* const shadows = new pongShadowMap;
    g_pShadowMap = shadows;
    const int32_t levelCount = g_pLevelDataManager->m_levelCount;
    if (shadows->m_pLevels == nullptr) {
        shadows->m_pLevels = new pongShadowLevel[static_cast<size_t>(levelCount)];
    }
    for (int32_t i = 0; i < levelCount; ++i) {
        shadows->LoadLevel(i);
    }
    g_phShadowState = new pongGraphicsManager;

    AssetFolder folder("$/strtbl");
    int32_t language = g_pOptionsData->m_values.m_language;
    if (language < 0 || language >= rage::kLanguageCount) {
        language = gdOptionsValues::LANGUAGE_ENGLISH;
    }
    if (!g_stringTable.IsLoaded()) {
        g_stringTable.Load("global", language);
    }
}

/** Stores a state of the game. pongStateBase has the slots of fsmState, but is declared as a class of its own.
 *  TODO: derive it from pongnet::State. */
static pongnet::State* AsState(pongStateBase* state) {
    return reinterpret_cast<pongnet::State*>(state);
}

/** CreateMemcardControl @ 0x822BF6C8 | size: 0xD8 */
static void CreateMemcardControl() {
    g_pMemcardControl = new atSingleton<mcMemcardControl>;
}

/** pongShell::CreateFirstStates @ 0x822BC1B8 | size: 0xCC */
void pongShell::CreateFirstStates() {
    m_pStates[GAME_STATE_INIT] = AsState(new shInit);
    m_pStates[GAME_STATE_END] = AsState(new shEnd);
}

/** pongShell::CreateStatesAndData @ 0x822BE268 | size: 0x838 (was xe_E268) */
void pongShell::CreateStatesAndData(const shShellParams& params) {
    m_stateCount = GAME_STATE_COUNT;
    m_pStates = new pongnet::State*[GAME_STATE_COUNT];
    CreateFirstStates();
    m_pStates[GAME_STATE_BOOT] = AsState(new pongBootState);
    m_pStates[GAME_STATE_LOGOS] = AsState(new pongLogosState);
    m_pStates[GAME_STATE_LEGALS] = AsState(new pongLegalsState);
    m_pStates[GAME_STATE_ATTRACT] = AsState(new pongAttractState);
    m_pStates[GAME_STATE_FRONTEND] = AsState(new pongFrontendState);
    m_pStates[GAME_STATE_CHAR_VIEW] = AsState(new pongCharViewState);
    m_pStates[GAME_STATE_LOADING] = AsState(new pongLoadingState);
    m_pStates[GAME_STATE_GAME] = AsState(new pongGameState);
    m_pStates[GAME_STATE_PAUSE] = AsState(new pongPauseState);
    m_pStates[GAME_STATE_CREDITS] = AsState(new pongCreditsState);
    m_pStates[GAME_STATE_DIALOG] = AsState(new pongDialogState);
    m_pStates[GAME_STATE_TRAINING_UI] = AsState(new pongTrainingUIState);

    g_pGameData->Load();
    pongScreenCaptureMgr::Create();
    pongConfig::Create();
    g_pConfig->Init();
    {
        AssetFolder folder("$/tune/materials");
        g_pMaterialMgr->Load(0);
    }

    plyrIntensityMgr::Create();
    RegisterMessageSink(static_cast<plyrIntensityMgr*>(g_pIntensityMgr), 0x107);
    static_cast<plyrIntensityMgr*>(g_pIntensityMgr)->LoadTuning();
    static_cast<plyrIntensityMgr*>(g_pIntensityMgr)->Reset();

    g_cutSceneShotSetIndex = static_cast<gdShotDataMgr*>(g_pShotDataMgr)->FindShotSet("CutScene");
    CreateCutSceneAnimations(0x35);
    g_canSkipCutScenes = 1;
    ResetLastCharacterAnimation();
    g_pCutScenePlayer = new pongCutScenePlayer;
    RegisterMessageSink(g_pCutScenePlayer, 0x824);
    g_pCutSceneManager = new atSingleton<pongCutSceneManager>;
    g_pCutSceneManager->Unload();
    RegisterMessageSink(g_pCutSceneManager, 0x20);
    g_pCutSceneManager->Load();

    pongAudioManager* const audio = new pongAudioManager(true);
    g_pAudioManager = audio;
    audio->Init(reinterpret_cast<rage::audHeap*>(params.m_heap));
    g_pMovieMgr = new pongMovieMgr;
    g_pMovieMgr->Load();
    CreateMemcardControl();
    g_pMemcardControl->Start(nullptr);
    g_pSaveFile = new atSingleton<pongSaveFile>;
    g_pSaveFile->AddGameData();
}

/** Part of CreateManagers. */
static void LoadEffects(bool isNarrow) {
    rage_DebugLog("start fx load");
    {
        AssetFolder folder("$/fx");
        g_pTrailDataMgr->LoadTuning();
        fxBallShadow::LoadTuning();
        g_ballSpinLooks->LoadTuning();
        // The original loads it a second time for 0x82606698, which nothing reads.
        if (g_pBallTrailTexture == nullptr) {
            AssetFolder textures("tex");
            g_pBallTrailTexture = g_pGrcTextureFactory->Create("ball_trail");
        }
        fxBallSplash2D::ResetLooks();
        fxBallSplash2D::LoadTuning();
    }
    g_ballSpinLooks->m_currentLook = isNarrow ? 0 : 1;
    rage_DebugLog("finish fx load");
}

/** Part of CreateManagers. The game does not use entities, so the functions for them do nothing. */
static void CreateFragmentManager() {
    const rage::phFunctor nothing = rage::phMakeFunctor(+[](void*) {});                          // @ 0x8240E6D0
    const rage::phFunctor none = rage::phMakeFunctor(+[](void*) -> void* { return nullptr; });   // @ 0x8210CAF8
    const rage::phFunctor none4 =
        rage::phMakeFunctor(+[](void*, void*, void*, void*) -> void* { return nullptr; });       // @ 0x8210CAF8
    new rage::fragManager(nothing, nothing, nothing, nothing, none, nothing, none4, none);     // sets g_creatureManager
    rage::Manager()->m_pPageHeap->AddPool(0x1C000, 64);
}

/**
 * pongShell::CreateManagers @ 0x822BEAA0 | size: 0xB50 (was xe_EAA0)
 *
 * The destructors that the compiler has made for atSingleton<Manager>: pongSaveFile 0x822BFF90 (from its sink 0x822C0368), mcMemcardControl 0x822BFFF8, gmSceneGraph 0x822C0060,
 * pongCutSceneManager 0x822C00C0, fxBallSpinDataMgr 0x822C0120, fxTrailDataMgr 0x822C0180, PongNet 0x822C01E0; and for
 * the sinks of helpTipsManager 0x822C0358 and pongUnlockContext 0x822C0360. 0x822DEF88 is that of std::exception.
 */
void pongShell::CreateManagers(const shShellParams& /*params*/) {
    CreateVoice();
    g_pVoice->Init(0x20, 0x3E9, true);
    CreateFragmentManager();
    // The original lists the names of all levels here, but does not use the list. Only the search is left of it.
    for (int32_t level = 0; level < g_pLevelDataManager->m_levelCount; ++level) {
        static_cast<void>(g_pLevelDataManager->GetLevel(level));
    }
    pongnet::PongNet* const net = new atSingleton<pongnet::PongNet>;
    g_pPongNet = net;
    net->Init();
    for (int32_t i = 0; i < m_stateCount; ++i) {
        reinterpret_cast<pongStateBase*>(m_pStates[i])->Init();
    }

    g_pCharEmotionManager = new gdCharEmotionManager;
    g_rallyCount = 0;
    g_lastPointWinner = -1;
    g_tieCount = 0;
    RegisterMessageSink(g_pCharEmotionManager, 6);
    g_pTrailDataMgr = new atSingleton<fxTrailDataMgr>;
    g_ballSpinLooks = new atSingleton<fxBallSpinDataMgr>;
    g_pDialogManager = new dialogManager;
    RegisterMessageSink(g_pDialogManager);
    LoadDialogData(g_pDialogManager);
    pongHelpTipMgr::Create();
    g_pHelpTipsManager->Init();
    g_pHelpTipsManager->Load();

    g_pControllerContext = new pongControllerContext;
    g_pControllerContext->Activate();
    g_pControllerContext->LoadMovie();
    if (g_pControllerContext->m_pHud != nullptr) {
        g_pControllerContext->m_pHud->OnEnter();
    }
    g_pShellContext = new pongShellContext;
    g_pShellContext->Activate();
    g_pShellContext->LoadMovie();
    g_pShellContext->m_pHud->OnEnter();
    pongUnlockContext::Create();
    g_pUnlockContext->Activate();
    g_pUnlockContext->LoadMovie();
    GetContextManager()->AddOverlay(g_pControllerContext);
    GetContextManager()->AddOverlay(g_pShellContext);

    LoadEffects(m_aspectMode == 1);

    g_pTournamentData = new pongLadder;             // 0x822BF7A0 | size: 0x148
    g_pTournamentData->Unload();
    g_pTournamentData->Load();
    m_hNotifications = XNotifyCreateListener(1);
    g_pConsoleBanner = new ConsoleBanner;
    {
        AssetFolder folder("icons");
        g_pConsoleBanner->Load();
    }

    g_pSceneGraph = new atSingleton<gmSceneGraph>;
    if (!g_pSceneGraph->Load()) {
        rage_DebugLog("Could not initialize scene graph");
        return;
    }
    g_pSceneGraph->Visit(*g_pSceneGraph->m_pReset);
}

/** Part of CreateStates: plays the first movie to its end. */
void pongShell::ShowIntroMovie() {
    g_pMovieMgr->Play(0, false, false, 0.0f);
    g_pMovieMgr->Update();
    while (g_pMovieMgr->IsPlaying()) {
        g_pMovieMgr->Update();
        g_pMemcardControl->Update();
        g_pSaveFile->Update();
        NextFrame();
        grcDevice_BeginFrame();
        grcClear(true, 0xFF000000, true, 1.0f, 0);
        if (!PARAM_nomovies.IsSet() && g_pMovieMgr->m_isEnabled && g_pMovieMgr->m_pMovie != nullptr) {
            g_pMovieMgr->m_pMovie->Render(0);
        }
        grcDevice_EndFrame(nullptr);
    }
    g_pMovieMgr->Play(MOVIE_NONE, false, false, 0.0f);
    g_pMovieMgr->Update();
}

/** pongShell::CreateStates @ 0x822BC590 | size: 0x2C0 */
void pongShell::CreateStates(void* argument) {
    const shShellParams& params = *static_cast<const shShellParams*>(argument);
    CreateGraphics();
    StartBootScreen(this);
    CreateStatesAndData(params);
    if (m_pRenderThread != nullptr && m_pRenderThread->m_bRunning) {
        hudBoot* const screen = static_cast<hudBoot*>(m_pBootScreen);
        rage_DebugLog("[Boot Movie] Setting StopMovieEvent...");
        sysIpcSetEvent(screen->m_hStopMovieEvent);
        rage_DebugLog("[Boot Movie] Waiting for StoppedMovieEvent...");
        sysThread_WaitTimeout(screen->m_hStoppedMovieEvent, static_cast<uint32_t>(-1));
        rage_DebugLog("[Boot Movie] StoppedMovieEvent received, deleting events...");
        sysIpcHandle_Close(screen->m_hStopMovieEvent);
        sysIpcHandle_Close(screen->m_hStoppedMovieEvent);
        m_pRenderThread->Stop();
    }

    g_pSaveFile->SetSilent(true);
    g_pSaveFile->SetRequest(pongSaveFile::SLOT_SETTINGS, pongSaveFile::REQUEST_LOAD);
    if (!g_noBootMovies.IsSet()) {
        ShowIntroMovie();
    }
    Sleep(500);
    pongAudioManager* const audio = static_cast<pongAudioManager*>(g_pAudioManager);
    if (audio->m_pMusicPlayer != nullptr) {
        audio->m_pMusicPlayer->Play(static_cast<pongMusicType>(0), -1);
        pongControlGroup::UpdateAll(true);
        audio->audControlMgr::Update();
    }

    StartLegalsScreen(this);
    CreateManagers(params);
    StopLegalsScreen();
}

/** pongShell::StopLegalsScreen @ 0x822BF5F0 | size: 0xD8 (was pg_F5F0_g) */
void pongShell::StopLegalsScreen() {
    if (m_pRenderThread != nullptr && m_pRenderThread->m_bRunning) {
        hudLegals* const screen = static_cast<hudLegals*>(m_pLegalsScreen);
        rage_DebugLog("[Rockstar Presents Movie] Setting StopMovieEvent...");
        sysIpcSetEvent(screen->m_hStopMovieEvent);
        rage_DebugLog("[Rockstar Presents Movie] Waiting for StoppedMovieEvent...");
        sysThread_WaitTimeout(screen->m_hStoppedMovieEvent, static_cast<uint32_t>(-1));
        rage_DebugLog("[Rockstar Presents Movie] StoppedMovieEvent received, deleting events...");
        sysIpcHandle_Close(screen->m_hStopMovieEvent);
        sysIpcHandle_Close(screen->m_hStoppedMovieEvent);
        m_pRenderThread->Stop();
    }
    if (m_bThreadStopped) {
        StartRenderThread();
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// End
// ─────────────────────────────────────────────────────────────────────────────

/** pongShell::DestroyStates @ 0x822BC850 | size: 0x6B8 */
void pongShell::DestroyStates() {
    if (g_pHudOverlay == m_pViewport) {
        g_pHudOverlay = nullptr;
    }
    DeleteAndClear(m_pViewport);
    DeleteAndClear(m_pRenderThread);
    delete static_cast<hudBoot*>(m_pBootScreen);
    m_pBootScreen = nullptr;
    delete static_cast<hudLegals*>(m_pLegalsScreen);
    m_pLegalsScreen = nullptr;
    StateMachine::DestroyStates();

    delete static_cast<pongGraphicsManager*>(g_phShadowState);
    DeleteAndClear(g_pTournamentData);
    g_pSceneGraph->Visit(*g_pSceneGraph->m_pTerminate);
    delete g_pSceneGraph;
    g_pSceneGraph = nullptr;
    DeleteAndClear(g_pSaveFile);
    delete static_cast<pongAudioManager*>(g_pAudioManager);
    g_pAudioManager = nullptr;
    DeleteAndClear(g_pCutSceneManager);
    DeleteAndClear(g_pCutScenePlayer);
    DeleteCutSceneAnimations();
    delete static_cast<plyrIntensityMgr*>(g_pIntensityMgr);
    g_pIntensityMgr = nullptr;
    DeleteAndClear(g_pFlashInput);

    DeleteAndClear(g_ballSpinLooks);
    DeleteAndClear(g_pTrailDataMgr);
    DeleteAndClear(g_pCharEmotionManager);
    DeleteAndClear(g_pScreenTransitions);
    DeleteAndClear(g_pScreenCaptureMgr);
    delete pongnet::PongNet::Get();
    g_pPongNet = nullptr;
    g_pVoice->Shutdown();
    DeleteAndClear(g_pVoice);
    if (g_stringTable.IsLoaded()) {
        g_stringTable.Kill();
    }

    DeleteAndClear(g_pDialogManager);
    DeleteAndClear(g_pHelpTipsManager);
    DeleteAndClear(g_pMovieMgr);
    DeleteAndClear(g_pControllerContext);
    DeleteAndClear(g_pShellContext);
    DeleteAndClear(g_pUnlockContext);
    DeleteAndClear(g_pConfig);
    sysIpcHandle_Close(m_hNotifications);
    if (g_pConsoleBanner != nullptr) {
        g_pConsoleBanner->Clear();
    }
    DeleteAndClear(g_pConsoleBanner);
}
