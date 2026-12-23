/**
 * hud_loading.cpp — the loading screens
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The pages for tournaments are in hud_loading_pages.cpp, the things to look
 * at while the game loads in hud_loading_panels.cpp.
 */

#include "hud_loading.hpp"

#include <algorithm>
#include <cstdio>

#include "game/data/gd_char_data.hpp"
#include "game/data/gd_cr_data.hpp"
#include "game/data/gd_game_data.hpp"
#include "game/data/gd_level_data.hpp"
#include "game/data/gd_options_data.hpp"
#include "game/data/gd_unlock_internal.hpp"
#include "game/data/gd_vibration_data.hpp"
#include "game/drill/help_tips.hpp"
#include "game/audio/pong_audio_manager.hpp"
#include "game/audio/pong_audio_tuning.hpp"
#include "game/match/pong_context.hpp"
#include "game/screen_transition.hpp"
#include "graphics/gamma_control.hpp"
#include "graphics/grc_device.hpp"
#include "graphics/grc_tiling.hpp"
#include "hud_internal.hpp"
#include "portraits.hpp"
#include "rage/swf_internal.hpp"

extern void* g_pAudioManager;                   // @ 0x82606410
extern uint32_t g_phFrameIndex;                 // @ 0x826065DC  the frame that is being filled
extern "C" uint32_t g_phFrameCounter;           // @ 0x825C4898  the frame that is being drawn
extern void* g_renderContext;                   // @ 0x826063D4  the pongPostEffects
extern int g_loadingScreenVersion;              // @ 0x8260651C  "LoadingScreen" in versions.xml
extern "C" uint32_t sysThread_WaitTimeout(void* handle, int timeout) __asm__("_sysThread_WaitTimeout");  // @ 0x8242C3B8
extern "C" void pg_SleepYield(int milliseconds);                    // @ 0x82566C80
extern "C" void SinglesNetworkClient_TickAll();                     // @ 0x8221EFB8
extern "C" void phMaterialMgrImpl_UpdateActive(void* contexts);     // @ 0x8222AE20  updates the overlays
extern void ControllerRecords_Update(ControllerRecords* records);   // @ 0x821E0B00
extern void rage_debugLog(const void* format, ...);     // @ 0x8240E6D0, no-op in the shipped game
extern void PostGameMessage(int messageId, int targets, int count, void* arguments);    // @ 0x8225E6E0

/** Darkens the kept frame by `amount`. Textures are drawn on it first if there are any. @ 0x82140F08 */
extern void hudFlashBase_0F08_g(void* postEffects, int unused, float amount, float textureAlpha,
                                void* unkTexture1, void* unkTexture2);

extern "C" void rage_render_default(void);      // @ 0x822C08D8

/** Members of the render state object at 0x826063C8. */
struct RenderStateView {
    void* m_unk00[3];                   // +0x00
    pongGammaControl* m_pGammaControl;  // +0x0C
};
extern void* g_phShadowState;                   // @ 0x826063C8

/** The member of pongPostEffects with the picture that is drawn so far. */
struct PostEffectsView {
    uint8_t m_unk00[0x6C];
    grcRenderTarget* m_pPicture;        // +0x6C
};

