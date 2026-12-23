/**
 * pong_save_file.cpp — loads and saves the profiles of four users and the settings
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * g_pMemcardControl works on the files; here is what the game wants from it and what the
 * user is asked when something goes wrong.
 */

#include "pong_save_file.hpp"

#include <cstring>

#include "game/data/gd_options_data.hpp"
#include "game/data/gd_save_values.hpp"
#include "game/data/gd_stats_mgr.hpp"
#include "game/data/gd_stats_profile.hpp"
#include "game/data/gd_unlock_mgr.hpp"
#include "game/dialog/dialog_manager.hpp"
#include "game/match/pong_overlays.hpp"
#include "game/misc/pong_config.hpp"
#include "game/network/pong_net_events.hpp"
#include "game/save/mc_memcard.hpp"
#include "rage/fiAssetManager.hpp"
#include "rage/fiStreamBuf.h"
#include "rage/game_loop_types.h"
#include "rage/par_manager.hpp"
#include "rage/save_game.hpp"
#include "rage/sys_param.hpp"
#include "ui/localized_text.hpp"
#include "rage/network/rl_gamer.hpp"

extern gameLoop* g_pShell;                  // @ 0x825EAB30
extern void* g_pGameData;                   // @ 0x825EAB28
extern void* g_pLiveManager;                // @ 0x8271A7B0
mcMemcardControl* g_pMemcardControl = nullptr;                                        // @ 0x8271A7C0

extern "C" {
void rage_DebugLog(const char* format, ...);                                          // @ 0x8240E6D0, empty in this build
char* rage_snprintf(char* text, size_t size, const char* format, ...);                // @ 0x820C0B40
int32_t MultiByteToWideChar(uint32_t codePage, uint32_t flags, const char* text, int length, char16_t* out,
                            int outLength);                                           // @ 0x82566FA8
int io_Input_poll_9D68(void* gameData);                                               // @ 0x821C9D68
}

/** The texts and buttons of a dialog. Those for the settings are different. */
struct pongSaveFile::Question {
    int32_t m_userText;
    int32_t m_settingsText;
    int32_t m_userUnk10;
    int32_t m_settingsUnk10;
    int32_t m_unk14;
};

namespace {

enum : int {
    MESSAGE_USER_SIGNED_IN = 0x200E,
    MESSAGE_USER_SIGNED_OUT = 0x200F,
    MESSAGE_PROFILE_LOADED = 0x2010,
    MESSAGE_SETTINGS_LOADED = 0x2011,
    MESSAGE_SETTINGS_SAVED = 0x2012,
};

enum DialogAnswer : int32_t {
    ANSWER_1 = 1,       // for the first button, "choose a device" in most dialogs here
    ANSWER_3 = 3,       // for the third, "try again"
};

constexpr int kBufferSize = 0x4000;
uint8_t s_buffer[kBufferSize];                                  // @ 0x825EE698  the file in memory
const char kFileLabel[] = "SAVEFILE";                           // @ 0x8204D9A0

sysParam s_disableOption("disablesavegames");                   // @ 0x825CB0C8

/** Reads a text of the language as UTF-16. Inlined by the original. */
void GetWideText(const char* stringId, char16_t (&out)[pongSaveFile::NAME_LENGTH]) {
    constexpr uint32_t UTF8_CODE_PAGE = 65001;
    char text[pongSaveFile::NAME_LENGTH];
    CopyLocalizedText(stringId, text, sizeof(text));
    MultiByteToWideChar(UTF8_CODE_PAGE, 0, text, -1, out, pongSaveFile::NAME_LENGTH);
}

/** One local gamer of the live manager, or null. */
const uint8_t* GetGamer(int user) {
    constexpr int kFirstGamer = 0x18DA0, kGamerSize = 0xAE0;
    return static_cast<unsigned>(user) < pongSaveFile::USER_COUNT
               ? static_cast<const uint8_t*>(g_pLiveManager) + kFirstGamer + user * kGamerSize
               : nullptr;
}

/** True for a guest, who has the XUID of an online user with a number in two of its bits. */
bool IsGuest(const uint8_t* gamer) {
    uint64_t xuid;
    memcpy(&xuid, gamer + 0x70, sizeof(xuid));
    return ((xuid >> 48) & 0xF) == 9 && ((xuid >> 48) & 0xC0) != 0;
}

}  // namespace

