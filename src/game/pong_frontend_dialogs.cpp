/**
 * pong_frontend_dialogs.cpp — front end context: the users, their saved games and what they are asked
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "game/pong_frontend.hpp"

#include <cstdio>

#include "data/gd_char_data.hpp"
#include "data/gd_cr_data.hpp"
#include "data/gd_game_data.hpp"
#include "data/gd_options_data.hpp"
#include "data/gd_save_values.hpp"
#include "data/gd_unlock_internal.hpp"
#include "dialog/dialog_manager.hpp"
#include "misc/pong_save_file.hpp"
#include "ui/hud_internal.hpp"
#include "xam/input.h"

extern int32_t lbl_825C9A2C;                    // @ 0x825C9A2C  2 while somebody else's match is watched
extern bool pongLiveManager_IsGamerSignedIn(const void* gamer);    // @ 0x823695A8
extern "C" char* rage_snprintf(char* text, size_t size, const char* format, ...);    // @ 0x820C0B40

namespace {

/** Buttons of a dialog, see dialogManager::m_unk0C. */
enum DialogAnswer : int32_t {
    ANSWER_1 = 1,
    ANSWER_2 = 2,
    ANSWER_3 = 3,
};

/** Numbers of the texts. */
enum DialogId : int32_t {
    DIALOG_CONTINUE_TOURNAMENT = 93,
    DIALOG_DELETE_TOURNAMENT = 155,
    DIALOG_SIGN_IN_FOR_ACHIEVEMENTS = 180,
    DIALOG_SIGN_IN_TO_SAVE = 184,
};

constexpr int kSignInDialogType = 5;
constexpr int kTournamentDialogType = 8;
constexpr int kSpectating = 2;
constexpr int kNoController = -1;

bool IsSignedIn(int controller) {
    return static_cast<uint32_t>(controller) < static_cast<uint32_t>(kControllerCount) &&
           pongLiveManager_IsGamerSignedIn(&g_pLiveManager->m_gamers[controller]);
}

dialogRequest MakeRequest(pongFrontendContext* context, void (*onAnswer)(pongFrontendContext*), int type, int id,
                          int promptText, int buttonCount, int controller) {
    dialogRequest request;
    request.m_type = type;
    request.m_dialogId = id;
    request.m_promptText = promptText;
    request.m_buttonCount = buttonCount;
    request.m_callback.m_object = context;
    request.m_callback.m_function = reinterpret_cast<void*>(onAnswer);
    request.m_callback.m_kind = netCallback::kPlain;
    request.m_controller = controller;
    request.m_unk34 = true;
    return request;
}

void ShowDialog(const dialogRequest& request, const char* text) {
    g_pDialogManager->Add(request, true, text);
    g_pDialogManager->EnterDialogState();
}

/** Copies the localized text "<format><value>". */
template <typename Value>
void GetText(char* text, int size, const char* format, Value value) {
    char id[0x40];
    rage_snprintf(id, sizeof(id), format, value);
    CopyLocalizedText(id, text, size);
}

/** Localized name of a character. */
void GetCharacterName(char* text, int size, int32_t character) {
    GetText(text, size, "name_%s", g_pCharDataMgr->m_ppCharacters[character]->m_pCreature->m_modelNames[0][0]);
}

/** Takes the difficulty that the gamer has set on the console. */
void TakeDefaultDifficulty(int controller) {
    switch (g_pLiveManager->m_gamers[controller].m_settings.GetDifficulty()) {
    case GamerSettings::DIFFICULTY_NORMAL:
        rage_debugLog("Setting Default Difficulty: MEDIUM");
        g_pOptionsData->m_values.m_difficulty = 1;
        break;
    case GamerSettings::DIFFICULTY_EASY:
        rage_debugLog("Setting Default Difficulty: EASY");
        g_pOptionsData->m_values.m_difficulty = 0;
        break;
    case GamerSettings::DIFFICULTY_HARD:
        rage_debugLog("Setting Default Difficulty: HARD");
        g_pOptionsData->m_values.m_difficulty = 2;
        break;
    default:
        break;
    }
}

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// Users and saved games
// ─────────────────────────────────────────────────────────────────────────────

