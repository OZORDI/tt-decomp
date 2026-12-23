/**
 * dialog_manager.cpp — the dialogs that wait to be shown
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "dialog_manager.hpp"

#include <cstdio>
#include <cstring>

#include "game/match/pong_states_internal.hpp"
#include "ui/localized_text.hpp"

namespace {

enum DialogMessage : uint16_t {
    MESSAGE_USER_SIGNED_IN = 0x200E,
    MESSAGE_USER_SIGNED_OUT = 0x200F,
    MESSAGE_JOIN_FROM_HUD_REQUESTED = 0x2019,
    MESSAGE_USER_SIGNED_OFFLINE = 0x201B,
    MESSAGE_TERMINATE_ALL_DIALOGS = 0x201C,
    MESSAGE_TERMINATE_DIALOG = 0x201D,
};

// These stay when the user loses the connection.
enum { DIALOG_ID_A0 = 0xA0, DIALOG_ID_B9 = 0xB9 };

// Types that are about one user and go away when another one signs in.
bool DependsOnUser(int type) {
    return type == 1 || type == 3 || type == 5 || type == 8;
}

bool DependsOnConnection(const dialogRequest& dialog) {
    return dialog.m_dialogId != DIALOG_ID_A0 && dialog.m_dialogId != DIALOG_ID_B9 &&
           (dialog.m_type == 6 || dialog.m_type == DIALOG_TYPE_JOIN);
}

}  // namespace

/** dialogPage::dialogPage @ 0x822EC5C0 | size: 0x1A0 */
dialogPage::dialogPage(const dialogRequest& request, const char* text) : dialogRequest(request) {
    char key[16];
    if (text != nullptr) {
        char* end = m_text;
        while (end < m_text + sizeof(m_text) - 1 && *text != '\0') {
            *end++ = *text++;
        }
        *end = '\0';
    } else {
        snprintf(key, sizeof(key), "dialog_%d", m_dialogId);
        CopyLocalizedText(key, m_text, sizeof(m_text));
    }
    snprintf(key, sizeof(key), "dialog_title_%d", m_type);
    CopyLocalizedText(key, m_title, sizeof(m_title));
    m_unk460[0] = '\0';
}

/** dialogManager::dialogManager @ 0x822EC7F8 | size: 0x104 */
dialogManager::dialogManager() {
    memset(m_lineCounts, 0, sizeof(m_lineCounts));
}

/** dialogManager::EnterDialogState @ 0x822ECB90 | size: 0x4C */
void dialogManager::EnterDialogState() {
    if (m_typeCount < 1) {
        rage_debugLog("Tried to enter dialog state, but there are no dialogs types to show!");
        return;
    }
    if (g_pShell->m_currentState != GAME_STATE_DIALOG && g_pShell->m_requestedState != GAME_STATE_DIALOG) {
        fsmMachine_SetNextState(g_pShell, GAME_STATE_DIALOG);
    }
}

/** dialogManager::Add @ 0x822ECBE0 | size: 0x104 */
void dialogManager::Add(const dialogRequest& request, bool compare, const char* text) {
    if (compare) {
        EnableType(request.m_type);
        dialogPage first;
        if (Find(first, DIALOG_TYPE_ANY, DIALOG_CONTROLLER_ANY)) {
            m_bIsMoreImportant = request.m_priority > first.m_priority;
        }
    }
    if (Contains(request.m_type, request.m_dialogId)) {
        return;
    }
    if (m_list.m_count >= kMaxPages - 1) {
        rage_debugLog("Cannot add anymore pages to pages stack!");
        return;
    }
    m_list.m_pages[m_list.m_count++] = dialogPage(request, text);
}

bool dialogManager::IsTypeEnabled(int type) const {
    for (int i = 0; i < m_typeCount; ++i) {
        if (m_types[i] == type) {
            return true;
        }
    }
    return false;
}

/** dialogManager::EnableType @ 0x822ECCE8 | size: 0x7C */
void dialogManager::EnableType(int type) {
    if (!IsTypeEnabled(type) && m_typeCount < kMaxTypes) {
        m_types[m_typeCount++] = type;
    }
}

/** dialogManager::Find @ 0x822ECD68 | size: 0x164 */
bool dialogManager::Find(dialogPage& page, int type, int controller) {
    m_bIsMoreImportant = false;
    int found = -1;
    for (int i = 0; i < m_list.m_count; ++i) {
        const dialogPage& candidate = m_list.m_pages[i];
        const bool typeMatches = type < 0 ? IsTypeEnabled(candidate.m_type) : candidate.m_type == type;
        const bool controllerMatches = controller < 0 || candidate.m_controller == controller;
        if (typeMatches && controllerMatches &&
            (found == -1 || candidate.m_priority > m_list.m_pages[found].m_priority)) {
            found = i;
        }
    }
    if (found < 0) {
        return false;
    }
    page = m_list.m_pages[found];
    return true;
}

