/**
 * hud_pause.cpp — menu of a paused match
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The movie runs the menu itself. It tells the game about the gamer's choices
 * through its variables, which Update reads.
 */

#include "hud_pause.hpp"

#include "hud_internal.hpp"

#include "game/data/gd_game_data.hpp"
#include "game/data/gd_options_data.hpp"
#include "game/data/gd_vibration_data.hpp"
#include "game/drill/help_tips.hpp"
#include "game/match/match_score.hpp"
#include "game/match/pong_overlays.hpp"
#include "game/screen_capture.hpp"
#include "game/screen_transition.hpp"

extern void* g_pMatchData;                      // @ 0x825EAB2C  the MatchScore
extern void* g_pLiveManager;                    // @ 0x8271A7B0
extern "C" float g_cm_frameTime;                // @ 0x825CAEC0
extern "C" int32_t lbl_825C9A2C;                // @ 0x825C9A2C  2 while a match is watched
extern const char* g_optionForceSpectator[4];   // @ 0x825D1768  the option "forcespectator"; +0x04 is its value

extern void PostGameMessage(int messageId, int targets, int count, void* arguments);    // @ 0x8225E6E0
extern bool pongLiveManager_2BA8(void* manager);                // @ 0x823B2BA8  the gamer only watches
extern "C" uint32_t util_CF10(void* manager);                   // @ 0x823ACF10  the match counts for the ranking
/** Changes the use of the buttons of a player during a match. @ 0x821C9C60 */
extern void pongPlayer_9C60_g(void* gameData, int player, uint32_t controllerConfig);

float g_timeUntilResume = 0.0f;         // @ 0x825D08C8

namespace {

const float kResumeDelay = 5.0f;        // seconds until an online match goes on by itself
const float kSortKey = 4.0f;            // @ 0x825C90BC, a writable global in the original

const int kDefaultBrightness = 5;
const float kBrightnessStep = 0.1f;

enum Message {
    MESSAGE_QUIT_MATCH = 0x860,
    MESSAGE_QUIT_SPECTATOR = 0x861,
};
const int kMessageTargets = 0x40;

/** The movie's "playerSelection". */
enum Selection { SELECTION_NONE = -1, SELECTION_RESUME = 0, SELECTION_QUIT = 1 };

/** How the dialog of a help tip was left, see dialogManager::m_unk0C. */
enum DialogAnswer { ANSWER_NEXT = 1, ANSWER_PREVIOUS = 3 };

bool IsWatching() {
    return lbl_825C9A2C == 2 || g_optionForceSpectator[1] != nullptr;
}

const char* GetQuitMessage() {
    if (!g_pGameData->IsOnlineMatch()) {
        return "stxt_quitMessage";
    }
    if (pongLiveManager_2BA8(g_pLiveManager)) {
        return "stxt_quitMessageSpectator";
    }
    return static_cast<uint8_t>(util_CF10(g_pLiveManager)) != 0 ? "stxt_quitMessageOnlineRanked"
                                                               : "stxt_quitMessageOnlineStandard";
}

/** Copies one of the movie's constants to the variable that tells what is paused. */
void SetGameType(rage::swfCONTEXT* movie, const char* constantName) {
    int32_t type = 0;
    movie->ReadInt(constantName, &type);
    movie->SetInt("GLOBAL_GAME_TYPE", type);
}

/** True once after the movie has set a flag. */
bool TakeRequest(rage::swfCONTEXT* movie, const char* name) {
    int32_t request = 0;
    movie->ReadInt(name, &request);
    if (request == 0) {
        return false;
    }
    movie->SetInt(name, 0);
    return true;
}

}  // namespace

/** hudPause::hudPause @ 0x82312B60 | size: 0x108 */
hudPause::hudPause() {
    m_bFirstEntry = true;
    m_unk62 = false;
    m_bVisible = true;
    m_player = -1;
    m_helpTip = 0;
    m_bCoverWithTransition = false;
    m_pMovieInfo = new FlashMovieInfo("pongPause_001", 2000, 0x1400);
    m_pMovieInfo->m_eventCount = 400;
    m_pMovieInfo->m_objectCount = 1000;
    m_unk50 = 100.0f;
    m_page = PAGE_NONE;
    m_previousPage = PAGE_NONE;
}