/**
 * mcSegmentContainer::Save @ 0x8221EE40 | size: 0x178
 *
 * The compiler gave the original the buffer of its only caller, 0x4000 bytes at 0x825EE698,
 * as a constant.
 */
int mcSegmentContainer::Save(rage::parStructure& structure, int slot, void* buffer, int bufferSize) {
    for (int i = 0; i < m_segments.GetCount(); ++i) {
        m_segments[i]->StoreProfile(slot);
    }

    char fileName[0x80];
    rage_snprintf(fileName, sizeof(fileName), "memory:$%p,%d,%d:%s", buffer, bufferSize, 0, kFileLabel);
    fiStreamBuf* const stream = fiAssetManager_Create(&g_assetManager, fileName, "");

    rage::parTree* const tree = new rage::parTree;
    tree->m_root = structure.BuildTree();
    const bool isSaved = g_parManager->SaveTree(stream, tree, rage::parManager::TYPE_RBF);
    delete tree;

    const int size = isSaved ? static_cast<int>(stream->m_basePosition) + stream->m_cursor : -1;
    if (stream != nullptr) {
        fiStreamBuf_Close(stream);
    }
    return size;
}

// ── pongSaveFile ────────────────────────────────────────────────────────────

/** pongSaveFile::pongSaveFile @ 0x821C5090 | size: 0x180 */
pongSaveFile::pongSaveFile() {
    RegisterMessageSink(this);
    GetWideText("savegame_displayname", m_gameName);
    GetWideText("settings_displayname", m_settingsName);
}

/**
 * pongSaveFile::OnMessage @ 0x821C7680 | size: 0x9C
 *
 * Forgets the state of a user who signs in or out.
 */
void pongSaveFile::OnMessage(const pongMessage* message) {
    if (message->m_id != MESSAGE_USER_SIGNED_OUT && message->m_id != MESSAGE_USER_SIGNED_IN) {
        return;
    }
    int32_t user = 0;           // the original leaves this uninitialised
    Message_ReadArguments(message, "i", &user);

    Slot& slot = m_slots[user];
    slot.m_request = REQUEST_NONE;
    slot.m_isKnown = false;
    slot.m_isGuestTold = false;
}

/** True while the memory card works. */
bool pongSaveFile::IsBusy() const {
    return g_pMemcardControl->m_currentState != mcMemcardControl::STATE_IDLE;
}

/** pongSaveFile::HasWork @ 0x821045D0 | size: 0x60 */
bool pongSaveFile::HasWork() const {
    if (m_operation != OPERATION_NONE) {
        return true;
    }
    for (const Slot& slot : m_slots) {
        if (slot.m_request != REQUEST_NONE) {
            return true;
        }
    }
    return false;
}

/** pongSaveFile::AddGameData @ 0x822BC440 | size: 0x150 (was atSingleton_C440_g) */
void pongSaveFile::AddGameData() {
    gdOptionsValues::RegisterStructure();
    gdProfileOptionsValues::RegisterStructure();
    gdStatsProfileNamedGroup::RegisterStructure();
    gdStatsProfileGroup::RegisterStructure();
    gdStatsProfile::RegisterStructure();
    gdUnlockProfileRule::RegisterStructure();
    gdUnlockProfileItem::RegisterStructure();
    gdUnlockProfile::RegisterStructure();
    gdTourneySaveValues::RegisterStructure();
    gdTrainingSaveValues::RegisterStructure();

    mcFileSegment* const segments[] = {g_pOptionsData, g_pStatsMgr, g_pUnlockMgr, g_pTourneySaveData,
                                       g_pTrainingSaveData};
    for (mcFileSegment* const segment : segments) {
        m_segments.Append(16) = segment;
    }
    for (int slot = 0; slot < SLOT_COUNT; ++slot) {
        rage::parRTStructure& structure = m_slots[slot].m_structure;
        structure.m_name = "SAVEDATA";
        for (int i = 0; i < m_segments.GetCount(); ++i) {
            m_segments[i]->AddProfileTo(&structure, slot);
        }
    }
}