/** dialogManager::Remove @ 0x822ECED0 | size: 0x110. The page after a removed one is not looked at. */
void dialogManager::Remove(int type, int dialogId) {
    for (int i = 0; i < m_list.m_count; ++i) {
        if (m_list.m_pages[i].m_type == type && m_list.m_pages[i].m_dialogId == dialogId) {
            m_list.RemoveAt(i);
        }
    }
    if (!IsTypeEnabled(type)) {
        return;
    }
    int count = 0;
    for (int i = 0; i < m_list.m_count; ++i) {
        if (m_list.m_pages[i].m_type == type) {
            ++count;
        }
    }
    if (count < 1) {
        DisableType(type);
    }
}

/** dialogManager::DisableType @ 0x822ECFE0 | size: 0x8C */
void dialogManager::DisableType(int type) {
    for (int i = 0; i < m_typeCount; ++i) {
        if (m_types[i] == type) {
            for (int k = i; k < m_typeCount; ++k) {
                m_types[k] = m_types[k + 1];
            }
            --m_typeCount;
        }
    }
}

/** dialogManager::Contains @ 0x822ED070 | size: 0x54 */
bool dialogManager::Contains(int type, int dialogId) const {
    for (int i = 0; i < m_list.m_count; ++i) {
        if (m_list.m_pages[i].m_type == type && m_list.m_pages[i].m_dialogId == dialogId) {
            return true;
        }
    }
    return false;
}

/** dialogManager::OnMessage @ 0x822ED0C8 | size: 0x260 */
void dialogManager::OnMessage(const pongMessage* message) {
    int32_t controller;
    switch (message->m_id) {
    case MESSAGE_USER_SIGNED_IN:
    case MESSAGE_USER_SIGNED_OUT:
        Message_ReadArguments(message, "i", &controller);
        for (int i = 0; i < m_list.m_count; ++i) {
            dialogPage& page = m_list.m_pages[i];
            if (page.m_controller == controller && DependsOnUser(page.m_type)) {
                page.m_timeLeft = 0.0f;
            }
        }
        break;

    case MESSAGE_JOIN_FROM_HUD_REQUESTED:
        CloseForJoin();
        break;

    case MESSAGE_USER_SIGNED_OFFLINE:
        Message_ReadArguments(message, "i", &controller);
        CloseOnlineDialogs(controller);
        break;

    case MESSAGE_TERMINATE_ALL_DIALOGS:
        for (int i = 0; i < m_list.m_count; ++i) {
            m_list.m_pages[i].m_timeLeft = 0.0f;
        }
        break;

    case MESSAGE_TERMINATE_DIALOG: {
        int32_t type;
        int32_t dialogId;
        Message_ReadArguments(message, "ii", &type, &dialogId);
        Close(type, dialogId);
        break;
    }
    }
}

/** dialogManager::CloseForJoin @ 0x822ED328 | size: 0x12C */
void dialogManager::CloseForJoin() {
    for (int i = 0; i < m_list.m_count; ++i) {
        if (m_list.m_pages[i].m_type != DIALOG_TYPE_JOIN) {
            m_list.m_pages[i].m_timeLeft = 0.0f;
        }
    }
}

/** dialogManager::CloseOnlineDialogs @ 0x822ED458 | size: 0x1E0 */
void dialogManager::CloseOnlineDialogs(int controller) {
    for (int i = 0; i < m_list.m_count; ++i) {
        if (m_list.m_pages[i].m_controller == controller && DependsOnConnection(m_list.m_pages[i])) {
            m_list.m_pages[i].m_timeLeft = 0.0f;
        }
    }
}

/** dialogManager::Close @ 0x822ED638 | size: 0x104 */
void dialogManager::Close(int type, int dialogId) {
    for (int i = 0; i < m_list.m_count; ++i) {
        if (m_list.m_pages[i].m_type == type && m_list.m_pages[i].m_dialogId == dialogId) {
            m_list.m_pages[i].m_timeLeft = 0.0f;
        }
    }
}

/** dialogManager::PageList::RemoveAt @ 0x822ED748 | size: 0x6C */
void dialogManager::PageList::RemoveAt(int index) {
    if (index < m_count) {
        for (int i = index; i < m_count; ++i) {
            m_pages[i] = m_pages[i + 1];
        }
        --m_count;
    }
}
