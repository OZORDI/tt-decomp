/**
 * hud_front_end.cpp — the movie of the main menu
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * LoadTexts is in hud_front_end_texts.cpp, the lists of characters and levels are in hud_front_end_lists.cpp.
 */

#include "hud_front_end.hpp"

#include <cstdio>

#include "game/data/gd_game_data.hpp"
#include "game/data/gd_options_data.hpp"
#include "game/data/gd_stats_mgr.hpp"
#include "game/data/gd_unlock_internal.hpp"
#include "game/data/gd_unlock_mgr.hpp"
#include "game/data/gd_char_data.hpp"
#include "game/data/gd_cr_data.hpp"
#include "game/data/gd_vibration_data.hpp"
#include "game/data/player_slots.hpp"
#include "game/match/pong_message_ids.hpp"
#include "game/misc/pong_save_file.hpp"
#include "game/network/pong_net.hpp"
#include "game/network/pong_net_events.hpp"
#include "game/pong_post_effects.hpp"
#include "game/screen_transition.hpp"
#include "graphics/grc_tiling.hpp"
#include "hud_internal.hpp"
#include "movies.hpp"
#include "rage/sys_param.hpp"
#include "rage/time_manager.hpp"

extern "C" char* rage_snprintf(char* text, size_t size, const char* format, ...);    // @ 0x820C0B40
extern uint32_t g_phFrameIndex;                 // @ 0x826065DC  the frame that is being filled
extern "C" uint32_t g_phFrameCounter;           // @ 0x825C4898  the frame that is being drawn
extern "C" const int32_t g_defaultSlotCharacters[2];    // @ 0x825C76EC
extern int WrapInclusive(int value, int low, int high);     // @ 0x820DC4E8

sysParam g_noFrontEndCharacters("nofecharload");    // @ 0x825D08F4

namespace {

using rage::swfCONTEXT;
using rage::swfVALUE;

constexpr int kTargetGame = 0x40;
constexpr int kTargetMenus = 0x80;
constexpr float kAttractDelay = 20.0f;          // seconds
constexpr float kLoadDelay = 0.3f;              // seconds that a choice must last, @ 0x825C4890
constexpr float kFadeSpeed = 4.0f;              // @ 0x825C90BC
constexpr float kLoaded = -1.0f;                // for m_loadDelays
constexpr int kLoadedStream = 1;
constexpr int kHardestCircuit = 3;
constexpr int kNeutralBrightness = 5;

struct ConnectedPad {
    uint8_t m_unk00[0x1C];
    bool m_bConnected;                          // +0x1C
    uint8_t m_unk1D[7];
};
static_assert(sizeof(ConnectedPad) == 0x24, "ConnectedPad");
extern "C" ConnectedPad lbl_82619AF0[kControllerCount];     // @ 0x82619AF0

/** The value of a variable, 0 if the movie does not have it. */
int32_t ReadInt(swfCONTEXT* movie, const char* name) {
    int32_t value = 0;
    movie->ReadInt(name, &value);
    return value;
}

int32_t ReadElement(swfCONTEXT* movie, const char* name, int index) {
    swfVALUE value;
    movie->GetArrayElement(name, index, value);
    return value.ToInt();
}

float LimitToOne(float value) {
    const float positive = value >= 0.0f ? value : 0.0f;
    return positive - 1.0f >= 0.0f ? 1.0f : positive;
}

}  // namespace

/** hudFrontEnd::hudFrontEnd @ 0x82323238 | size: 0x190 */
hudFrontEnd::hudFrontEnd() {
    m_pMovieInfo = new FlashMovieInfo("pongUI_001", 0, 0);
    m_pMovieInfo->m_instanceCount = 3000;
    m_pMovieInfo->m_eventCount = 200;
    m_pMovieInfo->m_symbolCount = 4500;
    m_pMovieInfo->m_objectCount = 1500;
    m_pMovieInfo->m_stringBytes = 0x2800;
    m_pMovieInfo->m_unk1C = 0;
    for (int player = 0; player < kPlayerCount; ++player) {
        m_loadDelays[player] = kLoaded;
        m_characterEntries[player] = -1;
        m_controllers[player] = player;
        m_positions[player][0] = m_positions[player][1] = m_positions[player][2] = m_positions[player][3] = 0.0f;
    }
}