/** pongSaveFile::Update @ 0x821C52F0 | size: 0x538 */
void pongSaveFile::Update() {
    if (m_operation >= OPERATION_FIND && m_operation <= OPERATION_SEARCH) {
        if (IsBusy()) {
            return;
        }
        const bool isDone = g_pMemcardControl->m_operation.m_result == mcOperation::RESULT_SUCCEEDED;
        switch (m_operation) {
        case OPERATION_FIND:
            UpdateFind();
            break;
        case OPERATION_CHOOSE_TO_LOAD:
            isDone ? StartLoad() : AskNoDeviceToLoad();
            break;
        case OPERATION_CHOOSE_TO_SAVE:
            isDone ? StartSave(false, false) : AskNoDeviceToSave();
            break;
        case OPERATION_LOAD:
            UpdateLoad();
            break;
        case OPERATION_SEARCH:
            isDone ? StartSave(true, true) : AskDeviceLost();
            break;
        default:
            UpdateSave();
            break;
        }
    }

    CheckRequest(SLOT_SETTINGS);
    for (int user = 0; user < USER_COUNT; ++user) {
        CheckRequest(user);
    }
}

void pongSaveFile::UpdateFind() {
    const mcOperation::Result result = g_pMemcardControl->m_operation.m_result;
    if (result == mcOperation::RESULT_SUCCEEDED) {
        StartLoad();
    } else if (result == mcOperation::RESULT_FOUND_ON_MANY) {
        if (m_isSilent) {
            m_operation = OPERATION_NONE;
        } else {
            AskFoundOnMany();
        }
    } else if (m_isSilent || m_currentSlot == SLOT_SETTINGS) {
        m_operation = OPERATION_NONE;
    } else {
        AskNotFound();
    }
}

void pongSaveFile::UpdateLoad() {
    const mcOperation& operation = g_pMemcardControl->m_operation;
    if (operation.m_result != mcOperation::RESULT_SUCCEEDED) {
        HideStatus();
        if (m_isSilent) {
            m_operation = OPERATION_NONE;
        } else if (operation.m_result == mcOperation::RESULT_NO_DEVICE) {
            StartChooseToLoad();
        } else if (operation.m_result == mcOperation::RESULT_NOT_FOUND) {
            AskNotFoundOnDevice();
        } else {
            AskLoadFailed();
        }
        return;
    }

    bool isLoaded = false;
    const int slot = m_currentSlot;
    if (static_cast<int32_t>(operation.m_size) > 0) {
        char fileName[0x80];
        rage_snprintf(fileName, sizeof(fileName), "memory:$%p,%d,%d:%s", s_buffer, operation.m_size, 0, kFileLabel);
        isLoaded = g_parManager->LoadStructure(fileName, "", &m_slots[slot].m_structure);
        for (int i = 0; i < m_segments.GetCount(); ++i) {
            m_segments[i]->RestoreProfile(slot);
        }
    }
    HideStatus();
    if (!isLoaded) {
        // Silent, the original stays in this operation and tries to read the buffer again and again.
        if (!m_isSilent) {
            AskFileDamaged();
        }
        return;
    }

    m_operation = OPERATION_NONE;
    m_slots[m_currentSlot].m_isKnown = true;
    if (!m_isSilent) {
        if (m_currentSlot == SLOT_SETTINGS) {
            PostGameMessage(MESSAGE_SETTINGS_LOADED, 0x40, 0, nullptr);
        } else {
            int32_t user = m_currentSlot;
            PostGameMessage(MESSAGE_PROFILE_LOADED, 0x80, 1, &user);
        }
    }
}