namespace {

const int kMessageLocalPlayerReady = 0x817;
const uint32_t kBlack = 0xFF000000;
const float kPercent = 0.01f;           // @ 0x825C8078, a writable global in the original
const float kMostPasses = 3.0f;         // @ 0x825C2EA0, a writable global in the original

float Saturate(float value) {
    return std::min(std::max(value, 0.0f), 1.0f);
}

bool IsSignalled(void* event) {
    return sysThread_WaitTimeout(event, 0) == 0;
}

/** A number that the gamer's console tells others; 1 and 2 are for gamers who are signed in. */
bool HasNetworkState(LiveManagerUnlocks::Gamer* gamer, int32_t state) {
    const int kStateBit = 38;
    const int kStateBits = 3;
    rage::netBitBuffer& data = gamer->m_netData;
    const int32_t readBit = data.m_readBit;
    int32_t value;
    data.m_readBit = kStateBit;
    data.ReadS32(&value, kStateBits);
    data.m_readBit = readBit;
    return value == state;
}

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// hudLoadingScreen
// ─────────────────────────────────────────────────────────────────────────────

/** hudLoadingScreen::hudLoadingScreen @ 0x8231B2C0 | size: 0x178 */
hudLoadingScreen::hudLoadingScreen() {
    m_activePanel = PANEL_NONE;
    m_bFirstEnter = true;
    m_pCharacterNames = nullptr;
    m_characterNameCount = 0;
    m_characterNameCapacity = 0;
    m_unk08 = 1.0f;
    m_bDrawPortraits = false;
    m_bReadyToContinue = false;
    m_tip = -1;
    m_bReadyPosted = false;
    m_pPanels[PANEL_TIPS] = new interactiveTips;
    m_pPanels[PANEL_UNLOCKS] = new interactiveUnlocks;
    m_pPanels[PANEL_STATS] = new interactiveStats;
    for (interactiveState* panel : m_pPanels) {
        panel->SetScreen(this);
    }
}

/** hudLoadingScreen::~hudLoadingScreen @ 0x8231B438 (scalar deleting wrapper at 0x8231E6E0) */
hudLoadingScreen::~hudLoadingScreen() {
    delete m_pMovieInfo;
    for (interactiveState*& panel : m_pPanels) {
        delete panel;
        panel = nullptr;
    }
    if (m_characterNameCapacity != 0) {
        delete[] m_pCharacterNames;
    }
}

/** hudLoadingScreen::LoadMovie @ 0x8231B5B0 | size: 0x118 */
void hudLoadingScreen::LoadMovie(const char* name) {
    m_pMovieInfo = new FlashMovieInfo(name, 2000, 0x1400);
    m_pMovieInfo->m_eventCount = 200;
    m_pMovieInfo->m_objectCount = 800;
    Load(g_loadingScreenVersion + 50);

    const uint32_t nameCount = g_pCharDataMgr->m_count + 1;
    m_characterNameCapacity = static_cast<uint16_t>(nameCount);
    m_pCharacterNames = nameCount != 0 ? new char[nameCount][kTextSize] : nullptr;
}

void hudLoadingScreen::ResetPortraits() {
    for (PortraitState& portrait : m_portraits) {
        portrait = {};
    }
}

void hudLoadingScreen::SetLoadingType(int type) {
    GetFlashContext()->SetInt("LOADING_TYPE", type);
}

/** hudLoadingScreen::OnEnter @ 0x8231B6C8 | size: 0x690 */
void hudLoadingScreen::OnEnter() {
    m_bDrawPortraits = false;
    m_activePanel = PANEL_NONE;
    ResetPortraits();
    m_bReadyToContinue = false;
    m_bReadyPosted = false;
    m_phase = PHASE_LOADING;
    m_tip = -1;
    hudFlashBase::AdvanceOneFrame();

    {
        FlashLock lock(this);
        rage::swfCONTEXT* const movie = GetFlashContext();
        if (m_bFirstEnter) {
            m_bFirstEnter = false;
            movie->SetInt("aspect", GetMovieAspect());
            EnableControllers();
            LoadTexts();

            for (int i = 0; i < g_pCharDataMgr->m_count; ++i) {
                const gdCharData* const character = g_pCharDataMgr->m_ppCharacters[i];
                for (int j = 0; j < gdCharData::SKILL_COUNT; ++j) {
                    movie->SetArrayElement("characterStats", i, j, rage::swfVALUE(character->m_menuSkills[j]));
                }
            }
        }

        m_hUpdateAudio = CreateManualResetEvent();
        m_hPortraitsLoaded = CreateManualResetEvent();
        m_unk70 = false;

        const int character1 = g_pGameData->m_players[0].m_character;
        const int character2 = g_pGameData->m_players[1].m_character;
        movie->SetInt("currentCharacterSelection", character1);
        movie->SetInt("currentCharacter2Selection", character2);
        SetLocalizedText(movie, "t_loading", "stxt_loading", m_loadingText);

        char stringId[0x40];
        snprintf(stringId, sizeof(stringId), "name_%s", g_pCharDataMgr->m_ppCharacters[character1]->m_pCreature->m_modelNames[0][0]);
        CopyLocalizedText(stringId, m_player1Name, sizeof(m_player1Name));
        snprintf(stringId, sizeof(stringId), "name_%s", g_pCharDataMgr->m_ppCharacters[character2]->m_pCreature->m_modelNames[0][0]);
        CopyLocalizedText(stringId, m_player2Name, sizeof(m_player2Name));
        movie->SetString("p0Name", m_player1Name);
        movie->SetString("p1Name", m_player2Name);

        movie->SetInt("currentLevelSelection", g_pGameData->m_level);
        snprintf(stringId, sizeof(stringId), "level_name_%s", g_pLevelDataManager->GetLevel(g_pGameData->m_level)->m_pName);
        SetLocalizedText(movie, "stadiumName1", stringId, m_levelName);

        CopyLocalizedText("match_info", m_matchInfo, sizeof(m_matchInfo));
        switch (g_pGameData->m_gameType) {
        case 1:
        case 2:
            SetLoadingType(0);
            break;
        case 3:
            SetUpTournament();
            break;
        case 4:
            SetLoadingType(1);
            break;
        case 5:
            SetUpRoundRobin();
            break;
        }
        movie->SetString("t_match_info", m_matchInfo);
        movie->SetInt("enableContinuePrompt", g_pGameData->IsOnlineMatch() ? 0 : 1);

        for (int i = 0; i < gdGameData::kMaxPlayers; ++i) {
            const int controller = g_pInputDataMgr->m_playerControllers[i];
            LiveManagerUnlocks::Gamer* const gamer = controller >= 0 && controller < kControllerCount
                                                         ? &g_pLiveManager->m_gamers[controller]
                                                         : nullptr;
            const bool isHuman = g_pGameData->m_controlModes[i] == gdGameData::CONTROL_HUMAN;
            const bool isPresent = isHuman || (gamer != nullptr && (HasNetworkState(gamer, 2) || HasNetworkState(gamer, 1)));
            movie->SetArrayElement("GLOBAL_CONTROLLER", i, rage::swfVALUE(isPresent ? controller : -1));
        }
        movie->SetInt("restartMe", 1);
    }
    hudFlashBase::AdvanceOneFrame();
}

/** hudLoadingScreen::LoadTexts @ 0x8231BD58 | size: 0x6B8 */
void hudLoadingScreen::LoadTexts() {
    rage::swfCONTEXT* const movie = GetFlashContext();
    SetLocalizedText(movie, "t_tournament_progression", "stxt_tournament_progression", m_progressionText);
    SetLocalizedText(movie, "t_continue", "stxt_continue", m_continueText);
    SetLocalizedText(movie, "t_controls", "stxt_loading_controls", m_controlsText);
    SetLocalizedText(movie, "t_current_standings", "stxt_roundrobin_current_standings", m_standingsText);
    SetLocalizedText(movie, "t_vs", "stxt_roundrobin_vs", m_versusText);
    SetLocalizedText(movie, "t_gamer_tag", "stxt_roundrobin_gamer_tag", m_gamerTagText);
    SetLocalizedText(movie, "t_wins", "stxt_roundrobin_wins", m_winsText);
    SetLocalizedText(movie, "t_losses", "stxt_roundrobin_losses", m_lossesText);
    SetLocalizedText(movie, "t_ties", "stxt_roundrobin_ties", m_tiesText);
    SetLocalizedText(movie, "t_rank", "stxt_rank", m_rankText);
    CopyLocalizedText("stxt_final", m_finalText, sizeof(m_finalText));
    GetFlashContext()->SetString("t_final", m_finalText);
    SetLocalizedText(movie, "t_prompt_stats", "stxt_load_stats", m_statsPrompt);
    SetLocalizedText(movie, "t_prompt_unlockables", "stxt_load_unlocked_items", m_unlocksPrompt);
    SetLocalizedText(movie, "t_prompt_helptips", "stxt_load_help_tips", m_tipsPrompt);
    movie->SetString("t_help_tips", m_tipsPrompt);
    SetLocalizedText(movie, "t_prompt_controller", "stxt_load_controller", m_controllerPrompt);
    SetLocalizedText(movie, "t_prompt_back", "stxt_t_back", m_backPrompt);
    SetLocalizedText(movie, "t_prompt_nextprofile", "stxt_list_next", m_nextProfilePrompt);
    SetLocalizedText(movie, "t_prompt_prevprofile", "stxt_list_prev", m_previousProfilePrompt);
    SetLocalizedText(movie, "t_prompt_nexttips", "prompt_YES_11", m_nextTipPrompt);
    SetLocalizedText(movie, "t_prompt_prevtips", "prompt_CANCEL_11", m_previousTipPrompt);
    CopyLocalizedText("stxt_power", m_powerText, sizeof(m_powerText));
    GetFlashContext()->SetString("t_power", m_powerText);
    CopyLocalizedText("stxt_speed", m_speedText, sizeof(m_speedText));
    GetFlashContext()->SetString("t_speed", m_speedText);
    CopyLocalizedText("stxt_accuracy", m_accuracyText, sizeof(m_accuracyText));
    GetFlashContext()->SetString("t_accuracy", m_accuracyText);
    CopyLocalizedText("stxt_spin", m_spinText, sizeof(m_spinText));
    GetFlashContext()->SetString("t_spin", m_spinText);

    char stringId[0x20];
    const rage::swfVALUE* const names = movie->FindVariable("charNames");
    const int characterCount = g_pCharDataMgr->m_count;
    for (int i = 0; i <= characterCount; ++i) {
        snprintf(stringId, sizeof(stringId), "name_%s",
                 i < characterCount ? g_pCharDataMgr->m_ppCharacters[i]->m_pCreature->m_modelNames[0][0] : "random");
        char* const name = m_pCharacterNames[m_characterNameCount++];
        CopyLocalizedText(stringId, name, kTextSize);
        rage::swfVALUE value;
        value.m_string = name;
        value.m_type = rage::SWF_VALUE_STRING;
        SetElement(*names, i, value);
    }

    for (int i = 0; i < kRankCount; ++i) {
        snprintf(stringId, sizeof(stringId), "stxt_rank_%d", i + 1);
        CopyLocalizedText(stringId, m_rankNames[i], kTextSize);
    }
}

/** hudLoadingScreen::UpdatePortraits @ 0x8231C410 | size: 0x1E0 */
void hudLoadingScreen::UpdatePortraits() {
    PortraitState& state = m_portraits[g_phFrameIndex];
    state.m_bVisible = false;
    if (g_pScreenTransitions->IsRunning()) {
        return;
    }
    FlashLock lock(this);
    const rage::swfVALUE* const portraits = GetFlashContext()->FindVariable("portraits");
    rage::swfVALUE value;
    value.m_type = rage::SWF_VALUE_UNDEFINED;
    GetElement(*portraits, 0, value);
    state.m_darkness = Saturate(value.ToFloat() * kPercent);
    GetElement(*portraits, 1, value);
    state.m_blend = Saturate(value.ToFloat() * kPercent);
    GetElement(*portraits, 2, value);
    state.m_slot = value.ToInt();
    GetElement(*portraits, 3, value);
    state.m_index = value.ToInt();
    GetElement(*portraits, 4, value);
    state.m_otherSlot = value.ToInt();
    GetElement(*portraits, 5, value);
    state.m_otherIndex = value.ToInt();
    state.m_bVisible = true;
}

/** hudLoadingScreen::DrawPortraits @ 0x8231C5F0 | size: 0x158 */
void hudLoadingScreen::DrawPortraits() {
    const PortraitState& state = m_portraits[g_phFrameCounter];
    if (g_pScreenTransitions->IsRunning() || !state.m_bVisible) {
        return;
    }
    const PortraitManager* const portraits = g_pPortraits;
    grcTexture* other = nullptr;
    if (state.m_blend < 1.0f && state.m_otherSlot > -1) {
        other = portraits->GetTexture(state.m_otherSlot, state.m_otherIndex);
    }
    grcTexture* const texture = portraits->GetTexture(state.m_slot, state.m_index);
    hudFlashBase_0F08_g(g_renderContext, 0, 0.0f, state.m_blend, other, texture);

    // Up to three passes make the picture darker and darker.
    for (float darkness = state.m_darkness * kMostPasses; darkness > 0.0f; darkness -= 1.0f) {
        grcDevice_CopySurfaces(static_cast<PostEffectsView*>(g_renderContext)->m_pPicture, nullptr);
        hudFlashBase_0F08_g(g_renderContext, 0, Saturate(darkness), 0.0f, nullptr, nullptr);
    }
}

/** hudLoadingScreen::Update @ 0x8231C748 | size: 0x270 */
void hudLoadingScreen::Update() {
    UpdatePortraits();
    Advance(kFrameSeconds);
    UpdateControllerScreen();

    FlashLock lock(this);
    rage::swfCONTEXT* const movie = GetFlashContext();
    switch (m_phase) {
    case PHASE_LOADING: {
        int32_t isLeaving = 0;
        movie->ReadInt("StartUnLoadMovie", &isLeaving);
        if (isLeaving > 0) {
            m_phase = PHASE_CLOSING_PANEL;
            if (m_activePanel != PANEL_NONE) {
                m_pPanels[m_activePanel]->Close();
            }
        }
        break;
    }
    case PHASE_CLOSING_PANEL:
        if (m_activePanel == PANEL_NONE) {
            movie->SetInt("interactiveDone", 1);
            m_phase = PHASE_LEAVING;
        }
        break;
    case PHASE_LEAVING: {
        int32_t isDone = 0;
        movie->ReadInt("loadTransitionDone", &isDone);
        if (isDone > 0) {
            m_phase = PHASE_FINISHED;
        }
        break;
    }
    default:
        break;
    }

    if (g_pShell->_unk00C == GAME_STATE_LOADING) {
        UpdatePanels();
    }

    if (g_pGameData->m_bQuitRequested) {
        rage_debugLog("enableContinuePrompt = false");
        movie->SetInt("enableContinuePrompt", 0);
    } else if (!m_bReadyToContinue) {
        int32_t isReady;
        movie->ReadInt("ReadyToContinue", &isReady);
        if (isReady > 0) {
            m_bReadyToContinue = true;
            PostReady(false);

            const gdVibEffect* const effect = g_pVibMgr->FindEffect("LoadFinished");
            for (int i = 0; i < gdGameData::kMaxPlayers; ++i) {
                if (g_pGameData->m_controlModes[i] == gdGameData::CONTROL_HUMAN) {
                    g_pVibMgr->Start(g_pInputDataMgr->m_playerControllers[i], effect);
                }
            }
        }
    }
}

/** hudLoadingScreen::Draw @ 0x8231C9B8 | size: 0x68 */
void hudLoadingScreen::Draw() {
    if (interactiveState* const panel = GetActivePanel()) {
        panel->Draw();
    }
    hudFlashBase::Draw();
}

/** hudLoadingScreen::Draw @ 0x8231E9E0 | size: 0x40 */
void hudLoadingScreen::Draw(int pass) {
    (void)pass;
    DrawPortraits();
    hudFlashBase::Draw(0);
}

/** hudLoadingScreen::RunFrame @ 0x8231CA20 | size: 0x38 */
void hudLoadingScreen::RunFrame() {
    UpdateThread();
    DrawThread();
}

/** hudLoadingScreen::UpdateThread @ 0x8231CA58 | size: 0x120 */
void hudLoadingScreen::UpdateThread() {
    g_pScreenTransitions->Update();
    if (IsSignalled(m_hUpdateAudio)) {
        static_cast<pongAudioManager*>(g_pAudioManager)->Update();
    }
    SinglesNetworkClient_TickAll();
    ControllerRecords_Update(g_pInputDataMgr);
    {
        FlashLock lock(this);
        g_pSwfInput->Update();
    }
    if (!m_bDrawPortraits) {
        m_bDrawPortraits = IsSignalled(m_hPortraitsLoaded);
    }
    if (m_bDrawPortraits) {
        UpdatePortraits();
    }
    hudFlashBase::Advance(1.0f / g_pShell->m_fRefreshRate);
    UpdateControllerScreen();
    UpdatePanels();
    phMaterialMgrImpl_UpdateActive(GetContextManager());
}

/** hudLoadingScreen::DrawThread @ 0x8231CB78 | size: 0xE0 */
void hudLoadingScreen::DrawThread() {
    rage_render_default();
    grcDevice_BeginFrame();
    static_cast<RenderStateView*>(g_phShadowState)->m_pGammaControl->Update();
    grcClear(true, kBlack, true, 1.0f, 0);
    if (m_bDrawPortraits) {
        DrawPortraits();
    }
    hudFlashBase::Draw(0);
    if (interactiveState* const panel = GetActivePanel()) {
        panel->Draw();
    }
    GetContextManager()->DrawOverlays();
    g_pScreenTransitions->Draw();
    grcDevice_EndFrame(nullptr);
}

/** hudLoadingScreen::OnLoadComplete @ 0x8231CC58 | size: 0xC4 */
void hudLoadingScreen::OnLoadComplete() {
    {
        FlashLock lock(this);
        rage::swfCONTEXT* movie = GetFlashContext();
        movie->SetInt("loadDone", 1);

        if (!g_pGameData->IsOnlineMatch()) {
            SetLocalizedText(movie, "t_loading", "stxt_load_complete", m_loadingText);
        }
    }
    sysIpcHandle_Close(m_hUpdateAudio);
    sysIpcHandle_Close(m_hPortraitsLoaded);
}

/** hudLoadingScreen::IsFinished @ 0x8231CD20 | size: 0x1C */
bool hudLoadingScreen::IsFinished() {
    return m_phase == PHASE_FINISHED;
}

/** hudLoadingScreen::CloseTips @ 0x8231CD40 | size: 0x1C */
void hudLoadingScreen::CloseTips() {
    if (m_activePanel == PANEL_TIPS) {
        static_cast<interactiveTips*>(m_pPanels[PANEL_TIPS])->m_bClose = true;
    }
}

/** hudLoadingScreen::IsReadyToContinue @ 0x8231B2B8 | size: 0x8 */
bool hudLoadingScreen::IsReadyToContinue() {
    return m_bReadyToContinue;
}

/** hudLoadingScreen::PostReady @ 0x8231DEE8 | size: 0x78 */
void hudLoadingScreen::PostReady(bool wait) {
    if (m_bReadyPosted) {
        return;
    }
    PostGameMessage(kMessageLocalPlayerReady, 0x40, 0, nullptr);
    if (wait) {
        pg_SleepYield(g_pAudioTuning->m_loadFinishedDelay);
    }
    m_bReadyPosted = true;
}

/** hudLoadingScreen::UpdatePanels @ 0x8231DC58 | size: 0x290 */
void hudLoadingScreen::UpdatePanels() {
    if (interactiveState* const panel = GetActivePanel()) {
        panel->Update();
        if (m_pPanels[m_activePanel]->IsFinished()) {
            m_pPanels[m_activePanel]->Leave();
            m_activePanel = PANEL_NONE;
            FlashLock lock(this);
            GetFlashContext()->SetInt("interactiveDone", 1);
        }
        return;
    }
    if (m_phase != PHASE_LOADING) {
        return;
    }

    FlashLock lock(this);
    rage::swfCONTEXT* const movie = GetFlashContext();
    int32_t value;
    movie->ReadInt("current_info_state", &value);
    switch (value) {
    case 3:
        m_activePanel = PANEL_UNLOCKS;
        break;
    case 4:
        m_activePanel = PANEL_STATS;
        break;
    default:
        m_activePanel = PANEL_NONE;
        break;
    }

    if (m_activePanel != PANEL_NONE) {
        movie->ReadInt("activeUser", &value);
        const int controller = value;
        if (controller >= 0 && controller < kControllerCount) {
            m_pPanels[m_activePanel]->Enter(controller);
            rage_debugLog("User[ %d ] is entering interactive loading screen state[ %d ]", controller, m_activePanel);
        }
        return;
    }

    movie->ReadInt("tip_action", &value);
    const int step = value;
    if (step != 0) {
        movie->SetInt("tip_action", 0);
        m_tip = g_pHelpTipsManager->FindReviewable(m_tip, step, true);
        char stringId[0x10];
        snprintf(stringId, sizeof(stringId), "dialog_%d", g_pHelpTipsManager->m_tips[m_tip]->GetDialogId());
        SetLocalizedText(movie, "t_tip", stringId, m_tipText);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// hudTrainingLoadScreen
// ─────────────────────────────────────────────────────────────────────────────

/** hudTrainingLoadScreen::LoadMovie @ 0x8231ECA8 | size: 0xC8 */
void hudTrainingLoadScreen::LoadMovie(const char* name) {
    m_pMovieInfo = new FlashMovieInfo(name, 1000, 0x1400);
    m_pMovieInfo->m_eventCount = 200;
    m_pMovieInfo->m_objectCount = 200;
    Load(g_loadingScreenVersion + 50);
}

/** hudTrainingLoadScreen::OnEnter @ 0x8231E730 | size: 0x260 */
void hudTrainingLoadScreen::OnEnter() {
    m_bDrawPortraits = false;
    ResetPortraits();
    m_hUpdateAudio = CreateManualResetEvent();
    m_hPortraitsLoaded = CreateManualResetEvent();
    hudFlashBase::AdvanceOneFrame();

    FlashLock lock(this);
    // The first event is lost.
    m_hUpdateAudio = CreateManualResetEvent();
    m_unk70 = false;
    m_bReadyPosted = false;

    rage::swfCONTEXT* const movie = GetFlashContext();
    if (m_bFirstEnter) {
        m_bFirstEnter = false;
        SetLocalizedText(movie, "t_training_mode", "stxt_training_mode", m_modeText);
        SetLocalizedText(movie, "t_training_text", "stxt_training_mode_txt", m_descriptionText);
        SetLocalizedText(movie, "t_loading", "stxt_training_mode_loading", m_trainingLoadingText);
        SetLocalizedText(movie, "t_training_level", "stxt_un_japan", m_trainingLevelText);
        movie->SetInt("lang", g_pOptionsData->m_values.m_language);
        movie->SetInt("aspect", GetMovieAspect());
    }
    movie->SetInt("resetLoad", 1);
}

/** hudTrainingLoadScreen::Update @ 0x8231E990 | size: 0x50 */
void hudTrainingLoadScreen::Update() {
    UpdatePortraits();
    Advance(kFrameSeconds);
}

/** hudTrainingLoadScreen::RunFrame @ 0x8231EA20 | size: 0x98 */
void hudTrainingLoadScreen::RunFrame() {
    UpdateThread();
    rage_render_default();
    grcDevice_BeginFrame();
    grcClear(true, kBlack, true, 1.0f, 0);
    if (m_bDrawPortraits) {
        DrawPortraits();
    }
    hudFlashBase::Draw(0);
    g_pScreenTransitions->Draw();
    grcDevice_EndFrame(nullptr);
}

/** hudTrainingLoadScreen::UpdateThread @ 0x8231EAB8 | size: 0xF8 */
void hudTrainingLoadScreen::UpdateThread() {
    g_pScreenTransitions->Update();
    if (IsSignalled(m_hUpdateAudio)) {
        static_cast<pongAudioManager*>(g_pAudioManager)->Update();
    }
    SinglesNetworkClient_TickAll();
    {
        FlashLock lock(this);
        g_pSwfInput->Update();
    }
    if (!m_bDrawPortraits) {
        m_bDrawPortraits = IsSignalled(m_hPortraitsLoaded);
    }
    if (m_bDrawPortraits) {
        UpdatePortraits();
    }
    hudFlashBase::Advance(1.0f / g_pShell->m_fRefreshRate);
}

/** hudTrainingLoadScreen::OnLoadComplete @ 0x8231EBB0 | size: 0x88 */
void hudTrainingLoadScreen::OnLoadComplete() {
    {
        FlashLock lock(this);
        GetFlashContext()->SetInt("loadDone", 1);
    }
    sysIpcHandle_Close(m_hUpdateAudio);
    sysIpcHandle_Close(m_hPortraitsLoaded);
}

/** hudTrainingLoadScreen::IsFinished @ 0x8231EC38 | size: 0x70 */
bool hudTrainingLoadScreen::IsFinished() {
    int isDone = 0;
    {
        FlashLock lock(this);
        if (const rage::swfVALUE* const variable = GetFlashContext()->FindVariable("transitionOutDone")) {
            isDone = variable->ToInt();
        }
    }
    return isDone > 0;
}