/** pongFrontendContext::UpdateGamers @ 0x8230FC20 | size: 0x108 */
void pongFrontendContext::UpdateGamers() {
    if (!m_bPastStart) {
        g_pInputDataMgr->m_activeIndex = m_pHud->m_controllers[0];
        g_pGameData->m_controlModes[0] = gdGameData::CONTROL_CPU;
        g_pGameData->m_controlModes[1] = gdGameData::CONTROL_CPU;
        return;
    }
    if (lbl_825C9A2C == kSpectating) {
        return;
    }
    for (int player = 0; player < hudFrontEnd::kPlayerCount; ++player) {
        const int controller = m_pHud->m_controllers[player];
        if (static_cast<uint32_t>(controller) >= static_cast<uint32_t>(kControllerCount)) {
            g_pGameData->m_controlModes[player] = gdGameData::CONTROL_CPU;
            continue;
        }
        Gamer& gamer = m_gamers[controller];
        if (!gamer.m_bActive) {
            rage_debugLog("User %d just became an active user, requesting saved game load...", controller);
            g_pSaveFile->SetRequest(controller, pongSaveFile::REQUEST_LOAD);
            gamer.m_bActive = true;
            gamer.m_bMustLoad = false;
        }
        g_pInputDataMgr->m_playerControllers[player] = controller;
        g_pGameData->m_controlModes[player] = gdGameData::CONTROL_HUMAN;
    }
}

/** pongFrontendContext::UpdateSaveFile @ 0x8230FD28 | size: 0x208 */
void pongFrontendContext::UpdateSaveFile() {
    if (m_bMenuWaits && !g_pSaveFile->HasWork()) {
        FlashLock lock(m_pHud);
        m_pHud->GetFlashContext()->SetInt("GLOBAL_ENTER_MAIN_OK", 1);
        m_bMenuWaits = false;
    }

    if (m_bPastStart && m_bMustLoadSettings) {
        if (!g_pSaveFile->IsKnown(pongSaveFile::SLOT_SETTINGS)) {
            const int controller = g_pInputDataMgr->m_activeIndex;
            if (static_cast<uint32_t>(controller) <= 1 && m_gamers[controller].m_bLoaded && IsSignedIn(controller)) {
                TakeDefaultDifficulty(controller);
            }
            g_pSaveFile->SetRequest(pongSaveFile::SLOT_SETTINGS, pongSaveFile::REQUEST_LOAD);
        }
        m_bMustLoadSettings = false;
        m_bMenuWaits = true;
        g_pSaveFile->SetSilent(false);
        LoadPendingProfiles();
    }

    if (m_pHud->HasPageChanged() && m_pHud->m_page == hudFrontEnd::PAGE_MAIN_MENU) {
        LoadPendingProfiles();
    }
}

/** pongFrontendContext::LoadPendingProfiles @ 0x823103D0 | size: 0xD8 */
void pongFrontendContext::LoadPendingProfiles() {
    if (!m_bPastStart) {
        return;
    }
    for (int player = 0; player < hudFrontEnd::kPlayerCount; ++player) {
        const int controller = g_pInputDataMgr->m_playerControllers[player];
        if (g_pGameData->m_controlModes[player] == gdGameData::CONTROL_HUMAN &&
            static_cast<uint32_t>(controller) < static_cast<uint32_t>(kControllerCount) &&
            m_gamers[controller].m_bMustLoad) {
            g_pSaveFile->SetRequest(controller, pongSaveFile::REQUEST_LOAD);
            m_gamers[controller].m_bMustLoad = false;
        }
    }
}

/** pongFrontendContext::ShowAchievements @ 0x8230F770 | size: 0x198 */
void pongFrontendContext::ShowAchievements() {
    const int controller = m_pHud->m_controllers[0];
    if (IsSignedIn(controller)) {
        XamShowAchievementsUI(controller);
        return;
    }
    ShowDialog(MakeRequest(this, OnSignInAnswer, kSignInDialogType, DIALOG_SIGN_IN_FOR_ACHIEVEMENTS, 21, 2,
                           controller), nullptr);
}