/** hudFrontEnd::~hudFrontEnd @ 0x823233C8 | size: 0x7C. The movie info is not freed. */
hudFrontEnd::~hudFrontEnd() {}

/** hudFrontEnd::KeepBackground @ 0x82323448 | size: 0x68 */
void hudFrontEnd::KeepBackground(void* screen, void* event) {
    if (*static_cast<const int32_t*>(event) != 0 ||
        !static_cast<hudFrontEnd*>(screen)->m_bDrawsScene[g_phFrameCounter]) {
        return;
    }
    grcDevice_CopySurfaces(GetPostEffects()->m_pKeptFrame, nullptr);
    g_pGameData->m_unk158 = true;
}

/** hudFrontEnd::SetPlayerCount @ 0x823234B0 | size: 0xEC */
void hudFrontEnd::SetPlayerCount(int count) {
    FlashLock lock(this);
    m_playerCount = count;
    if (count > 0) {
        UpdateLists();
        ShowLevelChoice();
    }
    for (int player = 0; player < kPlayerCount; ++player) {
        m_loadDelays[player] = kLoaded;
        if (m_playerCount > 0) {
            ShowCharacterChoice(player, false);
        }
        if (player >= m_playerCount) {
            StopCharacterLoad(GetPlayerManager(), player);
        }
    }
}

/** hudFrontEnd::ShowCharacterChoice @ 0x823235A0 | size: 0x400. A new character wears his first outfit. */
void hudFrontEnd::ShowCharacterChoice(int player, bool isNew) {
    swfCONTEXT* const movie = GetFlashContext();
    rage_debugLog("Frontend selected player[%d] char[%d]", player, m_characters[m_characterEntries[player]].m_index);
    movie->SetArrayElement("GLOBAL_CHARACTER", player, swfVALUE(m_characters[m_characterEntries[player]].m_index));
    movie->SetArrayElement("GLOBAL_CHARACTER_LOCKED", player,
                           swfVALUE(m_characters[m_characterEntries[player]].m_bLocked ? 1 : 0));

    const int32_t character = m_characters[m_characterEntries[player]].m_index;
    if (character > -1 && character < g_pCharDataMgr->m_count) {
        ChooseVariation(player, isNew ? gdGameData::VARIATION_FIRST : gdGameData::VARIATION_KEEP);
        if (IsCharacterLoaded(GetPlayerManager(), player, m_characters[m_characterEntries[player]].m_index,
                             g_pGameData->m_players[player].m_variation, kLoadedStream)) {
            m_loadDelays[player] = kLoaded;
            rage_debugLog("Player already loaded");
            ShowCharacter(player, false);
        } else {
            m_loadDelays[player] = 0.0f;
            HideCharacter(player);
        }
        if (m_characters[m_characterEntries[player]].m_bLocked) {
            CopyLocalizedText("stxt_label_locked", m_characterNames[player], sizeof(m_characterNames[player]));
        } else {
            char id[0x40];
            std::sprintf(id, "name_%s",
                         g_pCharDataMgr->m_ppCharacters[m_characters[m_characterEntries[player]].m_index]
                             ->m_pCreature->m_modelNames[0][0]);
            CopyLocalizedText(id, m_characterNames[player], sizeof(m_characterNames[player]));
        }
    } else {
        m_loadDelays[player] = kLoaded;
        CopyLocalizedText("name_random", m_characterNames[player], sizeof(m_characterNames[player]));
        char variable[0x20];
        rage_snprintf(variable, sizeof(variable), "GLOBAL_VARIANT_STATES_%d", player);
        const swfVALUE* const states = movie->FindVariable(variable);
        const swfVALUE none(-1);
        for (int i = 0; i < gdCrData::kMaxVariations; ++i) {
            SetElement(*states, i, none);
        }
        m_loadDelays[player] = 0.0f;
        HideCharacter(player);
    }

    if (player == 0) {
        movie->SetString("GLOBAL_CHARACTERA_NAME", m_characterNames[0]);
    } else if (player == 1) {
        movie->SetString("GLOBAL_CHARACTERB_NAME", m_characterNames[1]);
    }

    const int32_t chosen = m_characters[m_characterEntries[player]].m_index;
    int32_t bestCircuit = -1;
    if (g_pGameData->m_controlModes[player] == gdGameData::CONTROL_HUMAN && chosen > -1 &&
        chosen < g_pCharDataMgr->m_count) {
        bestCircuit = g_pStatsMgr->GetCharacters(g_pInputDataMgr->m_playerControllers[player])
                          ->m_pCharacters[chosen][gdStatsOfflineCharacter::VALUE_BEST_CIRCUIT]
                          .m_int;
    }
    movie->SetArrayElement("BEST_TOURNEY", player, swfVALUE(bestCircuit));
}