void pongSaveFile::UpdateSave() {
    const mcOperation::Result result = g_pMemcardControl->m_operation.m_result;
    if (result == mcOperation::RESULT_SUCCEEDED || result == mcOperation::RESULT_ICON_SAVED) {
        m_operation = OPERATION_NONE;
        m_slots[m_currentSlot].m_isKnown = true;
        if (m_currentSlot == SLOT_SETTINGS) {
            HideStatus();
            PostGameMessage(MESSAGE_SETTINGS_SAVED, 0x40, 0, nullptr);
        } else if (result == mcOperation::RESULT_ICON_SAVED) {
            TellSaved();
        } else {
            HideStatus();
        }
        return;
    }

    HideStatus();
    if (result == mcOperation::RESULT_NO_DEVICE) {
        if (m_operation == OPERATION_SAVE_KNOWN) {
            StartSearch();
        } else {
            StartChooseToSave();
        }
    } else if (result == mcOperation::RESULT_ALREADY_EXISTS) {
        AskOverwrite();
    } else {
        AskSaveFailed();
    }
}

/** pongSaveFile::CheckRequest @ 0x821C5828 | size: 0x318 */
void pongSaveFile::CheckRequest(int index) {
    Slot& slot = m_slots[index];
    if (m_operation != OPERATION_NONE || slot.m_request == REQUEST_NONE) {
        return;
    }

    bool isSignedIn = true;
    bool isGuest = false;
    if (index != SLOT_SETTINGS) {
        const uint8_t* const gamer = GetGamer(index);
        isSignedIn = gamer != nullptr && reinterpret_cast<const rage::rlGamer*>(gamer)->IsSignedIn();
        isGuest = isSignedIn && IsGuest(gamer);
    }

    const Request request = slot.m_request;
    if (!isSignedIn) {
        rage_DebugLog("Rejecting save game request[ %d ], for user[ %d ], not signed in!", request, index);
    } else if (isGuest) {
        if (!slot.m_isGuestTold) {
            TellGuest(index);
            slot.m_isGuestTold = true;
        }
    } else if (!s_disableOption.IsSet()) {
        switch (request) {
        case REQUEST_LOAD:
            m_currentSlot = index;
            StartFind();
            break;
        case REQUEST_SAVE:
            m_currentSlot = index;
            if (slot.m_isKnown) {
                StartSave(true, true);
            } else {
                AskSaveUnknown();
            }
            break;
        case REQUEST_SAVE_IF_LOADED:
            m_currentSlot = index;
            if (slot.m_isKnown) {
                StartSave(true, true);
            }
            break;
        case REQUEST_CHOOSE_AND_SAVE:
            m_currentSlot = index;
            StartChooseToSave();
            break;
        case REQUEST_CHOOSE_AND_LOAD:
            m_currentSlot = index;
            StartChooseToLoad();
            break;
        default:
            break;
        }
    }
    slot.m_request = REQUEST_NONE;
}

// ── Starting the memory card ────────────────────────────────────────────────

/** Tells the memory card whose file it is about. */
void pongSaveFile::SetFile() {
    mcOperation& operation = g_pMemcardControl->m_operation;
    operation.m_user = m_currentSlot;
    operation.m_contentType = m_currentSlot == SLOT_SETTINGS ? 3 : 1;
    strncpy(operation.m_fileName, g_pConfig->GetSaveFileName(), sizeof(operation.m_fileName));
}

void pongSaveFile::SetFileWithName() {
    SetFile();
    const char16_t* const name = m_currentSlot == SLOT_SETTINGS ? m_settingsName : m_gameName;
    uint16_t* const out = g_pMemcardControl->m_operation.m_displayName;
    int length = 0;
    while (length < NAME_LENGTH && name[length] != 0) {
        out[length] = name[length];
        ++length;
    }
    for (; length < NAME_LENGTH; ++length) {
        out[length] = 0;
    }
}

