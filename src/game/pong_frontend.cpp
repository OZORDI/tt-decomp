/**
 * pong_frontend.cpp — front end context: what is updated and drawn while the
 * menus are up, and how a match is prepared
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The saved games and the dialogs are in pong_frontend_dialogs.cpp.
 */

#include "game/pong_frontend.hpp"
#include "game/pong_frontend_live.hpp"

#include <cstring>

#include "anim/pcr_anim_blenders.hpp"
#include "audio/pong_audio_manager.hpp"
#include "camera/pong_camera.hpp"
#include "creature/pong_creature.hpp"
#include "data/gd_ai_data_mgr.hpp"
#include "data/gd_char_data.hpp"
#include "data/gd_cheats.hpp"
#include "data/gd_cr_data.hpp"
#include "data/gd_game_data.hpp"
#include "data/gd_level_data.hpp"
#include "data/gd_options_data.hpp"
#include "data/gd_save_values.hpp"
#include "data/gd_shot_data.hpp"
#include "data/gd_unlock_group.hpp"
#include "data/gd_unlock_internal.hpp"
#include "data/gd_unlock_mgr.hpp"
#include "data/gd_vibration_data.hpp"
#include "data/player_slots.hpp"
#include "graphics/grc_texture.hpp"
#include "match/pong_ladder.hpp"
#include "match/pong_message_ids.hpp"
#include "match/pong_overlays.hpp"
#include "match/pong_states_internal.hpp"
#include "misc/pong_save_file.hpp"
#include "network/pong_net_events.hpp"
#include "network/pong_net_gamer_data.hpp"
#include "player/pong_player.hpp"
#include "pong_motion_blur.hpp"
#include "rage/fiAssetManager.hpp"
#include "rage/sys_param.hpp"
#include "rage/time_manager.hpp"
#include "ui/hud_internal.hpp"
#include "ui/hud_leaderboard.hpp"
#include "ui/movies.hpp"

extern pongStatsContext* g_pStatsContext;           // @ 0x8260662C
extern void* g_pAIDataMgr;                          // @ 0x8271A330
extern void* g_pShotDataMgr;                        // @ 0x8271A314  camera shots and shot sets
extern void* g_pCamShotMgr;                         // @ 0x8271A318
extern void* g_pCameraMgr;                          // @ 0x8260641C
extern void* g_pLevelMgr;                           // @ 0x82606564  see DrawBackground
extern uint32_t g_phFrameIndex;                     // @ 0x826065DC  the frame that is being filled
extern int32_t g_frontEndVersion;                   // @ 0x8260650C  numbers of the movies in versions.xml
extern int32_t g_leaderboardVersion;                // @ 0x82606524
extern int32_t g_listHudVersion;                    // @ 0x82606544
extern sysParam g_winningScore;                     // @ 0x825CB208  "winningscore"
extern sysParam g_gamesPerMatch;                    // @ 0x825CB21C  "gamespermatch"
extern "C" float WrapValueInRange(float value, float minimum, float maximum);   // @ 0x821129D0
extern void pongPlayer_Reset(pongPlayer* player, bool isFullReset);     // @ 0x8218BEE0
extern "C" int Message_GetPlayerID(void* message, uint32_t reportError);                       // @ 0x8225E408 (was SinglesNetworkClient_GetPlayerID_E408)

// Command line option "noplayerdraw": { name, value, ... }.
extern const char* g_optionNoPlayerDraw[4];         // @ 0x825C9F28

// Settings of a match, by the position in the options.
const int32_t g_pointsToWin[4] = { 5, 7, 11, 21 };  // @ 0x8202D068
const int32_t g_gamesToWin[3] = { 1, 2, 3 };        // @ 0x8202D078
const int32_t g_maxGames[3] = { 1, 3, 5 };          // @ 0x8202D084
const int32_t g_pointsPerServe[2] = { 2, 5 };       // @ 0x8202D090