/**
 * hudFrontEnd::ChangeVariation @ 0x823239A0 | size: 0x168
 *
 * The first player may take the outfit of the second one, unless that is a human. The second one then gets the outfit
 * that he had before, or the next one if both would look the same.
 */
void hudFrontEnd::ChangeVariation(int player, int choice) {
    while (m_characterEntries[player] >= 0 && m_characterEntries[player] < m_characters.GetCount() - 1) {
        rage_debugLog("Frontend selected a new outfit for player[%d] char[%d]", player,
                      m_characters[m_characterEntries[player]].m_index);
        int32_t taken = -1;
        if (player == 0 && m_playerCount == 2 && g_pGameData->m_controlModes[1] != gdGameData::CONTROL_HUMAN &&
            m_characters[m_characterEntries[1]].m_index == m_characters[m_characterEntries[0]].m_index) {
            taken = g_pGameData->m_players[1].m_variation;
            g_pGameData->m_players[1].m_variation = -1;
        }
        ChooseVariation(player, choice);
        m_loadDelays[player] = 0.0f;
        HideCharacter(player);
        if (taken == -1) {
            return;
        }
        choice = taken == g_pGameData->m_players[0].m_variation ? gdGameData::VARIATION_NEXT : taken;
        player = 1;
    }
    m_loadDelays[player] = kLoaded;
}

/** hudFrontEnd::ShowLevelChoice @ 0x82323B08 | size: 0x94 */
void hudFrontEnd::ShowLevelChoice() {
    swfCONTEXT* const movie = GetFlashContext();
    movie->SetInt("GLOBAL_LEVEL", m_levels[m_levelEntry].m_index);
    movie->SetInt("GLOBAL_LEVEL_LOCKED", m_levels[m_levelEntry].m_bLocked ? 1 : 0);
}

/** hudFrontEnd::IsAttractModeDue @ 0x82323BA0 | size: 0x130 */
bool hudFrontEnd::IsAttractModeDue() {
    FlashLock lock(this);
    const swfVALUE* const isWanted = GetFlashContext()->FindVariable("GLOBAL_DO_ATTRACT_MODE");
    if (isWanted == nullptr || isWanted->ToInt() <= 0 || g_pShell->m_bDialogOpen || g_pShell->m_bSystemUIOpen) {
        m_idleTime = 0.0f;
        return false;
    }
    if (ReadInt(GetFlashContext(), "GLOBAL_START_ATTRACT") > 0) {
        GetFlashContext()->SetInt("GLOBAL_START_ATTRACT", 0);
        m_idleTime = 0.0f;
        return false;
    }
    m_idleTime += g_timeManager.m_realFrameTime;
    if (m_idleTime >= kAttractDelay) {
        m_idleTime = 0.0f;
        return true;
    }
    return false;
}

/** hudFrontEnd::UpdateCharacterChoice @ 0x82323CD0 | size: 0x2F4 */
void hudFrontEnd::UpdateCharacterChoice() {
    if (ReadInt(GetFlashContext(), "GLOBAL_SWAP_CHARACTERA") > 0) {
        GetFlashContext()->SetInt("GLOBAL_SWAP_CHARACTERA", 0);
        const int32_t first = m_characterEntries[0];
        m_characterEntries[0] = m_characterEntries[1];
        m_characterEntries[1] = first;
        ShowCharacterChoice(0, false);
        ShowCharacterChoice(1, false);
        LoadChosenCharacters();
        return;
    }

    enum { REQUEST_NONE = -1, REQUEST_NEXT = 0, REQUEST_PREVIOUS = 1 };
    const swfVALUE done(REQUEST_NONE);
    for (int player = 0; player < kPlayerCount; ++player) {
        const int32_t characterRequest = ReadElement(GetFlashContext(), "GLOBAL_CHAR_SELECT", player);
        const int32_t outfitRequest = ReadElement(GetFlashContext(), "GLOBAL_OUTFIT_SELECT", player);
        if (characterRequest == REQUEST_NEXT || characterRequest == REQUEST_PREVIOUS) {
            GetFlashContext()->SetArrayElement("GLOBAL_CHAR_SELECT", player, done);
            const int step = characterRequest == REQUEST_NEXT ? 1 : -1;
            m_characterEntries[player] =
                WrapInclusive(m_characterEntries[player] + step, 0, m_characters.GetCount() - 1);
            ShowCharacterChoice(player, true);
        } else if (outfitRequest == REQUEST_NEXT || outfitRequest == REQUEST_PREVIOUS) {
            GetFlashContext()->SetArrayElement("GLOBAL_OUTFIT_SELECT", player, done);
            ChangeVariation(player, outfitRequest == REQUEST_NEXT ? gdGameData::VARIATION_NEXT : gdGameData::VARIATION_PREVIOUS);
        }
    }
    LoadChosenCharacters();
}