/** hudPause::~hudPause @ 0x82312CB8 (scalar deleting wrapper at 0x82312C68) */
hudPause::~hudPause() {
    delete m_pMovieInfo;
}

/** hudPause::OnEnter @ 0x82312D28 | size: 0x5C8 */
void hudPause::OnEnter() {
    m_bDone = false;
    g_timeUntilResume = kResumeDelay;
    if (g_pShell->m_bClearStencil != 0) {
        m_bCoverWithTransition = g_pScreenTransitions->IsRunning();
        if (m_bCoverWithTransition) {
            g_pScreenTransitions->CancelNext();
        }
    }
    Advance(kFrameSeconds);

    FlashLock lock(this);
    rage::swfCONTEXT* const movie = GetFlashContext();
    movie->SetInt("aspect", GetMovieAspect());
    movie->SetInt("reset", 1);
    movie->SetInt("onlineSpectate", IsWatching() ? 1 : 0);
    movie->SetInt("ACTIVE_CONTROLLER", GetController());
    if (m_bFirstEntry) {
        m_bFirstEntry = false;
        EnableControllers();
        LoadTexts();
    }
    CopyLocalizedText(GetQuitMessage(), m_quitMessageText, sizeof(m_quitMessageText));
    movie->SetString("t_resume_game", m_resumeGameText);

    bool canRestart = false;
    if (g_pGameData->IsTraining()) {
        SetGameType(movie, "GAME_TYPE_TRAINING");
        movie->SetString("t_resume_game", m_resumeDrillText);
    } else if (g_pGameData->m_gameType == gdGameData::GAME_EXHIBITION_ONE_PLAYER) {
        SetGameType(movie, "GAME_TYPE_EXHIBITION_ONE");
        canRestart = true;
    } else if (g_pGameData->m_gameType == gdGameData::GAME_EXHIBITION_TWO_PLAYERS) {
        SetGameType(movie, "GAME_TYPE_EXHIBITION_TWO");
        canRestart = true;
    } else if (g_pGameData->m_gameType == gdGameData::GAME_TOURNAMENT) {
        SetGameType(movie, "GAME_TYPE_TOURNAMENT");
        canRestart = true;
    } else {
        SetGameType(movie, "GAME_TYPE_ONLINE");
    }

    if (canRestart) {
        // The third list of the main page gets -1 as its last element.
        rage::swfVALUE list;
        movie->FindVariable("LIST_iPAUSE_MAIN")->m_object->GetMember(rage::swfVALUE(2), list);
        rage::swfBASE* const items = list.ToObject();
        rage::swfVALUE length;
        items->GetMember(rage::swfVALUE("length"), length);
        items->SetMember(rage::swfVALUE(length.ToInt() - 1), rage::swfVALUE(-1));
    }
}

/** hudPause::Update @ 0x823132F0 | size: 0x400 */
void hudPause::Update() {
    Advance(kFrameSeconds);
    {
        FlashLock lock(this);
        rage::swfCONTEXT* const movie = GetFlashContext();
        if (g_pGameData->m_bCanResume && g_timeUntilResume > 0.0f) {
            g_timeUntilResume -= g_cm_frameTime;
        }
        if (CanResume()) {
            movie->SetInt("REQUEST_RESUME_GAME", 1);
        }

        m_previousPage = m_page;
        if (const rage::swfVALUE* const page = movie->FindVariable("currState")) {
            m_page = page->ToInt();
        }
        UpdateOptions();

        const rage::swfVALUE* const showHelpTips = movie->FindVariable("showHelpTips");
        if (showHelpTips != nullptr && showHelpTips->ToInt() != 0) {
            movie->SetInt("showHelpTips", 0);
            m_helpTip = g_pHelpTipsManager->FindReviewable(-1, 1, false);
            ShowHelpTip();
        }
        UpdateSelection(movie);
    }
    UpdateControllerScreen();
}

void hudPause::CloseWithTransition() {
    g_pScreenTransitions->Start(pongScrnTransitionMgr::TRANSITION_FREEZE_AND_CROSS_FADE, true);
    g_pScreenCaptureMgr->m_captures[0].m_bCut = true;
}