namespace {

constexpr uint32_t TYPE_FRONTEND = 0x825C2BBC;      // see xmlDataNode::IsType
const uint32_t kFrontendSelector = 0x16;            // see RegisterMessageSink
const int kLoadedStream = 1;                        // stream the front end loads characters through
const int kStartDelay = 30;                         // frames after the context got on top
const int kSkippedFrames = 2;
constexpr int kPageComplete = 4;                    // STATE_ACTION of the movie, a conclusion from the use
constexpr int kTargetData = 0x80;
constexpr int kTargetGame = 0x40;

/** Message targets for one player and the game. */
int PlayerTargets(int slot) {
    return static_cast<uint8_t>(1u << slot) | kTargetGame;
}

/** Player that a message is about. */
int GetPlayer(const pongMessage* message) {
    return Message_GetPlayerID(const_cast<pongMessage*>(message), 1);
}

/** Nothing is drawn, or the last picture is shown again. */
bool IsPictureKept() {
    return g_pShell->m_bSkipRender || g_pScreenCaptureMgr->m_captures[0].m_bActive;
}

PlayerView* GetSlotPlayer(int slot) {
    PlayerManagerView* const manager = GetPlayerManager();
    return manager->m_pPlayers[manager->m_slotPlayers[slot]];
}

/** The animations of a player. The front end uses only one blender of them. */
const pongPlayer* GetAnimations(const PlayerView* player) {
    return static_cast<const pongPlayer*>(reinterpret_cast<const pongCreature*>(player->m_pUnk1C4)->m_animBlock);
}

const gdCrData* GetSlotCreature(int slot) {
    int character = 0;
    if (g_pPlayerMgr == nullptr) {
        rage_debugLog("PLAYERMANAGER does not exist yet, there is no loaded character!");
    } else {
        character = GetSlotCharacter(slot);
    }
    return g_pCharDataMgr->m_ppCharacters[character]->m_pCreature;
}

/** The value of a variable, or something else if the movie does not have it. */
int32_t ReadVariable(hudFlashBase* screen, const char* name, int32_t fallback) {
    FlashLock lock(screen);
    const rage::swfVALUE* const value = screen->GetFlashContext()->FindVariable(name);
    return value != nullptr ? value->ToInt() : fallback;
}

xmlNode* CreateSettings(xmlNode*, XmlTree*, const char*) {      // @ 0x8230CF90
    frontendData* const settings = new frontendData;
    settings->m_drawCharacterStall = 0;
    settings->m_lockedLevelBlur = 0.0f;
    return settings;
}

// Calls slot 29 of one of two objects kept at +0x4C and +0x40. What they are
// has not been worked out.
void DrawBackground() {
    typedef void (*Method)(void* self);
    struct OwnerView {
        uint8_t m_unk00[0x40];
        void** m_pUnk40;                            // +0x40
        uint8_t m_unk44[8];
        void** m_pUnk4C;                            // +0x4C
    };
    OwnerView* const owner = static_cast<OwnerView*>(g_pLevelMgr);
    void** const object = g_pShell->m_bClearColor ? owner->m_pUnk4C : owner->m_pUnk40;
    reinterpret_cast<Method>(static_cast<void**>(*object)[29])(object);
}

void SetPlayerDrawn(PlayerView* player, bool drawn) {
    player->m_pUnk1C4->m_unkD4 = drawn && g_optionNoPlayerDraw[1] == nullptr ? 1 : 0;
    player->m_pUnk30->m_unk120 = drawn ? 1 : 0;
}

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// pongLeaderboardContext
// ─────────────────────────────────────────────────────────────────────────────

/** pongLeaderboardContext::~pongLeaderboardContext @ 0x82322EC8 | size: 0x68 */
pongLeaderboardContext::~pongLeaderboardContext() {
    m_pHud = nullptr;
}

/** pongLeaderboardContext::LoadMovie @ 0x82322F30 | size: 0xF0 */
void pongLeaderboardContext::LoadMovie() {
    rage_debugLog("Loading leaderboard...");
    m_pHud = new hudLeaderboard;
    m_pHud->hudFlashBase::Load(g_leaderboardVersion + 50);
    m_pHud->Advance(g_timeManager.m_realFrameTime);
    {
        FlashLock lock(m_pHud);
        rage::swfCONTEXT* const movie = m_pHud->GetFlashContext();
        m_pHud->ReadCommands(movie);
        m_pHud->LoadTexts(movie);
    }
    rage_debugLog("Leaderboard loaded.");
}

/** pongLeaderboardContext::OnActivate @ 0x82323020 | size: 0x30 */
bool pongLeaderboardContext::OnActivate() {
    if (m_pHud != nullptr) {
        m_pHud->CreateQueries();
    }
    return true;
}

bool pongLeaderboardContext::OnDeactivate() {
    m_pHud = nullptr;
    return true;
}

/** pongLeaderboardContext::OnUpdate @ 0x82323050 | size: 0xE8 */
void pongLeaderboardContext::OnUpdate() {
    if (m_pHud == nullptr) {
        return;
    }
    m_pHud->Update();
    bool isDone;
    {
        FlashLock lock(m_pHud);
        rage::swfCONTEXT* const movie = m_pHud->GetFlashContext();
        const rage::swfVALUE* const value = movie->FindVariable("iDone");
        isDone = value != nullptr && value->ToInt() > 0;
        if (isDone) {
            movie->SetInt("iDone", 0);
        }
    }
    if (isDone || m_bCloseAtOnce) {
        GetContextManager()->RequestPop();
    }
}

/** pongLeaderboardContext::OnDraw @ 0x82323138 | size: 0x58 */
void pongLeaderboardContext::OnDraw() {
    g_pMovieMgr->Draw();
    if (m_pHud != nullptr) {
        m_pHud->Draw();
    }
}

/** pongLeaderboardContext::OnMessage @ 0x82323190 | size: 0xA0 */
void pongLeaderboardContext::OnMessage(const pongMessage* message) {
    if (message->m_id == msgUI::kJoinFromHudRequested) {
        m_bCloseAtOnce = true;
    } else if (message->m_id == msgUI::kUserSignedOffline) {
        int32_t controller;
        Message_ReadArguments(message, "i", &controller);
        if (controller == g_pInputDataMgr->m_activeIndex) {
            m_bCloseAtOnce = true;
        }
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// pongFrontendContext
// ─────────────────────────────────────────────────────────────────────────────

/** pongFrontendContext::pongFrontendContext @ 0x8230D020 | size: 0xEC */
pongFrontendContext::pongFrontendContext(pongFrontendState* state)
    : m_pState(state) {
    m_clipNames[0][0] = '\0';
    m_clipNames[1][0] = '\0';
}

/** pongFrontendContext::~pongFrontendContext @ 0x8230D110 | size: 0x84 */
pongFrontendContext::~pongFrontendContext() = default;

/** pongFrontendContext::Load @ 0x8230D278 | size: 0x4F8. Two arrays get their memory in 0x82329D68. */
void pongFrontendContext::Load() {
    rage_debugLog("Loading front end...");
    m_pHud = new hudFrontEnd;
    m_pLeaderboards = new pongLeaderboardContext;
    m_pLeaderboards->LoadMovie();
    m_pListHud = new hudList;
    m_pListHud->hudFlashBase::Load(g_listHudVersion + 50);
    m_pStats = new pongStatsContext;

    grcRenderTarget* const target = g_pGrcTextureFactory->CreateRenderTarget(
        "FrontendRenderTarget", grcRenderTarget::kPermanent, g_screenWidth, g_screenHeight, 32, nullptr);
    m_pHud->m_pSceneTarget = target;
    g_textureRegistry.Insert("__char_select", target);
    m_pHud->m_sortKey = 1.0f;
    m_pHud->m_characters.Create(g_pCharDataMgr->m_count + 1);       // one more for "random"
    m_pHud->m_levels.Create(g_pLevelDataManager->m_selectableCount + 1);
    m_pHud->hudFlashBase::Load(g_frontEndVersion + 50);
    {
        FlashLock lock(m_pHud);
        netCallback callback;
        callback.m_object = m_pHud;
        callback.m_function = reinterpret_cast<void*>(&hudFrontEnd::KeepBackground);
        callback.m_kind = netCallback::kWithEvent;
        m_pHud->GetFlashContext()->m_drawCallback = callback;
    }
    rage_debugLog("Front end loaded");

    LoadSettings();
    m_pLive = new pongFrontendLive;
}

void pongFrontendContext::LoadSettings() {
    static const char kFileName[] = "settings.xml";

    m_settingsTree.AddNodeType("Settings", CreateSettings);
    rage_debugLog("Loading frontend settings...");
    fiAssetManager_PushFolder(&g_assetManager, "$/tune/frontend");
    m_settingsTree.Load(kFileName, 0, 1);
    --g_assetManager.m_folderDepth;

    for (xmlNode* node = m_settingsTree.m_pRoot->m_pFirstChild; node != nullptr && m_pSettings == nullptr;
         node = node->m_pNextSibling) {
        if (node->IsType(TYPE_FRONTEND)) {
            m_pSettings = static_cast<frontendData*>(node);
        } else {
            rage_debugLog("unknown node type found in %s: %s", kFileName, node->GetName());
        }
    }
    rage_debugLog("Frontend settings load done...");
}

/** pongFrontendContext::Restart @ 0x8230D770 | size: 0x1E8 */
void pongFrontendContext::Restart(bool isReturning) {
    g_pMotionBlur->m_isCutNext[g_phFrameIndex] = true;
    camShotMgr* const shots = static_cast<camShotMgr*>(g_pCamShotMgr);
    shots->m_shotSetIndex = m_shotSet;
    shots->SetShot(static_cast<const gdShotDataMgr*>(g_pShotDataMgr)->m_shotSets[m_shotSet]);

    for (int slot = 0; slot < PlayerManagerView::SLOT_COUNT; ++slot) {
        int32_t isVisible = 0;
        PostGameMessage(msgCS::kPlyrSetVisible, PlayerTargets(slot), 1, &isVisible);
        if (PlayerView* const player = GetSlotPlayer(slot)) {
            pongPlayer_Reset(reinterpret_cast<pongPlayer*>(player), true);
        }
    }
    for (ControllerRecord& record : g_pInputDataMgr->m_records) {
        record.SetBindings(0);
    }

    m_continuedController = -1;
    if (isReturning) {
        m_pHud->ShowPlayerControllers();
    }
    m_framesStalled[0] = 0;
    m_framesStalled[1] = 0;
    LoadPendingProfiles();
    m_pHud->OnEnter();
    if (isReturning) {
        m_bStartRequested = false;
        UpdatePlayersShown(true);
    }
}

/** pongFrontendContext::OnActivate @ 0x8230D198 | size: 0xDC */
bool pongFrontendContext::OnActivate() {
    RegisterMessageSink(this, kFrontendSelector);
    m_shotSet = static_cast<const gdShotDataMgr*>(g_pShotDataMgr)->FindShotSet("Frontend");

    m_pLeaderboards->Activate();
    m_pStats->Activate();
    m_pStats->m_pListHud = m_pListHud;
    m_clips[0] = CLIP_NONE;
    m_clips[1] = CLIP_NONE;
    g_pStatsContext = m_pStats;
    return true;
}

/** pongFrontendContext::OnDeactivate @ 0x8230D958 | size: 0x114 */
bool pongFrontendContext::OnDeactivate() {
    delete m_pHud;
    m_pHud = nullptr;
    delete m_pLive;
    m_pLive = nullptr;
    delete m_pListHud;
    m_pListHud = nullptr;

    m_pLeaderboards->Deactivate();
    delete m_pLeaderboards;
    m_pLeaderboards = nullptr;
    m_pStats->Deactivate();
    delete m_pStats;
    m_pStats = nullptr;
    return true;
}

/** pongFrontendContext::OnReset @ 0x8230DA70 | size: 0xC */
void pongFrontendContext::OnReset() {
    m_startDelay = kStartDelay;
}

/** pongFrontendContext::HasCharacter @ 0x8230DA80 | size: 0xB0 */
bool pongFrontendContext::HasCharacter(int slot) {
    if (!IsPlayerStreamReady(GetPlayerManager(), slot, kLoadedStream)) {
        return false;
    }
    const int character = GetSlotCharacter(slot);
    return character >= 0 && character < g_pCharDataMgr->m_count;
}

/** pongFrontendContext::OnPostUpdate @ 0x8230EAE8 | size: 0x118 */
void pongFrontendContext::OnPostUpdate() {
    typedef void (*PlayerMethod)(PlayerView* player, int unk1, int unk2);

    if (IsPictureKept()) {
        return;
    }

    for (int slot = 0; slot < PlayerManagerView::SLOT_COUNT; ++slot) {
        PlayerManagerView* const manager = GetPlayerManager();
        if (IsPlayerStreamReady(manager, slot, kLoadedStream) && m_bShowPlayer[slot]) {
            PlayerView* const player = manager->m_pPlayers[manager->m_slotPlayers[slot]];
            reinterpret_cast<PlayerMethod>(player->m_pVtable[6])(player, 1, 1);
        }
    }
}

/** pongFrontendContext::OnDraw @ 0x8230EC00 | size: 0x200 */
void pongFrontendContext::OnDraw() {
    if (m_skippedFrames >= kSkippedFrames) {
        return;
    }

    g_pMovieMgr->Draw();
    m_pHud->Draw();
    if (g_pScreenTransitions->IsRunning()) {
        return;
    }
    if (m_playersShown != 0) {
        DrawBackground();
    }

    for (int slot = 0; slot < PlayerManagerView::SLOT_COUNT; ++slot) {
        PlayerManagerView* const manager = GetPlayerManager();
        PlayerView* const player = manager->m_pPlayers[manager->m_slotPlayers[slot]];
        if (m_framesStalled[slot] >= GetCharacterStall() && m_playersShown > slot && HasCharacter(slot) && m_bShowPlayer[slot]) {
            SetPlayerDrawn(player, true);
            plrPlayerMgr_DrawPlayerConditional(reinterpret_cast<plrPlayerMgr*>(manager), slot);
        } else if (player != nullptr) {
            SetPlayerDrawn(player, false);
        }
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Every frame
// ─────────────────────────────────────────────────────────────────────────────

/** pongFrontendContext::OnUpdate @ 0x8230DB30 | size: 0xFB8 */
void pongFrontendContext::OnUpdate() {
    if (m_bStartRequested) {
        if (g_pShell->m_bUnknown488 && g_pShell->m_currentState == GAME_STATE_FRONTEND && !g_pSaveFile->HasWork()) {
            m_pHud->m_bDrawsScene[g_phFrameIndex] = false;
            fsmMachine_SetNextState(g_pShell, GAME_STATE_LOADING);
        }
        return;
    }
    if (IsPictureKept()) {
        if (m_skippedFrames < kSkippedFrames) {
            ++m_skippedFrames;
        }
        return;
    }
    m_skippedFrames = 0;

    if (m_pHud->HasPageChanged()) {
        if (m_pHud->m_previousPage == hudFrontEnd::PAGE_START) {
            m_bPastStart = true;
        } else if (m_pHud->m_page == hudFrontEnd::PAGE_START) {
            m_bPastStart = false;
        }
    }
    UpdateGamers();
    if (m_pHud->m_page == hudFrontEnd::PAGE_MAIN_MENU) {
        for (int controller = 0; controller < kControllerCount; ++controller) {
            g_pCheatMgr->CheckCheats(controller);
        }
    }
    UpdateSaveFile();

    const int32_t page = m_pHud->m_page;
    if (m_pLive != nullptr && m_pHud != nullptr) {
        m_pLive->Update(m_pHud);
    }
    static_cast<pongCameraMgr*>(g_pCameraMgr)->Update();
    if (m_pHud->HasPageChanged()) {
        PageChanged(page);
    }
    if (m_bMustAskToContinue && ReadVariable(m_pHud, "STATE_ACTION", 0) == kPageComplete) {
        m_bMustAskToContinue = false;
        if (m_bInTournamentMenu) {
            AskToContinueTournament(g_pInputDataMgr->m_activeIndex);
        }
    }

    UpdatePlayers();
    UpdateMovie();
    m_pHud->Update();
    if (m_startDelay != 0) {
        --m_startDelay;
    }
    if (m_startDelay == 0 && IsMatchWanted()) {
        StartMatch();
    } else {
        RunCommands();
    }
}

void pongFrontendContext::PageChanged(int32_t page) {
    if (page == hudFrontEnd::PAGE_MAIN_MENU) {
        PostGameMessage(msgUI::kEnterMainMenu, kTargetData, 0, nullptr);
    }
    UpdatePlayersShown(false);

    const bool wasInTournamentMenu = m_bInTournamentMenu;
    m_bInTournamentMenu = page == hudFrontEnd::PAGE_TOURNAMENT || page == hudFrontEnd::PAGE_TOURNAMENT_6 ||
                          page == hudFrontEnd::PAGE_TOURNAMENT_90;
    if (wasInTournamentMenu != m_bInTournamentMenu && m_bInTournamentMenu) {
        m_bMustAskToContinue = true;
    }
}

void pongFrontendContext::UpdatePlayers() {
    if (m_pHud->TakeCommand("GLOBAL_RESTART_ANIMS")) {
        m_framesStalled[0] = 0;
        m_framesStalled[1] = 0;
    }
    m_bShowPlayer[0] = false;
    m_bShowPlayer[1] = false;
    for (int slot = 0; slot < PlayerManagerView::SLOT_COUNT; ++slot) {
        if (m_playersShown > slot && HasCharacter(slot)) {
            UpdateClip(slot);
            m_bShowPlayer[slot] = m_framesStalled[slot] > 0;
        } else {
            m_framesStalled[slot] = 0;
        }
    }
    PlayerManagerView* const manager = GetPlayerManager();
    typedef void (*UpdatePlayersMethod)(PlayerManagerView* manager, const bool* isEnabled, int count);
    reinterpret_cast<UpdatePlayersMethod>(manager->m_pVtable[31])(manager, m_bShowPlayer,
                                                                  PlayerManagerView::SLOT_COUNT);
}

/** Changes the clip when the character gets confirmed or not, once it cannot be seen. */
void pongFrontendContext::UpdateClip(int slot) {
    if (!GetAnimations(GetSlotPlayer(slot))->IsCreatureStateReady()) {
        m_framesStalled[slot] = 0;
        PlayCharacterClip(slot, false);
        return;
    }
    if (m_framesStalled[slot] == 0) {
        PlayCharacterClip(slot, false);
        return;
    }
    const int32_t stall = GetCharacterStall();
    if (m_framesStalled[slot] < stall && ++m_framesStalled[slot] == stall) {
        m_pHud->ShowCharacter(slot, true);
    }

    rage::swfVALUE confirmed;
    {
        FlashLock lock(m_pHud);
        m_pHud->GetFlashContext()->GetArrayElement("GLOBAL_CHARACTER_CONFIRMED", slot, confirmed);
    }
    Clip clip;
    switch (confirmed.ToInt()) {
    case 1:
        if (m_clips[slot] == CLIP_READY) {
            return;
        }
        clip = CLIP_READY;
        break;
    case 0:
        if (m_clips[slot] != CLIP_READY) {
            return;
        }
        clip = CLIP_IDLE;
        break;
    default:
        return;
    }
    m_pHud->HideCharacter(slot);
    if (m_pHud->m_fades[slot].m_alpha <= 0.0f) {
        m_clips[slot] = clip;
        PlayCharacterClip(slot, false);
    }
}

/** pongFrontendContext::UpdateMovie @ 0x8230FB00 | size: 0x120 */
void pongFrontendContext::UpdateMovie() {
    if (m_playersShown != 0) {
        g_pMovieMgr->Play(MOVIE_NONE, false, false, 0.0f);
        return;
    }
    if (m_pHud->m_page != hudFrontEnd::PAGE_LEVELS) {
        const int32_t movie = m_pHud->m_movie;
        g_pMovieMgr->Play(movie < 0 ? MOVIE_NONE : MOVIE_FRONT_END + movie, true, false, 0.0f);
        return;
    }
    const int32_t level = m_pHud->m_levels[m_pHud->m_levelEntry].m_index;
    if (level < 0) {
        g_pMovieMgr->Play(MOVIE_NONE, false, false, 0.0f);
    } else if (level >= g_pLevelDataManager->m_selectableCount) {
        g_pMovieMgr->Play(MOVIE_RANDOM_LEVEL, true, false, 0.0f);
    } else {
        const char* const name = g_pLevelDataManager->GetLevel(level)->m_pName;
        const bool isLocked = g_pUnlockMgr->IsLockedForAll(UNLOCK_GROUP_LEVELS, name);
        g_pMovieMgr->Play(name, true, isLocked ? m_pSettings->m_lockedLevelBlur : 0.0f);
    }
}

void pongFrontendContext::RunCommands() {
    if (m_pHud->IsAttractModeDue()) {
        fsmMachine_SetNextState(g_pShell, GAME_STATE_ATTRACT);
        StartTransition();
    } else if (m_pHud->TakeCommand("GLOBAL_SHOW_LEADERBOARD")) {
        g_pLiveManager->m_statsReadMode = pongLiveManager::kExhibitionStats;
        if (m_pLeaderboards->m_pHud != nullptr) {
            m_pLeaderboards->m_pHud->OnEnter();
        }
        m_pLeaderboards->m_bCloseAtOnce = false;
        GetContextManager()->RequestPush(m_pLeaderboards);
    } else if (m_pHud->TakeCommand("GLOBAL_SHOW_UNLOCK")) {
        g_pUnlockContext->Show(g_pInputDataMgr->m_activeIndex);
        GetContextManager()->Push(g_pUnlockContext);
    } else if (m_pHud->TakeCommand("GLOBAL_SHOW_STATS")) {
        m_pStats->Show(g_pInputDataMgr->m_activeIndex);
        GetContextManager()->RequestPush(m_pStats);
    } else if (m_pHud->TakeCommand("GLOBAL_ROLL_CREDITS")) {
        fsmMachine_SetNextState(g_pShell, GAME_STATE_CREDITS);
    } else if (m_pHud->TakeCommand("GLOBAL_SHOW_CHAR_VIEWER")) {
        g_pInputDataMgr->m_activeIndex = m_pHud->m_controllers[0];
        fsmMachine_SetNextState(g_pShell, GAME_STATE_CHAR_VIEW);
        StartTransition();
    } else if (m_pHud->TakeCommand("GLOBAL_SHOW_ACHIEVEMENTS")) {
        ShowAchievements();
    } else if (m_pHud->TakeCommand("GLOBAL_SAVE_GAME")) {
        SaveOrLoad(true);
    } else if (m_pHud->TakeCommand("GLOBAL_LOAD_GAME")) {
        SaveOrLoad(false);
    } else if (m_pHud->TakeCommand("GLOBAL_SAVE_GAME_SETTINGS")) {
        g_pSaveFile->SetRequest(pongSaveFile::SLOT_SETTINGS, pongSaveFile::REQUEST_CHOOSE_AND_SAVE);
    } else if (m_pHud->TakeCommand("GLOBAL_LOAD_GAME_SETTINGS")) {
        g_pSaveFile->SetRequest(pongSaveFile::SLOT_SETTINGS, pongSaveFile::REQUEST_CHOOSE_AND_LOAD);
    }
}

/** pongFrontendContext::StartTransition @ 0x823104A8 | size: 0x80 */
void pongFrontendContext::StartTransition() {
    if (!g_pScreenTransitions->IsRunning()) {
        g_pScreenTransitions->Start(pongScrnTransitionMgr::TRANSITION_FREEZE_AND_CROSS_FADE, true);
    }
}

/** pongFrontendContext::UpdatePlayersShown @ 0x82310528 | size: 0x1B8 */
void pongFrontendContext::UpdatePlayersShown(bool isForced) {
    const int32_t previous = m_playersShown;
    switch (m_pHud->m_page) {
    case hudFrontEnd::PAGE_TOURNAMENT:
    case hudFrontEnd::PAGE_TOURNAMENT_6:
    case 0x53:
        m_playersShown = 1;
        break;
    case 0x09:
    case 0x0A:
    case 0x0B:
    case 0x0C:
    case 0x0D:
    case 0x0E:
    case 0x0F:
    case 0x54:
        m_playersShown = 2;
        break;
    default:
        m_playersShown = 0;
        break;
    }
    if (previous != m_playersShown || isForced) {
        m_pHud->SetPlayerCount(m_playersShown);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Start of a match
// ─────────────────────────────────────────────────────────────────────────────

bool pongFrontendContext::IsMatchWanted() {
    return ReadVariable(m_pHud, "GLOBAL_START_GAME", 0) > 0 || m_continuedController != -1;
}

void pongFrontendContext::StartMatch() {
    RequestPlayerDeactivation(GetPlayerManager(), 0);
    RequestPlayerDeactivation(GetPlayerManager(), 1);

    const int32_t gameType = m_pHud->m_gameType;
    const bool isTraining = gameType == ReadVariable(m_pHud, "GAME_TYPE_TRAINING", -1);
    g_pGameData->m_playerCount = isTraining ? 1 : 2;
    g_pGameData->m_tournamentTime = 0.0f;
    g_pGameData->m_trainingType = isTraining ? 1 : 0;
    if (!g_pGameData->IsOnlineMatch()) {
        g_pGameData->m_gameType = isTraining ? gdGameData::GAME_EXHIBITION_ONE_PLAYER : gameType;
        int32_t argument = isTraining ? 1 : 0;
        PostGameMessage(msgGame::kSetGameLogicType, kTargetGame, 1, &argument);
    }

    // For the message at the end. A tournament that goes on and a match online do not count.
    int32_t character = -1;
    int32_t opponent = -1;
    if (g_pGameData->IsOnlineMatch()) {
        SetUpOnlineMatch();
    } else {
        SetUpOfflineMatch(character, opponent);
    }

    m_bStartRequested = true;
    m_pHud->m_bDrawsScene[g_phFrameIndex] = false;
    StartTransition();
    PostGameMessagef(msgUI::kCharactersSelected, kTargetData, "ii", character, opponent);
}

void pongFrontendContext::SetUpOfflineMatch(int32_t& character, int32_t& opponent) {
    const bool isTraining = g_pGameData->IsTraining();
    const int32_t gameType = g_pGameData->m_gameType;
    g_pGameData->m_controlModes[0] = gdGameData::CONTROL_HUMAN;
    g_pGameData->m_controlModes[1] = gameType == gdGameData::GAME_EXHIBITION_TWO_PLAYERS ? gdGameData::CONTROL_HUMAN
                                                                                         : gdGameData::CONTROL_CPU;
    g_pInputDataMgr->m_playerControllers[0] = m_pHud->m_controllers[0];
    g_pInputDataMgr->m_playerControllers[1] = m_pHud->m_controllers[1];

    const bool canContinue = m_continuedController >= 0 && m_continuedController < kControllerCount &&
                             g_pTourneySaveData->CanContinue(m_continuedController);
    if (gameType == gdGameData::GAME_TOURNAMENT) {
        if (!canContinue) {
            m_pHud->ResolveRandomCharacter(0);
            character = g_pGameData->m_players[0].m_character;
        }
        SetUpTournament(canContinue);
    } else {
        m_pHud->ResolveRandomCharacter(0);
        character = g_pGameData->m_players[0].m_character;
        g_pOptionsData->m_values.m_difficulty = m_pHud->GetDifficulty(true);
        rage_debugLog("Difficulty is %d", g_pOptionsData->m_values.m_difficulty);
        if (isTraining) {
            g_pGameData->m_level = g_pLevelDataManager->m_trainingLevel;
        } else {
            m_pHud->ResolveRandomLevel();
        }
        if (g_pGameData->m_playerCount > 1) {
            m_pHud->ResolveRandomCharacter(1);
            opponent = g_pGameData->m_players[1].m_character;
        }
        if (gameType == gdGameData::GAME_EXHIBITION_ONE_PLAYER) {
            static_cast<gdaiDataMgr*>(g_pAIDataMgr)->SetDifficulty(gameType, g_pOptionsData->m_values.m_difficulty, 0);
        }
    }

    const gdOptionsValues& options = g_pOptionsData->m_values;
    g_pGameData->m_unk18[0] = 0;
    if (!g_winningScore.IsSet()) {
        g_pGameData->m_pointsSetting = options.m_pointsPerGame;
        g_pGameData->m_pointsToWin = g_pointsToWin[options.m_pointsPerGame];
    }
    if (!g_gamesPerMatch.IsSet()) {
        g_pGameData->m_gamesSetting = options.m_gamesPerMatch;
        g_pGameData->m_gamesToWin = g_gamesToWin[options.m_gamesPerMatch];
    }
    g_pGameData->m_serveSetting = options.m_pointsPerServe;
    g_pGameData->m_pointsPerServe = g_pointsPerServe[options.m_pointsPerServe];
    g_pGameData->m_unk144 = 2;
}

void pongFrontendContext::SetUpTournament(bool isContinued) {
    pongLadder* const ladder = g_pTournamentData;
    if (isContinued) {
        const gdTourneySaveValues& saved = g_pTourneySaveData->m_values[m_continuedController];
        gdOptionsValues& options = g_pOptionsData->m_values;
        options.m_difficulty = saved.m_difficulty;
        options.m_pointsPerGame = saved.m_pointsPerGame;
        options.m_gamesPerMatch = saved.m_gamesPerMatch;
        options.m_pointsPerServe = saved.m_pointsPerServe;
        g_pGameData->SetCharacter(0, saved.m_character, saved.m_variation);
        ladder->m_character = saved.m_character;
        ladder->m_currentMatch = saved.m_nextMatch;
        ladder->m_matchCount = saved.m_matchCount;
        g_pGameData->m_tournamentTime = saved.m_elapsedTime;
        for (int match = 0; match < pongLadder::MAX_MATCHES; ++match) {
            ladder->m_matches[match].m_opponent = saved.m_opponents[match];
            ladder->m_matches[match].m_level = saved.m_levels[match];
        }
    } else {
        g_pOptionsData->m_values.m_difficulty = m_pHud->GetDifficulty(false);
        ladder->ComputeLadder(g_pGameData->m_players[0].m_character);
        for (int group = 0; group < UNLOCK_GROUP_COUNT; ++group) {
            const gdUnlockGroupData* const items = g_pUnlockMgr->GetGroup(group);
            for (int item = 0; item < items->m_itemCount; ++item) {
                items->m_ppItems[item]->m_states[g_pInputDataMgr->m_activeIndex].m_bInTournament = false;
            }
        }
    }
    rage_debugLog("Difficulty is %d", g_pOptionsData->m_values.m_difficulty);

    const int32_t opponent = ladder->m_matches[ladder->m_currentMatch].m_opponent;
    rage_debugLog("setting first tourney opponent: %s (%d)",
                  g_pCharDataMgr->m_ppCharacters[opponent]->m_pCreature->m_modelNames[0][0], opponent);
    g_pGameData->CalculateVariation(1, opponent, 1, gdGameData::VARIATION_RANDOM);
    static_cast<gdaiDataMgr*>(g_pAIDataMgr)->SetDifficulty(gdGameData::GAME_TOURNAMENT, g_pOptionsData->m_values.m_difficulty,
                                ladder->m_currentMatch);

    const int32_t level = ladder->m_matches[ladder->m_currentMatch].m_level;
    rage_debugLog("picking level for first tourney match: %s (%d)", g_pLevelDataManager->GetLevel(level)->m_pName,
                  level);
    g_pGameData->m_level = level;
}

void pongFrontendContext::SetUpOnlineMatch() {
    if (g_pLiveManager->IsLocalGamerWatching()) {
        g_pGameData->m_controlModes[0] = gdGameData::CONTROL_REMOTE;
        g_pGameData->m_controlModes[1] = gdGameData::CONTROL_REMOTE;
        return;
    }
    g_pGameData->m_controlModes[0] = gdGameData::CONTROL_HUMAN;
    g_pGameData->m_controlModes[1] = gdGameData::CONTROL_REMOTE;
    const int32_t players[2] = { g_pLiveManager->m_sessions[0].m_ownPlayer, g_pLiveManager->m_opponentPlayer };
    for (int slot = 0; slot < 2; ++slot) {
        const int32_t character = g_pLiveManager->GetPlayerCharacter(players[slot]);
        g_pGameData->SetCharacter(slot, character, g_pLiveManager->GetPlayerVariation(players[slot]));
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Messages
// ─────────────────────────────────────────────────────────────────────────────

/** pongFrontendContext::OnMessage @ 0x8230EE00 | size: 0x490 */
void pongFrontendContext::OnMessage(const pongMessage* message) {
    int32_t argument;
    switch (message->m_id) {
    case msgUI::kChallengeComplete:
        Message_ReadArguments(message, "i", &argument);
        SetJoiningPlayer(argument);
        break;
    case msgUI::kSettingsLoaded:
        m_pHud->ShowOptions();
        break;
    case msgUI::kUnlocksChanged:
        m_pHud->m_bUnlocksChanged = true;
        break;
    case msgUI::kUserSignedIn:
    case msgUI::kUserSignedOut:
        Message_ReadArguments(message, "i", &argument);
        SignInChanged(argument);
        break;
    case msgUI::kSaveGameLoaded:
        Message_ReadArguments(message, "i", &argument);
        m_pHud->ShowControllerOptions(argument);
        if (argument == g_pInputDataMgr->m_activeIndex) {
            m_bMustAskToContinue = true;
        }
        break;
    case msgUI::kProfileLoaded:
        Message_ReadArguments(message, "i", &argument);
        m_gamers[argument].m_bLoaded = true;
        break;
    case msgUI::kJoinFromHudRequested:
        if (!m_bPastStart) {
            m_bPastStart = true;
            UpdateSaveFile();
        }
        break;
    default:
        break;
    }

    if (!IsVisible()) {
        return;
    }
    switch (message->m_id) {
    case msgGame::kPlayerVarChanged: {
        const int slot = GetPlayer(message);
        Message_ReadArguments(message, "i", &argument);
        m_pHud->ShowVariations(slot, argument);
        break;
    }
    case msgGame::kLoadPlayerDone:
        m_framesStalled[GetPlayer(message)] = 0;
        break;
    case msgPlyr::kEmoteAnimDone: {
        const int slot = GetPlayer(message);
        if (IsPlayerStreamReady(GetPlayerManager(), slot, kLoadedStream) && m_framesStalled[slot] != 0) {
            PlayCharacterClip(slot, true);
        }
        break;
    }
    case msgUI::kVibChangedInHUD:
        Message_ReadArguments(message, "i", &argument);
        m_pHud->ShowVibration(argument);
        break;
    default:
        break;
    }
}

/** Makes the match one for two players, the second one at this controller. */
void pongFrontendContext::SetJoiningPlayer(int32_t controller) {
    rage_debugLog("Challenger, player[%d], controller[%d]", 1, controller);
    FlashLock lock(m_pHud);
    const rage::swfVALUE value(controller);
    m_pHud->GetFlashContext()->SetArrayElement("GLOBAL_CONTROLLER", 1, value);
    m_pHud->GetFlashContext()->SetInt("newPlayerJoins", 1);
    m_pHud->GetFlashContext()->SetInt("GLOBAL_GAME_TYPE", gdGameData::GAME_EXHIBITION_TWO_PLAYERS);
    m_pHud->m_controllers[1] = controller;
}

/** The profile is loaded at once in the menus, else when they are entered again. */
void pongFrontendContext::SignInChanged(int32_t controller) {
    if (controller < 0 || controller >= kControllerCount) {
        return;
    }
    if (g_pShell->m_bClearColor && m_bPastStart && !g_pGameData->IsInOnlineSession()) {
        g_pSaveFile->SetRequest(controller, pongSaveFile::REQUEST_LOAD);
    } else {
        m_gamers[controller].m_bMustLoad = true;
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Clips of the characters
// ─────────────────────────────────────────────────────────────────────────────

/** pongFrontendContext::GetClipStartTime @ 0x8230F290 | size: 0x178 */
float pongFrontendContext::GetClipStartTime(int slot) {
    const int other = 1 - slot;
    if (!IsPlayerStreamReady(GetPlayerManager(), other, kLoadedStream) || m_framesStalled[other] == 0 ||
        strcmp(m_clipNames[slot], m_clipNames[other]) != 0) {
        return 0.0f;
    }
    // Both play the same clip: this one is half of it ahead of the other.
    const pongPlayer* const animations = GetAnimations(GetSlotPlayer(other));
    float time, duration;
    if (!animations->IsCreatureStateReady() ||
        !reinterpret_cast<const pcrEmoteBlender*>(animations->m_pCreatureState)->GetTime(&time, &duration)) {
        return 0.0f;
    }
    return WrapValueInRange(duration * 0.5f + time, 0.0f, duration);
}

/** pongFrontendContext::PlayCharacterClip @ 0x8230F408 | size: 0x368 */
void pongFrontendContext::PlayCharacterClip(int slot, bool isRepeat) {
    CreatureAnimationRequest& request = g_creatureAnimationRequests[slot];
    for (int row = 0; row < 3; ++row) {
        for (int column = 0; column < 4; ++column) {
            request.m_matrix[row][column] = row == column ? 1.0f : 0.0f;
        }
    }
    memcpy(request.m_matrix[3], m_pHud->m_positions[slot], sizeof(request.m_matrix[3]));

    const gdCrData* const creature = GetSlotCreature(slot);
    const char* clip = creature->m_feIdleAnim;
    if (m_clips[slot] == CLIP_READY) {
        clip = creature->m_feReadyAnim;
    } else if (m_clips[slot] != CLIP_IDLE) {
        rage_debugLog("unhandled player confirm state: %d", m_clips[slot]);
    }
    char* const name = m_clipNames[slot];
    size_t length = 0;
    for (; length < sizeof(m_clipNames[slot]) - 1 && clip[length] != '\0'; ++length) {
        name[length] = clip[length];
    }
    name[length] = '\0';
    request.m_clipName = name;
    request.m_startTime = isRepeat ? 0.0f : GetClipStartTime(slot);

    int32_t isFirst = isRepeat ? 0 : 1;
    PostGameMessage(msgCS::kPlyrStartAnim, PlayerTargets(slot), 1, &isFirst);
    m_framesStalled[slot] = isRepeat ? GetCharacterStall() : 1;
    if (isRepeat) {
        return;
    }

    // A locked character looks different.
    const int controller = g_pInputDataMgr->m_activeIndex;
    const bool isForAll = m_playersShown == 2 || static_cast<uint32_t>(controller) >= static_cast<uint32_t>(kControllerCount);
    const char* const character = creature->m_modelNames[0][0];
    const bool isLocked = isForAll ? g_pUnlockMgr->IsLockedForAll(UNLOCK_GROUP_CHARACTERS, character)
                                   : g_pUnlockMgr->IsLocked(controller, UNLOCK_GROUP_CHARACTERS, character);
    PlayerView* const player = GetSlotPlayer(slot);
    if (player->m_pUnk1C4 != nullptr) {
        player->m_pUnk1C4->m_unkD5 = isLocked;
    }
    if (player->m_pUnk30 != nullptr) {
        player->m_pUnk30->m_unk121 = isLocked;
    }
}