/** hudFrontEnd::UpdateLevelChoice @ 0x82323FC8 | size: 0xD4 */
void hudFrontEnd::UpdateLevelChoice() {
    const int32_t request = ReadInt(GetFlashContext(), "GLOBAL_LEVEL_SELECT");
    GetFlashContext()->SetInt("GLOBAL_LEVEL_SELECT", -1);
    if (request == 0) {
        m_levelEntry = WrapInclusive(m_levelEntry + 1, 0, m_levels.GetCount() - 1);
        ShowLevelChoice();
    } else if (request == 1) {
        m_levelEntry = WrapInclusive(m_levelEntry - 1, 0, m_levels.GetCount() - 1);
        ShowLevelChoice();
    }
}

int32_t hudFrontEnd::GetDefaultTournamentDifficulty() {
    int32_t bestCircuit = -1;
    if (g_pGameData->m_controlModes[0] == gdGameData::CONTROL_HUMAN) {
        const gdStatsOfflineCharacter* const stats = g_pStatsMgr->GetCharacters(g_pInputDataMgr->m_activeIndex);
        for (int i = 0; i < stats->m_characterCount; ++i) {
            const int32_t circuit = stats->m_pCharacters[i][gdStatsOfflineCharacter::VALUE_BEST_CIRCUIT].m_int;
            bestCircuit = bestCircuit > circuit ? bestCircuit : circuit;
        }
    }
    const int32_t next = bestCircuit + 1;
    int32_t difficulty = next >= 0 ? (next <= kHardestCircuit ? next : kHardestCircuit) : 0;
    if (!m_bTournamentDifficultySet) {
        if (difficulty == 0) {
            const int32_t controller = g_pInputDataMgr->m_activeIndex;
            difficulty = controller >= 0 ? GetPreferredDifficulty(controller) : 1;
        }
        m_bTournamentDifficultySet = true;
    }
    return difficulty;
}

void hudFrontEnd::UpdateFades(int player, float step) {
    Fade& fade = m_fades[player];
    fade.m_alpha = LimitToOne(fade.m_bShown ? fade.m_alpha + step : fade.m_alpha - step);
    fade.m_unk0C = LimitToOne(fade.m_unk08 ? fade.m_unk0C + step : fade.m_unk0C - step);
}