void hudPause::UpdateSelection(rage::swfCONTEXT* movie) {
    // The original tests an uninitialised stack word when the movie has no such variable.
    int selection = SELECTION_NONE;
    if (const rage::swfVALUE* const variable = movie->FindVariable("playerSelection")) {
        selection = variable->ToInt();
    }
    if (selection == SELECTION_RESUME || selection == SELECTION_QUIT) {
        if (selection == SELECTION_QUIT) {
            g_pGameData->m_quitReason = g_pGameData->IsOnlineMatch() ? 4 : 1;
            PostGameMessage(pongLiveManager_2BA8(g_pLiveManager) ? MESSAGE_QUIT_SPECTATOR : MESSAGE_QUIT_MATCH,
                            kMessageTargets, 0, nullptr);
            g_pGameData->m_bQuitRequested = true;
        }
        if (m_bCoverWithTransition) {
            CloseWithTransition();
        }
        m_bDone = true;
    }

    if (g_pGameData->IsTraining()) {
        if (TakeRequest(movie, "GLOBAL_SHOW_TRAINING_MENU")) {
            g_pGameData->m_bShowTrainingMenu = true;
            m_bDone = true;
        }
        if (TakeRequest(movie, "GLOBAL_RESTART_DRILL")) {
            CloseWithTransition();
            g_pGameData->m_bRestartDrill = true;
            m_bDone = true;
        }
    } else if (g_pGameData->m_gameType == gdGameData::GAME_EXHIBITION_ONE_PLAYER ||
               g_pGameData->m_gameType == gdGameData::GAME_EXHIBITION_TWO_PLAYERS ||
               g_pGameData->m_gameType == gdGameData::GAME_TOURNAMENT) {
        if (TakeRequest(movie, "GLOBAL_RESTART_MATCH")) {
            CloseWithTransition();
            g_pGameData->m_bRestartMatch = true;
            g_pGameData->m_unk1E = true;
            m_bDone = true;
        }
    }
}

/** hudPause::Draw @ 0x82314018 | size: 0x20 */
void hudPause::Draw() {
    if (m_bVisible) {
        m_sortKey = kSortKey;
        hudFlashBase::Draw();
    }
}

/** hudPause::CanResume @ 0x82314F78 | size: 0xE0 */
bool hudPause::CanResume() {
    if (g_pShell->m_bClearStencil == 0 || g_pGameData->m_bQuitRequested) {
        return true;
    }
    if (static_cast<const MatchScore*>(g_pMatchData)->IsMatchOver() &&
        (g_pGameData->m_unk14E || g_pGameData->m_unk154 != 0)) {
        return true;
    }
    return g_pGameData->m_bCanResume && g_timeUntilResume <= 0.0f;
}