/** pongFrontendContext::SaveOrLoad @ 0x8230F908 | size: 0x1D0 */
void pongFrontendContext::SaveOrLoad(bool isSaving) {
    const int controller = m_pHud->m_controllers[0];
    if (IsSignedIn(controller)) {
        g_pSaveFile->SetRequest(controller, isSaving ? pongSaveFile::REQUEST_CHOOSE_AND_SAVE
                                                     : pongSaveFile::REQUEST_CHOOSE_AND_LOAD);
        return;
    }
    ShowDialog(MakeRequest(this, OnSignInAnswer, kSignInDialogType, DIALOG_SIGN_IN_TO_SAVE, 21, 2, controller),
               nullptr);
}

/** pongFrontendContext::OnSignInAnswer @ 0x8230FAD8 | size: 0x28 */
void pongFrontendContext::OnSignInAnswer(pongFrontendContext*) {
    if (g_pDialogManager->m_unk0C == ANSWER_1) {
        XamShowSigninUI(1, 0);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// A tournament of the saved game
// ─────────────────────────────────────────────────────────────────────────────

/** pongFrontendContext::AskToContinueTournament @ 0x8230FF30 | size: 0x230 */
void pongFrontendContext::AskToContinueTournament(int controller) {
    m_continuedController = kNoController;
    if (!g_pTourneySaveData->CanContinue(controller)) {
        return;
    }
    const gdTourneySaveValues& values = g_pTourneySaveData->m_values[controller];
    const dialogRequest request = MakeRequest(this, OnContinueAnswer, kTournamentDialogType,
                                              DIALOG_CONTINUE_TOURNAMENT, 17, 3, controller);

    char name[0x40];
    char opponent[0x40];
    char circuit[0x40];
    char format[0x400];
    char text[0x400];
    GetCharacterName(name, sizeof(name), values.m_character);
    GetCharacterName(opponent, sizeof(opponent), values.m_opponents[values.m_nextMatch]);
    GetText(circuit, sizeof(circuit), "circuit_%d", values.m_difficulty);
    char id[0x10];
    rage_snprintf(id, sizeof(id), "dialog_%d", DIALOG_CONTINUE_TOURNAMENT);
    CopyLocalizedText(id, format, sizeof(format));
    rage_snprintf(text, sizeof(text), format, values.m_nextMatch + 1, circuit, name, opponent);
    ShowDialog(request, text);
}

/** pongFrontendContext::OnContinueAnswer @ 0x82310160 | size: 0xB0 */
void pongFrontendContext::OnContinueAnswer(pongFrontendContext* context) {
    const int controller = g_pDialogManager->m_unk10;
    switch (g_pDialogManager->m_unk0C) {
    case ANSWER_1:
        context->m_continuedController = controller;
        break;
    case ANSWER_2:
        context->AskToDeleteTournament(controller);
        break;
    case ANSWER_3: {
        FlashLock lock(context->m_pHud);
        context->m_pHud->GetFlashContext()->SetInt("GLOBAL_GOTO_STATE", hudFrontEnd::PAGE_MAIN_MENU);
        break;
    }
    default:
        break;
    }
}

/** pongFrontendContext::AskToDeleteTournament @ 0x82310210 | size: 0x148 */
void pongFrontendContext::AskToDeleteTournament(int controller) {
    ShowDialog(MakeRequest(this, OnDeleteAnswer, kTournamentDialogType, DIALOG_DELETE_TOURNAMENT, 1, 2, controller),
               nullptr);
}

/** pongFrontendContext::OnDeleteAnswer @ 0x82310358 | size: 0x78 */
void pongFrontendContext::OnDeleteAnswer(pongFrontendContext* context) {
    const int controller = g_pDialogManager->m_unk10;
    if (g_pDialogManager->m_unk0C == ANSWER_1) {
        g_pTourneySaveData->Clear(controller);
        g_pSaveFile->SetRequest(controller, pongSaveFile::REQUEST_SAVE_IF_LOADED);
    } else if (g_pDialogManager->m_unk0C == ANSWER_2) {
        context->AskToContinueTournament(controller);
    }
}