/** hudFrontEnd::Update @ 0x823240A0 | size: 0x644 */
void hudFrontEnd::Update() {
    const uint32_t frame = g_phFrameIndex;
    m_bDrawsScene[frame] = m_playerCount > 0 && !g_pScreenTransitions->IsRunning();
    Advance(g_timeManager.m_realFrameTime);

    FlashLock lock(this);
    if (m_bUnlocksChanged) {
        UpdateLists();
    }
    UpdateCharacterChoice();
    UpdateLevelChoice();
    UpdateOptions();

    swfCONTEXT* const movie = GetFlashContext();
    const swfVALUE* variable = movie->FindVariable("request_difficulty_exhibition");
    if (variable != nullptr && variable->ToInt() > 0 && !m_bExhibitionDifficultySet) {
        const int32_t controller = g_pInputDataMgr->m_activeIndex;
        movie->SetInt("GLOBAL_DIFFICULTY_EXHIBITION", controller >= 0 ? GetPreferredDifficulty(controller) : 1);
        m_bExhibitionDifficultySet = true;
    }
    variable = movie->FindVariable("request_difficulty_tournament");
    if (variable != nullptr && variable->ToInt() > 0) {
        movie->SetInt("GLOBAL_DIFFICULTY_TOURNAMENT", GetDefaultTournamentDifficulty());
    }
    movie->ReadInt("GLOBAL_GAME_TYPE", &m_gameType);
    movie->ReadInt("MOVIE_INDEX", &m_movie);

    if (m_bDrawsScene[frame] || !g_pMovieMgr->IsPlaying()) {
        m_bNoBackground[g_phFrameIndex] = true;
    }

    const float step = g_timeManager.m_realFrameTime * kFadeSpeed;
    const swfVALUE* const controllers = movie->FindVariable("GLOBAL_CONTROLLER");
    const swfVALUE* const loading = movie->FindVariable("GLOBAL_CHAR_LOADING");
    swfVALUE value;
    for (int player = 0; player < kPlayerCount; ++player) {
        GetElement(*controllers, player, value);
        m_controllers[player] = value.ToInt();
        const swfVALUE* const position = movie->FindVariable(player == 0 ? "positionA" : "positionB");
        for (int i = 0; i < 3; ++i) {
            GetElement(*position, i, value);
            m_positions[player][i] = value.ToFloat();
        }
        const PlayerManagerView* const manager = GetPlayerManager();
        value = swfVALUE(manager->m_streams[manager->m_slotPlayers[player]][kLoadedStream].m_bLoading ? 1 : 0);
        SetElement(*loading, player, value);
        if (m_bDrawsScene[frame]) {
            UpdateFades(player, step);
        }
    }
    if (m_bDrawsScene[frame]) {
        m_playerAlphaA[frame] = m_fades[0].m_alpha;
        m_focus[frame] = m_fades[0].m_unk0C;
        m_playerAlphaB[frame] = m_fades[1].m_alpha;
        m_depthOfField[frame] = m_fades[1].m_unk0C;
    }
    movie->SetInt("renderTargetAlpha", m_bDrawsScene[frame] ? 100 : 0);

    m_previousPage = m_page;
    movie->ReadInt("UI_STATE", &m_page);

    const swfVALUE* const connected = movie->FindVariable("GLOBAL_CONTROLLERS_CONNECTED");
    for (int i = 0; i < kControllerCount; ++i) {
        SetElement(*connected, i, swfVALUE(lbl_82619AF0[i].m_bConnected ? 1 : 0));
    }
    UpdateControllerScreen();
}