void pongSaveFile::SetBuffer(int32_t size) {
    g_pMemcardControl->m_operation.m_data = s_buffer;
    g_pMemcardControl->m_operation.m_size = static_cast<uint32_t>(size);
}

/** pongSaveFile::StartFind @ 0x821C5B40 | size: 0x88 */
void pongSaveFile::StartFind() {
    SetFile();
    g_pMemcardControl->SetNextState(mcMemcardControl::STATE_FIND);
    m_operation = OPERATION_FIND;
}

/** pongSaveFile::StartChooseToLoad @ 0x821C5BC8 | size: 0x58 */
void pongSaveFile::StartChooseToLoad() {
    g_pMemcardControl->m_operation.m_user = m_currentSlot;
    g_pMemcardControl->m_operation.m_size = 0;
    g_pMemcardControl->SetNextState(mcMemcardControl::STATE_SELECT);
    m_operation = OPERATION_CHOOSE_TO_LOAD;
}

/** pongSaveFile::StartChooseToSave @ 0x821C5C20 | size: 0x68 */
void pongSaveFile::StartChooseToSave() {
    g_pMemcardControl->m_operation.m_user = m_currentSlot;
    g_pMemcardControl->m_operation.m_size = m_currentSlot == SLOT_SETTINGS ? 0x400 : kBufferSize;
    g_pMemcardControl->SetNextState(mcMemcardControl::STATE_SELECT);
    m_operation = OPERATION_CHOOSE_TO_SAVE;
}

/** pongSaveFile::StartLoad @ 0x821C5C88 | size: 0xF8 */
void pongSaveFile::StartLoad() {
    memset(s_buffer, 0, sizeof(s_buffer));
    if (!m_isSilent) {
        g_pShellContext->ShowStatus(m_currentSlot, 0, m_currentSlot == SLOT_SETTINGS ? "stxt_shell_loading_settings"
                                                                                     : "stxt_shell_loading");
    }
    SetFileWithName();
    SetBuffer(kBufferSize);
    g_pMemcardControl->SetNextState(mcMemcardControl::STATE_LOAD);
    m_operation = OPERATION_LOAD;
}

/** pongSaveFile::StartSave @ 0x821C5D80 | size: 0x158 */
void pongSaveFile::StartSave(bool isKnown, bool canOverwrite) {
    memset(s_buffer, 0, sizeof(s_buffer));
    const int size = Save(m_slots[m_currentSlot].m_structure, m_currentSlot, s_buffer, kBufferSize);
    if (size <= 0) {
        AskSaveFailed();
        return;
    }
    if (!m_isSilent) {
        g_pShellContext->ShowStatus(m_currentSlot, 0, m_currentSlot == SLOT_SETTINGS ? "stxt_shell_saving_settings"
                                                                                     : "stxt_shell_saving");
    }
    SetFileWithName();
    SetBuffer(size);
    g_pMemcardControl->m_operation.m_savesIcon = true;
    g_pMemcardControl->m_operation.m_canOverwrite = canOverwrite;
    g_pMemcardControl->SetNextState(mcMemcardControl::STATE_SAVE);
    m_operation = isKnown ? OPERATION_SAVE_KNOWN : OPERATION_SAVE;
}

/** pongSaveFile::StartSearch @ 0x821C5ED8 | size: 0x88 */
void pongSaveFile::StartSearch() {
    SetFile();
    g_pMemcardControl->SetNextState(mcMemcardControl::STATE_SEARCH);
    m_operation = OPERATION_SEARCH;
}

/** pongSaveFile::HideStatus @ 0x821C4FB0 | size: 0xE0 */
void pongSaveFile::HideStatus() {
    if (!m_isSilent) {
        g_pShellContext->ShowStatus(-1, -1, nullptr);
    }
}

// ── Dialogs ─────────────────────────────────────────────────────────────────