/** hudPause::Leave @ 0x82314038 | size: 0x138 */
void hudPause::Leave() {
    {
        FlashLock lock(this);
        GetFlashContext()->SetInt("PauseToggle", -1);
        GetFlashContext()->SetInt("playerSelection", SELECTION_NONE);
    }

    const int controller = GetController();
    const int32_t config = g_pOptionsData->m_profiles[controller].m_controllerConfig;
    const int32_t currentConfig =
        controller > -1 && controller < 4 ? static_cast<int32_t>(g_pInputDataMgr->m_records[controller].m_layout) : -1;
    if (config != currentConfig) {
        pongPlayer_9C60_g(g_pGameData, m_player, config);
    }
    if (!g_pOptionsData->m_values.m_bHelpTips) {
        g_pHelpTipsManager->Retract(controller);
    }
    if (g_pControllerContext->IsOverlayVisible()) {
        g_pControllerContext->Hide();
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Options
// ─────────────────────────────────────────────────────────────────────────────

/** hudPause::HaveOptionsChanged @ 0x823136F0 | size: 0xE8 */
bool hudPause::HaveOptionsChanged() const {
    const gdOptionsValues& options = g_pOptionsData->m_values;
    if (m_gameSelection[OPTION_BRIGHTNESS] != options.m_brightness ||
        m_gameSelection[OPTION_HELP_TIPS] != options.m_bHelpTips ||
        m_gameSelection[OPTION_SINGLE_PLAYER_CAMERA] != options.m_singlePlayerCamera ||
        m_gameSelection[OPTION_MULTI_PLAYER_CAMERA] != options.m_multiPlayerCamera ||
        m_gameSelection[OPTION_INLINE_CAMERA] != options.m_bInlineCamera) {
        return true;
    }
    for (int i = 0; i < gdOptionsValues::VOLUME_COUNT; ++i) {
        if (m_audioSelection[i] != options.m_volumes[i]) {
            return true;
        }
    }
    return m_audioSelection[AUDIO_OPTION_SPEAKERS] != options.m_speakers;
}

/** hudPause::UpdateOptions @ 0x823137D8 | size: 0x5F8 */
void hudPause::UpdateOptions() {
    const int controller = GetController();
    gdOptionsValues& options = g_pOptionsData->m_values;
    gdProfileOptionsValues& profile = g_pOptionsData->m_profiles[controller];
    const int32_t mainPage = g_pGameData->IsTraining() ? PAGE_MAIN_TRAINING : PAGE_MAIN;

    if (m_page == PAGE_OPTIONS && m_previousPage == mainPage) {
        // The options pages open now.
        rage::swfCONTEXT* const movie = GetFlashContext();
        m_gameSelection[OPTION_VIBRATION] = profile.m_bVibration;
        m_gameSelection[OPTION_BRIGHTNESS] = options.m_brightness;
        m_gameSelection[OPTION_HELP_TIPS] = options.m_bHelpTips;
        m_gameSelection[OPTION_SINGLE_PLAYER_CAMERA] = options.m_singlePlayerCamera;
        m_gameSelection[OPTION_MULTI_PLAYER_CAMERA] = options.m_multiPlayerCamera;
        m_gameSelection[OPTION_INLINE_CAMERA] = options.m_bInlineCamera;
        m_gameSelection[OPTION_AUTO_FOCUS] = profile.m_bAutoFocus;
        const rage::swfVALUE& gameSelection = *movie->FindVariable("gameSelection");
        for (int i = 0; i < GAME_OPTION_COUNT; ++i) {
            SetElement(gameSelection, i, rage::swfVALUE(m_gameSelection[i]));
        }

        for (int i = 0; i < gdOptionsValues::VOLUME_COUNT; ++i) {
            m_audioSelection[i] = options.m_volumes[i];
        }
        m_audioSelection[AUDIO_OPTION_SPEAKERS] = options.m_speakers;
        const rage::swfVALUE& audioSelection = *movie->FindVariable("audioSelection");
        for (int i = 0; i < AUDIO_OPTION_COUNT; ++i) {
            SetElement(audioSelection, i, rage::swfVALUE(m_audioSelection[i]));
        }
        m_controllerConfig = profile.m_controllerConfig;
        movie->SetInt("iControllerMenuSel", m_controllerConfig);
        return;
    }
    if (m_page != PAGE_OPTIONS && m_page != 7 && m_page != 2 && m_page != 3) {
        return;
    }

    rage::swfCONTEXT* const movie = GetFlashContext();
    rage::swfVALUE value;
    const rage::swfVALUE& gameSelection = *movie->FindVariable("gameSelection");
    GetElement(gameSelection, OPTION_VIBRATION, value);
    const bool vibration = value.ToInt() > 0;
    if (profile.m_bVibration != vibration) {
        profile.m_bVibration = vibration;
        if (vibration) {
            if (const gdVibEffect* const effect = g_pVibMgr->FindEffect("ConfirmVib")) {
                g_pVibMgr->Start(controller, effect);
            }
        } else {
            g_pVibMgr->m_pVibrators[controller]->Stop();
        }
    }
    GetElement(gameSelection, OPTION_BRIGHTNESS, value);
    options.m_brightness = value.ToInt();
    g_pShell->m_brightness = static_cast<float>(value.ToInt() - kDefaultBrightness) * kBrightnessStep;
    GetElement(gameSelection, OPTION_HELP_TIPS, value);
    options.m_bHelpTips = value.ToInt() > 0;
    GetElement(gameSelection, OPTION_SINGLE_PLAYER_CAMERA, value);
    options.m_singlePlayerCamera = value.ToInt();
    GetElement(gameSelection, OPTION_MULTI_PLAYER_CAMERA, value);
    options.m_multiPlayerCamera = value.ToInt();
    GetElement(gameSelection, OPTION_INLINE_CAMERA, value);
    options.m_bInlineCamera = value.ToInt() > 0;
    GetElement(gameSelection, OPTION_AUTO_FOCUS, value);
    profile.m_bAutoFocus = value.ToInt() > 0;

    const rage::swfVALUE& audioSelection = *movie->FindVariable("audioSelection");
    for (int i = 0; i < gdOptionsValues::VOLUME_COUNT; ++i) {
        GetElement(audioSelection, i, value);
        options.m_volumes[i] = value.ToInt();
    }
    GetElement(audioSelection, AUDIO_OPTION_SPEAKERS, value);
    options.m_speakers = value.ToInt();

    int32_t controllerConfig = 0;       // not initialised in the original
    movie->ReadInt("iControllerMenuSel", &controllerConfig);
    profile.m_controllerConfig = controllerConfig;
}

// ─────────────────────────────────────────────────────────────────────────────
// Help tips
// ─────────────────────────────────────────────────────────────────────────────

/** hudPause::ShowHelpTip @ 0x82313DD0 | size: 0x1B8 */
void hudPause::ShowHelpTip() {
    if (m_helpTip < 0) {
        return;
    }
    void (hudPause::*const onClosed)() = &hudPause::OnHelpTipClosed;
    dialogRequest request;
    request.m_type = DIALOG_TYPE_HELP_TIP;
    request.m_dialogId = g_pHelpTipsManager->m_tips[m_helpTip]->GetDialogId();
    request.m_controller = GetController();
    request.m_callback.m_object = this;
    request.m_callback.m_function = reinterpret_cast<void* const&>(onClosed);
    request.m_callback.m_kind = netCallback::kPlain;
    request.m_unk3C = 1;
    if (g_pHelpTipsManager->FindReviewable(m_helpTip, 1, false) < 0) {
        request.m_unk10 = 12;
        request.m_unk14 = 3;
    } else if (g_pHelpTipsManager->FindReviewable(m_helpTip, -1, false) < 0) {
        request.m_unk10 = 11;
        request.m_unk14 = 2;
    } else {
        request.m_unk10 = 11;
        request.m_unk14 = 3;
    }
    g_pDialogManager->Add(request, true, nullptr);
    g_pDialogManager->EnterDialogState();
}

/** hudPause::OnHelpTipClosed @ 0x82313F88 | size: 0x90 */
void hudPause::OnHelpTipClosed() {
    if (g_pDialogManager->m_unk0C == ANSWER_NEXT) {
        m_helpTip = g_pHelpTipsManager->FindReviewable(m_helpTip, 1, false);
    } else if (g_pDialogManager->m_unk0C == ANSWER_PREVIOUS) {
        m_helpTip = g_pHelpTipsManager->FindReviewable(m_helpTip, -1, false);
    } else {
        return;
    }
    ShowHelpTip();
}

// ─────────────────────────────────────────────────────────────────────────────
// Texts
// ─────────────────────────────────────────────────────────────────────────────

/** Gives a variable of the movie a text of the current language. */
template <uint32_t kSize>
void hudPause::SetText(const char* variable, const char* stringId, char (&buffer)[kSize]) {
    CopyLocalizedText(stringId, buffer, kSize);
    GetFlashContext()->SetString(variable, buffer);
}

/** hudPause::LoadTexts @ 0x82314170 | size: 0xE04 */
void hudPause::LoadTexts() {
    SetText("t_pause", "stxt_pause", m_pauseText);
    SetText("t_options", "stxt_options", m_optionsText);
    SetText("t_game_options", "stxt_game_options", m_gameOptionsText);
    SetText("t_audio_options", "stxt_audio_options", m_audioOptionsText);
    SetText("t_controller_map", "stxt_controller_map", m_controllerMapText);
    SetText("t_back", "stxt_back", m_backText);
    SetText("t_accept", "stxt_accept", m_acceptText);
    SetText("t_left_spin", "stxt_left_spin", m_leftSpinText);
    SetText("t_right_spin", "stxt_right_spin", m_rightSpinText);
    SetText("t_move_character", "stxt_move_character", m_moveCharacterText);
    SetText("t_back_spin", "stxt_back_spin", m_backSpinText);
    SetText("t_top_spin", "stxt_top_spin", m_topSpinText);
    SetText("t_focus_moves", "stxt_focus_moves", m_focusMovesText);
    SetText("t_yes", "stxt_yes", m_yesText);
    SetText("t_no", "stxt_no", m_noText);
    CopyLocalizedText("stxt_resume_game", m_resumeGameText, sizeof(m_resumeGameText));
    CopyLocalizedText("stxt_resume_drill", m_resumeDrillText, sizeof(m_resumeDrillText));
    SetText("t_quit", "stxt_quit", m_quitText);
    SetText("t_controller", "stxt_controller", m_controllerText);
    SetText("t_music_volume", "stxt_music_volume", m_musicVolumeText);
    SetText("t_sfx_volume", "stxt_sfx_volume", m_sfxVolumeText);
    SetText("t_player_volume", "stxt_speech_volume", m_speechVolumeText);
    SetText("t_announcer_volume", "stxt_announcer_volume", m_announcerVolumeText);
    SetText("t_character_relative", "stxt_character_relative", m_characterRelativeText);
    SetText("t_static", "stxt_static", m_staticText);
    SetText("t_quit_game", "stxt_quit_game", m_quitGameText);
    SetText("t_home_theater", "stxt_home_theater", m_homeTheaterText);
    SetText("t_tv", "stxt_tv", m_tvText);
    SetText("t_review_help_tips", "stxt_review_help_tips", m_reviewHelpTipsText);
    SetText("t_restore_defaults", "stxt_restore_defaults", m_restoreDefaultsText);
    SetText("t_or", "stxt_or", m_orText);
    SetText("t_soft_shot", "stxt_soft_shot", m_softShotText);
    SetText("t_right_trigger", "stxt_right_trigger", m_rightTriggerText);
    SetText("t_left_trigger", "stxt_left_trigger", m_leftTriggerText);
    SetText("t_vibration", "stxt_vibration", m_vibrationText);
    SetText("t_brightness", "stxt_brightness", m_brightnessText);
    SetText("t_help", "stxt_help_tips", m_helpText);
    SetText("t_cinematic_camera", "stxt_inline_camera", m_cinematicCameraText);
    SetText("t_camera_view", "stxt_camera_view", m_cameraViewText);
    SetText("t_training_menu", "stxt_training_menu", m_trainingMenuText);
    SetText("t_restart_drill", "stxt_restart_drill", m_restartDrillText);
    SetText("t_crowd_volume", "stxt_crowd_volume", m_crowdVolumeText);
    SetText("t_speakers", "stxt_speakers", m_speakersText);
    SetText("t_off", "stxt_off", m_offText);
    SetText("t_on", "stxt_on", m_onText);
    SetText("t_near", "stxt_near", m_nearText);
    SetText("t_far", "stxt_far", m_farText);
    SetText("t_configuration", "stxt_configuration", m_configurationText);
    SetText("t_quick_tap", "stxt_t_soft_shot_2", m_quickTapText);
    SetText("t_quick_flick", "stxt_t_soft_shot", m_quickFlickText);
    SetText("t_currentplayer_view", "stxt_currentplayer_view", m_currentPlayerViewText);
    SetText("t_dplayer1_view", "stxt_dplayer1_view", m_player1ViewText);
    SetText("t_dplayer2_view", "stxt_dplayer2_view", m_player2ViewText);
    SetText("t_restart_match", "stxt_restart_match", m_restartMatchText);
    SetText("t_restartMessage", "stxt_restart_match_warning", m_restartMessageText);
    SetText("t_auto_activate", "stxt_auto_activate_full_focus", m_autoActivateText);
    SetText("t_quitMessage", "stxt_quitMessage", m_quitMessageText);
    SetText("t_noteConfig_0", "stxt_noteConfig_0", m_configNoteTexts[0]);
    SetText("t_noteConfig_1", "stxt_noteConfig_1", m_configNoteTexts[1]);
    SetText("t_noteConfig_2", "stxt_noteConfig_2", m_configNoteTexts[2]);
    GetFlashContext()->SetInt("resetArrays", 1);
}