/** hudFrontEnd::TakeCommand @ 0x823246E8 | size: 0x8C */
bool hudFrontEnd::TakeCommand(const char* variable) {
    FlashLock lock(this);
    swfCONTEXT* const movie = GetFlashContext();
    const swfVALUE* const value = movie->FindVariable(variable);
    if (value == nullptr || value->ToInt() <= 0) {
        return false;
    }
    movie->SetInt(variable, 0);
    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Options
// ─────────────────────────────────────────────────────────────────────────────

/** hudFrontEnd::ShowVibration @ 0x82324778 | size: 0xAC */
void hudFrontEnd::ShowVibration(int controller) {
    m_gameOptions[OPTION_VIBRATION] = g_pOptionsData->m_profiles[controller].m_bVibration ? 1 : 0;
    FlashLock lock(this);
    GetFlashContext()->SetArrayElement("gameOptions", OPTION_VIBRATION, swfVALUE(m_gameOptions[OPTION_VIBRATION]));
}

/** hudFrontEnd::ShowControllerOptions @ 0x82324828 | size: 0xC8 */
void hudFrontEnd::ShowControllerOptions(int controller) {
    m_controllerConfig = g_pOptionsData->m_profiles[controller].m_controllerConfig;
    m_gameOptions[OPTION_AUTO_FOCUS] = g_pOptionsData->m_profiles[controller].m_bAutoFocus ? 1 : 0;
    FlashLock lock(this);
    swfCONTEXT* const movie = GetFlashContext();
    movie->SetArrayElement("LIST_CONTROLLER", 0, 2, swfVALUE(m_controllerConfig));
    movie->SetArrayElement("gameOptions", OPTION_AUTO_FOCUS, swfVALUE(m_gameOptions[OPTION_AUTO_FOCUS]));
}

/** hudFrontEnd::ShowOptions @ 0x823248F0 | size: 0x1AC */
void hudFrontEnd::ShowOptions() {
    FlashLock lock(this);
    swfCONTEXT* const movie = GetFlashContext();
    const gdOptionsValues& options = g_pOptionsData->m_values;
    m_gameOptions[OPTION_GAMES_PER_MATCH] = options.m_gamesPerMatch;
    m_gameOptions[OPTION_BRIGHTNESS] = options.m_brightness;
    m_gameOptions[OPTION_POINTS_PER_GAME] = options.m_pointsPerGame;
    m_gameOptions[OPTION_HELP_TIPS] = options.m_bHelpTips ? 1 : 0;
    m_gameOptions[OPTION_SINGLE_PLAYER_CAMERA] = options.m_singlePlayerCamera;
    m_gameOptions[OPTION_MULTI_PLAYER_CAMERA] = options.m_multiPlayerCamera;
    m_gameOptions[OPTION_INLINE_CAMERA] = options.m_bInlineCamera ? 1 : 0;
    m_gameOptions[OPTION_POINTS_PER_SERVE] = options.m_pointsPerServe;
    const swfVALUE* const gameOptions = movie->FindVariable("gameOptions");
    for (int i = 0; i < kGameOptionCount; ++i) {
        SetElement(*gameOptions, i, swfVALUE(m_gameOptions[i]));
    }

    for (int i = 0; i < gdOptionsValues::VOLUME_COUNT; ++i) {
        m_audioOptions[i] = g_pOptionsData->m_values.m_volumes[i];
    }
    m_audioOptions[gdOptionsValues::VOLUME_COUNT] = g_pOptionsData->m_values.m_speakers;
    const swfVALUE* const audioOptions = movie->FindVariable("audioOptions");
    for (int i = 0; i < kAudioOptionCount; ++i) {
        SetElement(*audioOptions, i, swfVALUE(m_audioOptions[i]));
    }
}

bool hudFrontEnd::HasSavedOptionsChanged() const {
    const gdOptionsValues& options = g_pOptionsData->m_values;
    return m_gameOptions[OPTION_GAMES_PER_MATCH] != options.m_gamesPerMatch ||
           m_gameOptions[OPTION_BRIGHTNESS] != options.m_brightness ||
           m_gameOptions[OPTION_POINTS_PER_GAME] != options.m_pointsPerGame ||
           m_gameOptions[OPTION_HELP_TIPS] != (options.m_bHelpTips ? 1 : 0) ||
           m_gameOptions[OPTION_SINGLE_PLAYER_CAMERA] != options.m_singlePlayerCamera ||
           m_gameOptions[OPTION_MULTI_PLAYER_CAMERA] != options.m_multiPlayerCamera ||
           m_gameOptions[OPTION_INLINE_CAMERA] != (options.m_bInlineCamera ? 1 : 0) ||
           m_gameOptions[OPTION_POINTS_PER_SERVE] != options.m_pointsPerServe;
}

/** Asks for what was changed on the page before to be saved. */
void hudFrontEnd::SaveOptions(int controller) {
    if (m_previousPage == PAGE_GAME_OPTIONS) {
        if (HasSavedOptionsChanged()) {
            g_pSaveFile->SetRequest(pongSaveFile::SLOT_SETTINGS, pongSaveFile::REQUEST_SAVE);
        }
        if (m_gameOptions[OPTION_VIBRATION] != (g_pOptionsData->m_profiles[controller].m_bVibration ? 1 : 0)) {
            PostGameMessage(msgUI::kVibChangedInGame, kTargetMenus, 1, &controller);
        }
        if (m_gameOptions[OPTION_AUTO_FOCUS] != (g_pOptionsData->m_profiles[controller].m_bAutoFocus ? 1 : 0)) {
            g_pSaveFile->SetRequest(controller, pongSaveFile::REQUEST_SAVE);
        }
    } else if (m_previousPage == PAGE_AUDIO_OPTIONS) {
        bool isChanged = false;
        for (int i = 0; i < gdOptionsValues::VOLUME_COUNT; ++i) {
            isChanged = isChanged || m_audioOptions[i] != g_pOptionsData->m_values.m_volumes[i];
        }
        if (isChanged || m_audioOptions[gdOptionsValues::VOLUME_COUNT] != g_pOptionsData->m_values.m_speakers) {
            g_pSaveFile->SetRequest(pongSaveFile::SLOT_SETTINGS, pongSaveFile::REQUEST_SAVE);
        }
    } else if (m_previousPage == PAGE_CONTROLLER) {
        if (m_controllerConfig != g_pOptionsData->m_profiles[controller].m_controllerConfig) {
            g_pSaveFile->SetRequest(controller, pongSaveFile::REQUEST_SAVE);
        }
    }
}

void hudFrontEnd::SetVibration(int controller, bool isOn) {
    bool& setting = g_pOptionsData->m_profiles[controller].m_bVibration;
    const bool wasOn = setting;
    if (wasOn == isOn) {
        return;
    }
    setting = isOn;
    if (wasOn) {
        g_pVibMgr->m_pVibrators[controller]->Stop();
    } else if (const gdVibEffect* const effect = g_pVibMgr->FindEffect("ConfirmVib")) {
        g_pVibMgr->Start(controller, effect);
    }
}

void hudFrontEnd::ReadGameOptions(int controller) {
    const swfVALUE& array = *GetFlashContext()->FindVariable("gameOptions");
    swfVALUE value;
    GetElement(array, OPTION_GAMES_PER_MATCH, value);
    g_pOptionsData->m_values.m_gamesPerMatch = value.ToInt();
    GetElement(array, OPTION_VIBRATION, value);
    SetVibration(controller, value.ToInt() > 0);
    GetElement(array, OPTION_BRIGHTNESS, value);
    g_pOptionsData->m_values.m_brightness = value.ToInt();
    g_pShell->m_brightness = static_cast<float>(value.ToInt() - kNeutralBrightness) * 0.1f;
    GetElement(array, OPTION_POINTS_PER_GAME, value);
    g_pOptionsData->m_values.m_pointsPerGame = value.ToInt();
    GetElement(array, OPTION_HELP_TIPS, value);
    g_pOptionsData->m_values.m_bHelpTips = value.ToInt() > 0;
    GetElement(array, OPTION_SINGLE_PLAYER_CAMERA, value);
    g_pOptionsData->m_values.m_singlePlayerCamera = value.ToInt();
    GetElement(array, OPTION_MULTI_PLAYER_CAMERA, value);
    g_pOptionsData->m_values.m_multiPlayerCamera = value.ToInt();
    GetElement(array, OPTION_INLINE_CAMERA, value);
    g_pOptionsData->m_values.m_bInlineCamera = value.ToInt() > 0;
    GetElement(array, OPTION_POINTS_PER_SERVE, value);
    g_pOptionsData->m_values.m_pointsPerServe = value.ToInt();
    GetElement(array, OPTION_AUTO_FOCUS, value);
    g_pOptionsData->m_profiles[controller].m_bAutoFocus = value.ToInt() > 0;
}

void hudFrontEnd::ReadAudioOptions() {
    const swfVALUE& array = *GetFlashContext()->FindVariable("audioOptions");
    swfVALUE value;
    for (int i = 0; i < gdOptionsValues::VOLUME_COUNT; ++i) {
        GetElement(array, i, value);
        g_pOptionsData->m_values.m_volumes[i] = value.ToInt();
    }
    GetElement(array, gdOptionsValues::VOLUME_COUNT, value);
    g_pOptionsData->m_values.m_speakers = value.ToInt();
}

/** hudFrontEnd::UpdateOptions @ 0x82324AA0 | size: 0x704. While a page of options is shown they take effect at once. */
void hudFrontEnd::UpdateOptions() {
    const int32_t controller = g_pInputDataMgr->m_activeIndex;
    swfCONTEXT* const movie = GetFlashContext();
    if (HasPageChanged()) {
        SaveOptions(controller);
        if (m_page == PAGE_OPTIONS) {
            ShowOptions();
            ShowVibration(controller);
            ShowControllerOptions(controller);
        }
    } else if (m_page == PAGE_GAME_OPTIONS) {
        ReadGameOptions(controller);
    } else if (m_page == PAGE_AUDIO_OPTIONS) {
        ReadAudioOptions();
    } else if (m_page == PAGE_CONTROLLER) {
        swfVALUE value;
        movie->GetArrayElement("LIST_CONTROLLER", 0, 2, value);
        g_pOptionsData->m_profiles[controller].m_controllerConfig = value.ToInt();
    }
}

// ─────────────────────────────────────────────────────────────────────────────

/** hudFrontEnd::LoadChosenCharacters @ 0x823251A8 | size: 0x150 */
void hudFrontEnd::LoadChosenCharacters() {
    for (int player = 0; player < kPlayerCount; ++player) {
        if (!(m_loadDelays[player] >= 0.0f)) {
            continue;
        }
        HideCharacter(player);
        m_loadDelays[player] += g_timeManager.m_frameTime;
        if (!(m_loadDelays[player] >= kLoadDelay) || !(m_fades[player].m_alpha <= 0.0f)) {
            continue;
        }
        const int32_t character = m_characters[m_characterEntries[player]].m_index;
        if (character > -1 && character < g_pCharDataMgr->m_count && !g_noFrontEndCharacters.IsSet()) {
            PostGameMessagef(msgGame::kLoadPlayerReq, static_cast<uint8_t>(1u << player) | kTargetGame, "iii",
                             character, g_pGameData->m_players[player].m_variation, 1);
        }
        m_loadDelays[player] = kLoaded;
    }
}

/** hudFrontEnd::OnEnter @ 0x823254B0 | size: 0x494 */
void hudFrontEnd::OnEnter() {
    AdvanceOneFrame();
    {
        FlashLock lock(this);
        swfCONTEXT* const movie = GetFlashContext();
        UpdateLists();
        if (m_bFirstEnter) {
            m_bFirstEnter = false;
            LoadTexts();
            movie->SetInt("aspect", GetMovieAspect());
            movie->SetInt("GLOBAL_ENTER_MAIN_OK", 0);
            movie->SetInt("lang", g_pOptionsData->m_values.m_language);
            for (int character = 0; character < g_pCharDataMgr->m_count; ++character) {
                const gdCharData* const data = g_pCharDataMgr->m_ppCharacters[character];
                for (int skill = 0; skill < gdCharData::SKILL_COUNT; ++skill) {
                    movie->SetArrayElement("characterStats", character, skill, swfVALUE(data->m_menuSkills[skill]));
                }
            }
            for (int player = 0; player < kPlayerCount; ++player) {
                ChooseCharacter(player, g_defaultSlotCharacters[player]);
            }
            EnableControllers();
        } else {
            movie->SetInt("GLOBAL_RETURN_FROM_GAME", g_pGameData->m_quitReason);
            if (g_pGameData->m_quitReason != 4 && g_pGameData->m_quitReason != 3 && g_pGameData->m_quitReason != 6) {
                pongnet::PongNet::Get()->SetClient(pongnet::PongNet::kNoClient);
            }
        }
        movie->SetInt("GLOBAL_START_GAME", 0);
        movie->SetInt("GLOBAL_FORCE_START_GAME", 0);
        movie->SetInt("GLOBAL_LEVEL", m_levels[m_levelEntry].m_index);
        movie->SetInt("currentLevelSelection", m_levels[m_levelEntry].m_index);
        for (int player = 0; player < kPlayerCount; ++player) {
            m_loadDelays[player] = kLoaded;
            movie->SetArrayElement("GLOBAL_CHARACTER", player,
                                   swfVALUE(m_characters[m_characterEntries[player]].m_index));
            movie->SetArrayElement("GLOBAL_CHARACTER_VISIBLE", player, swfVALUE(0));
            movie->SetArrayElement("GLOBAL_CHARACTER_FADEIN", player, swfVALUE(0));
        }
        movie->SetInt("trainingLocked", 0);
        m_unkB8 = 0.0f;
        m_unk100 = 0;
    }
    AdvanceOneFrame();
}

/** hudFrontEnd::ShowPlayerControllers @ 0x82325B10 | size: 0xF4 */
void hudFrontEnd::ShowPlayerControllers() {
    FlashLock lock(this);
    const swfVALUE* const controllers = GetFlashContext()->FindVariable("GLOBAL_CONTROLLER");
    for (int player = 0; player < kPlayerCount; ++player) {
        if (g_pGameData->m_controlModes[player] == gdGameData::CONTROL_HUMAN) {
            SetElement(*controllers, player, swfVALUE(g_pInputDataMgr->m_playerControllers[player]));
        }
    }
}

/** hudFrontEnd::GetDifficulty @ 0x82325C08 | size: 0x80 */
int32_t hudFrontEnd::GetDifficulty(bool isExhibition) {
    FlashLock lock(this);
    const char* const name = isExhibition ? "GLOBAL_DIFFICULTY_EXHIBITION" : "GLOBAL_DIFFICULTY_TOURNAMENT";
    const swfVALUE* const value = GetFlashContext()->FindVariable(name);
    return value != nullptr ? value->ToInt() : 0;
}