void pongSaveFile::ShowDialog(dialogRequest& dialog, int slot) {
    dialog.m_type = slot == SLOT_SETTINGS ? 4 : 3;
    dialog.m_controller = slot;
    dialog.m_unk34 = !(g_pShell->m_bClearStencil && io_Input_poll_9D68(g_pGameData));
    g_pDialogManager->Add(dialog, true, nullptr);
    g_pDialogManager->EnterDialogState();
}

/** Shows a dialog about the current slot. */
void pongSaveFile::Ask(const Question& question, void (*onAnswer)(pongSaveFile*), Operation operation) {
    const bool isSettings = m_currentSlot == SLOT_SETTINGS;
    dialogRequest dialog;
    dialog.m_dialogId = isSettings ? question.m_settingsText : question.m_userText;
    dialog.m_promptText = isSettings ? question.m_settingsUnk10 : question.m_userUnk10;
    dialog.m_buttonCount = question.m_unk14;
    dialog.m_callback.m_object = this;
    dialog.m_callback.m_function = reinterpret_cast<void*>(onAnswer);
    dialog.m_callback.m_kind = netCallback::kPlain;
    ShowDialog(dialog, m_currentSlot);
    m_operation = operation;
}

/** pongSaveFile::AskNotFound @ 0x821C5F60 | size: 0x1A8 */
void pongSaveFile::AskNotFound() {
    Ask({37, 37, 7, 23, 3}, OnNotFoundAnswer, ASK_NOT_FOUND);
}

/** pongSaveFile::AskFoundOnMany @ 0x821C6140 | size: 0x1B0 */
void pongSaveFile::AskFoundOnMany() {
    Ask({38, 53, 13, 13, 2}, OnChooseToLoadAnswer, ASK_FOUND_ON_MANY);
}

/** pongSaveFile::AskNoDeviceToLoad @ 0x821C6320 | size: 0x1B0 */
void pongSaveFile::AskNoDeviceToLoad() {
    Ask({39, 54, 13, 13, 2}, OnChooseToLoadAnswer, ASK_NO_DEVICE_TO_LOAD);
}

/** pongSaveFile::AskNoDeviceToSave @ 0x821C64D0 | size: 0x1B0 */
void pongSaveFile::AskNoDeviceToSave() {
    Ask({40, 55, 14, 14, 2}, OnChooseToSaveAnswer, ASK_NO_DEVICE_TO_SAVE);
}

/** pongSaveFile::AskFileDamaged @ 0x821C6680 | size: 0x1C0 */
void pongSaveFile::AskFileDamaged() {
    Ask({41, 56, 9, 22, 3}, OnLoadProblemAnswer, ASK_FILE_DAMAGED);
}

/** pongSaveFile::AskLoadFailed @ 0x821C6840 | size: 0x1C0 */
void pongSaveFile::AskLoadFailed() {
    Ask({42, 57, 9, 22, 3}, OnLoadProblemAnswer, ASK_LOAD_FAILED);
}

/** pongSaveFile::AskNotFoundOnDevice @ 0x821C6A00 | size: 0x1C0 */
void pongSaveFile::AskNotFoundOnDevice() {
    Ask({181, 182, 9, 22, 3}, OnLoadProblemAnswer, ASK_NOT_FOUND_ON_DEVICE);
}

/** pongSaveFile::AskSaveFailed @ 0x821C6BF8 | size: 0x1B0 */
void pongSaveFile::AskSaveFailed() {
    Ask({43, 58, 14, 14, 2}, OnChooseToSaveAnswer, ASK_SAVE_FAILED);
}

/** pongSaveFile::TellSaved @ 0x821C6DA8 | size: 0x190 */
void pongSaveFile::TellSaved() {
    Ask({162, 162, 3, 3, 1}, OnSavedSeen, TELL_SAVED);
}

/** pongSaveFile::AskSaveUnknown @ 0x821C6F50 | size: 0x1A8 */
void pongSaveFile::AskSaveUnknown() {
    Ask({161, 61, 1, 1, 2}, OnChooseToSaveAnswer, ASK_SAVE_UNKNOWN);
}

/** pongSaveFile::AskDeviceLost @ 0x821C7128 | size: 0x1C0 */
void pongSaveFile::AskDeviceLost() {
    Ask({75, 78, 7, 23, 3}, OnDeviceLostAnswer, ASK_DEVICE_LOST);
}

/** pongSaveFile::AskOverwrite @ 0x821C7320 | size: 0x1A8 */
void pongSaveFile::AskOverwrite() {
    Ask({76, 79, 16, 16, 3}, OnOverwriteAnswer, ASK_OVERWRITE);
}

/** pongSaveFile::TellGuest @ 0x821C7530 | size: 0x150 */
void pongSaveFile::TellGuest(int slot) {
    dialogRequest dialog;
    dialog.m_dialogId = 175;
    dialog.m_promptText = 3;
    ShowDialog(dialog, slot);
}

/** pongSaveFile::OnNotFoundAnswer @ 0x821C6108 | size: 0x38 */
void pongSaveFile::OnNotFoundAnswer(pongSaveFile* file) {
    if (g_pDialogManager->m_unk0C == ANSWER_1) {
        file->StartChooseToSave();
    } else if (g_pDialogManager->m_unk0C == ANSWER_3) {
        file->StartFind();
    } else {
        file->m_operation = OPERATION_NONE;
    }
}

/** pongSaveFile::OnChooseToLoadAnswer @ 0x821C62F0 | size: 0x30 */
void pongSaveFile::OnChooseToLoadAnswer(pongSaveFile* file) {
    if (g_pDialogManager->m_unk0C == ANSWER_1) {
        file->StartChooseToLoad();
    } else {
        file->m_operation = OPERATION_NONE;
    }
}

/** pongSaveFile::OnLoadProblemAnswer @ 0x821C6BC0 | size: 0x38 */
void pongSaveFile::OnLoadProblemAnswer(pongSaveFile* file) {
    if (g_pDialogManager->m_unk0C == ANSWER_1) {
        file->StartChooseToSave();
    } else if (g_pDialogManager->m_unk0C == ANSWER_3) {
        file->StartChooseToLoad();
    } else {
        file->m_operation = OPERATION_NONE;
    }
}

/** pongSaveFile::OnSavedSeen @ 0x821C6F38 | size: 0x18 */
void pongSaveFile::OnSavedSeen(pongSaveFile* file) {
    file->m_operation = OPERATION_NONE;
    file->HideStatus();
}

/** pongSaveFile::OnChooseToSaveAnswer @ 0x821C70F8 | size: 0x30 */
void pongSaveFile::OnChooseToSaveAnswer(pongSaveFile* file) {
    if (g_pDialogManager->m_unk0C == ANSWER_1) {
        file->StartChooseToSave();
    } else {
        file->m_operation = OPERATION_NONE;
    }
}

/** pongSaveFile::OnDeviceLostAnswer @ 0x821C72E8 | size: 0x38 */
void pongSaveFile::OnDeviceLostAnswer(pongSaveFile* file) {
    if (g_pDialogManager->m_unk0C == ANSWER_1) {
        file->StartChooseToSave();
    } else if (g_pDialogManager->m_unk0C == ANSWER_3) {
        file->StartSearch();
    } else {
        file->m_operation = OPERATION_NONE;
    }
}

/** pongSaveFile::OnOverwriteAnswer @ 0x821C74C8 | size: 0x68 */
void pongSaveFile::OnOverwriteAnswer(pongSaveFile* file) {
    if (g_pDialogManager->m_unk0C == ANSWER_1) {
        file->StartChooseToSave();
    } else if (g_pDialogManager->m_unk0C == ANSWER_3) {
        file->StartSave(g_saveGameUsers[file->m_currentSlot].GetDevice() != 0, true);
    } else {
        file->m_operation = OPERATION_NONE;
    }
}
