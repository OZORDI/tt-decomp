/**
 * gd_stats_mgr.cpp — owner of all statistics: loading, saving and the screen
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The counting is in gd_stats_counting.cpp. gdGameData's owner creates the groups after the manager.
 */

#include "gd_stats_mgr.hpp"

#include <cstdio>

#include "gd_char_data.hpp"
#include "gd_cr_data.hpp"
#include "gd_unlock_mgr.hpp"
#include "rage/fiAssetManager.hpp"
#include "rage/par_structure.hpp"
#include "ui/localized_text.hpp"

#include "../match/pong_message_ids.hpp"

extern void PostGameMessage(int messageId, int targets, int count, void* arguments);    // @ 0x8225E6E0
extern "C" void rage_DebugLog(const char* format, ...);     // @ 0x8240E6D0, no-op in the shipped game

namespace {

enum : uint32_t {
    TYPE_STATS_THRESHOLDS = 0x825C5B48,
    TYPE_LIST = 0x825C5B50,
};

const int kUnlockGroupCharacters = 0;
const int kMessageTargetsStats = 0x80;

bool IsController(int controller) {
    return static_cast<uint32_t>(controller) < gdStatsMgr::kControllerCount;
}

/** Copies as much as fits. The rest of the destination is left as it is. */
void CopyName(char (&destination)[0x20], const char* name) {
    char* end = destination;
    for (size_t left = sizeof(destination) - 1; left != 0 && *name != '\0'; --left) {
        *end++ = *name++;
    }
    *end = '\0';
}

/** Counts the integers and the floats in a group. */
void CountTypes(const gdStatValue& value, int& intCount, int& floatCount) {
    if (value.m_type == gdStatValue::TYPE_INT) {
        ++intCount;
    } else if (value.m_type == gdStatValue::TYPE_FLOAT) {
        ++floatCount;
    }
}

/** Adds a value to the end of a saved group. */
template <class SavedGroup> void Store(const gdStatValue& value, SavedGroup& saved) {
    if (value.m_type == gdStatValue::TYPE_INT) {
        saved.m_ints.Append() = value.m_int;
    } else if (value.m_type == gdStatValue::TYPE_FLOAT) {
        saved.m_floats.Append() = value.m_float;
    }
}

/** Takes a value from a saved group, from the place where the last one of its type was not. */
template <class SavedGroup>
void Restore(gdStatValue& value, const SavedGroup& saved, int& nextInt, int& nextFloat) {
    if (value.m_type == gdStatValue::TYPE_INT) {
        value.ApplyInt(saved.m_ints[nextInt++], gdStatValue::OP_SET);
    } else if (value.m_type == gdStatValue::TYPE_FLOAT) {
        value.ApplyFloat(saved.m_floats[nextFloat++], gdStatValue::OP_SET);
    }
}

}  // namespace

/** gdStatsMgr::gdStatsMgr @ 0x821E15B0 | size: 0x200 */
gdStatsMgr::gdStatsMgr() {}

/** gdStatsMgr::~gdStatsMgr @ 0x821E1800 | size: 0x218, deleting destructor @ 0x821E17B0 */
gdStatsMgr::~gdStatsMgr() {
    delete m_pThresholds;
    m_pThresholds = nullptr;
    delete m_pList;
    m_pList = nullptr;

    // The groups have no virtual destructor, so the values of the characters are never freed.
    for (int player = kPlayerCount - 1; player >= 0; --player) {
        ::operator delete(m_players[player].m_pMatch);
        m_players[player].m_pMatch = nullptr;
        ::operator delete(m_players[player].m_pGame);
        m_players[player].m_pGame = nullptr;
    }
    for (int controller = kControllerCount - 1; controller >= 0; --controller) {
        ::operator delete(m_sessions[controller]);
        m_sessions[controller] = nullptr;
    }
    for (int controller = kControllerCount - 1; controller >= 0; --controller) {
        for (gdStatsGroup*& group : m_groups[controller]) {
            ::operator delete(group);
            group = nullptr;
        }
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Settings
// ─────────────────────────────────────────────────────────────────────────────

void gdStatsMgr::Load() {
    for (int controller = 0; controller < kControllerCount; ++controller) {
        CreateGroups(m_groups[controller]);
        CreateSession(m_sessions[controller]);
        AllocateProfile(controller);
    }
    for (PlayerStats& stats : m_players) {
        CreateMatchGroups(stats);
    }
    LoadThresholds();
    LoadList();
}

/** gdStatsMgr::LoadThresholds @ 0x821E1A18 | size: 0x198 */
void gdStatsMgr::LoadThresholds() {
    const statsThresholdData statsThreshold;
    m_thresholdTree.AddNodeType(statsThreshold);  // creator @ 0x821E1080
    fiAssetManager_PushFolder(&g_assetManager, "$/tune/stats");
    rage_DebugLog("Loading stats data...");
    m_thresholdTree.Load("stats.xml", 0, 1);
    for (xmlNode* node = m_thresholdTree.m_pRoot->m_pFirstChild; node != nullptr && m_pThresholds == nullptr;
         node = node->m_pNextSibling) {
        if (node->IsType(TYPE_STATS_THRESHOLDS)) {
            m_pThresholds = static_cast<statsThresholdData*>(node);
        } else {
            rage_DebugLog("unknown node type found in %s: %s", "stats.xml", node->GetName());
        }
    }
    rage_DebugLog("Stats data load done...");
    --g_assetManager.m_folderDepth;
}

/** gdStatsMgr::LoadList @ 0x821E1BB0 | size: 0x218 */
void gdStatsMgr::LoadList() {
    const listItemData listItem;
    m_listTree.AddNodeType(listItem);  // creator @ 0x821E0F10
    const listData listNode;
    m_listTree.AddNodeType(listNode);  // creator @ 0x821E0FD0
    fiAssetManager_PushFolder(&g_assetManager, "$/tune/stats");
    rage_DebugLog("Loading stats list data...");
    m_listTree.Load("list.xml", 0, 1);
    for (xmlNode* node = m_listTree.m_pRoot->m_pFirstChild; node != nullptr && m_pList == nullptr;
         node = node->m_pNextSibling) {
        if (node->IsType(TYPE_LIST)) {
            m_pList = static_cast<listData*>(node);
        } else {
            rage_DebugLog("unknown node type found in %s: %s", "list.xml", node->GetName());
        }
    }
    rage_DebugLog("Stats list data load done...");
    --g_assetManager.m_folderDepth;
}

/** gdStatsMgr::CreateGroups @ 0x82217FC0 | size: 0x2D8 (was game_7FC0) */
void gdStatsMgr::CreateGroups(gdStatsGroup* (&groups)[GROUP_COUNT]) {
    groups[GROUP_OFFLINE_GENERAL] = new gdStatsOfflineGeneral;
    groups[GROUP_OFFLINE_HUMAN] = new gdStatsOfflineHumanCPU;
    groups[GROUP_OFFLINE_CPU] = new gdStatsOfflineHumanCPU;
    groups[GROUP_OFFLINE_CIRCUIT] = new gdStatsOfflineCircuit;
    groups[GROUP_OFFLINE_CHARACTER] = new gdStatsOfflineCharacter;
    groups[GROUP_ONLINE_GENERAL] = new gdStatsOnlineGeneral;
    for (int i = 0; i < GROUP_COUNT; ++i) {
        if (groups[i] == nullptr) {
            rage_DebugLog("Invalid Stats Group %d", i);
        }
    }
    for (gdStatsGroup* const pGroup : groups) {
        pGroup->Reset();
    }
}

/** gdStatsMgr::CreateSession @ 0x82218938 | size: 0xDC (was game_8938) */
void gdStatsMgr::CreateSession(gdStatsOfflineSession*& session) {
    session = new gdStatsOfflineSession;
    if (session == nullptr) {
        rage_DebugLog("Invalid Stats Group %d", 0);
    }
    session->Reset();
}

/** gdStatsMgr::CreateMatchGroups @ 0x821F2AC0 | size: 0x150 (was game_2AC0) */
void gdStatsMgr::CreateMatchGroups(PlayerStats& stats) {
    stats.m_pMatch = new gdStatsMatch;
    stats.m_pGame = new gdStatsGame;
    if (stats.m_pMatch == nullptr) {
        rage_DebugLog("Invalid Stats Group %d", 0);
    }
    if (stats.m_pGame == nullptr) {
        rage_DebugLog("Invalid Stats Group %d", 1);
    }
    stats.m_pMatch->Reset();
    stats.m_pGame->Reset();
}

// ─────────────────────────────────────────────────────────────────────────────
// Saved game
// ─────────────────────────────────────────────────────────────────────────────

/**
 * gdStatsMgr::AllocateProfile @ 0x821E1E40 | size: 0x328
 *
 * Makes the array of groups in 0x821E76E8; 0x821E0CE8 is the destructor of a group.
 */
void gdStatsMgr::AllocateProfile(int controller) {
    gdStatsProfile& profile = m_profiles[controller];

    int intCount = 0;
    int floatCount = 0;
    for (int i = 0; i < GROUP_COUNT; ++i) {
        if (i == GROUP_OFFLINE_CHARACTER) {
            continue;
        }
        gdStatsGroup* const group = m_groups[controller][i];
        const int valueCount = group->GetValueCount();
        for (int value = 0; value < valueCount; ++value) {
            CountTypes(*group->GetValue(value), intCount, floatCount);
        }
    }
    profile.m_values.m_ints.Create(static_cast<uint16_t>(intCount));
    profile.m_values.m_floats.Create(static_cast<uint16_t>(floatCount));

    const gdStatsOfflineCharacter* const characters = GetCharacters(controller);
    const int characterCount = characters->m_characterCount;
    profile.m_characters.Create(static_cast<uint16_t>(characterCount));
    for (int i = 0; i < characterCount; ++i) {
        gdStatsProfileNamedGroup& saved = profile.m_characters.Append();
        int characterIntCount = 0;
        int characterFloatCount = 0;
        for (const gdStatValue& value : characters->m_pCharacters[i]) {
            CountTypes(value, characterIntCount, characterFloatCount);
        }
        saved.m_ints.Create(static_cast<uint16_t>(characterIntCount));
        saved.m_floats.Create(static_cast<uint16_t>(characterFloatCount));
    }
}

/** gdStatsMgr::AddProfileTo @ 0x821E69A0 | size: 0x90 */
int gdStatsMgr::AddProfileTo(rage::parRTStructure* list, int controller) {
    if (IsController(controller)) {
        gdStatsProfile& profile = m_profiles[controller];
        rage::parMember* const member = list->AddStructure("STATS", profile.GetStructure());
        member->GetMemberData().m_offset = reinterpret_cast<uintptr_t>(&profile);
    }
    return 0;
}

/** gdStatsMgr::StoreProfile @ 0x821E6A30 | size: 0x508 */
void gdStatsMgr::StoreProfile(int controller) {
    if (!IsController(controller)) {
        return;
    }
    gdStatsProfile& profile = m_profiles[controller];

    profile.m_values.m_ints.Resize(0);
    profile.m_values.m_floats.Resize(0);
    for (int i = 0; i < GROUP_COUNT; ++i) {
        if (i == GROUP_OFFLINE_CHARACTER) {
            continue;
        }
        gdStatsGroup* const group = m_groups[controller][i];
        const int valueCount = group->GetValueCount();
        for (int value = 0; value < valueCount; ++value) {
            Store(*group->GetValue(value), profile.m_values);
        }
    }

    const gdStatsOfflineCharacter* const characters = GetCharacters(controller);
    const int characterCount = characters->m_characterCount;
    profile.m_characters.Resize(0);
    for (int i = 0; i < characterCount; ++i) {
        gdStatsProfileNamedGroup& saved = profile.m_characters.Append();
        saved.m_ints.Resize(0);
        saved.m_floats.Resize(0);
        const char* const name = g_pCharDataMgr->m_ppCharacters[i]->m_pCreature->m_modelNames[0][0];
        CopyName(saved.m_name, name);
        for (const gdStatValue& value : characters->m_pCharacters[i]) {
            Store(value, saved);
        }
    }
}

/** gdStatsMgr::RestoreProfile @ 0x821E6F38 | size: 0x238 */
void gdStatsMgr::RestoreProfile(int controller) {
    if (!IsController(controller)) {
        return;
    }
    const gdStatsProfile& profile = m_profiles[controller];

    int nextInt = 0;
    int nextFloat = 0;
    for (int i = 0; i < GROUP_COUNT; ++i) {
        if (i == GROUP_OFFLINE_CHARACTER) {
            continue;
        }
        gdStatsGroup* const group = m_groups[controller][i];
        const int valueCount = group->GetValueCount();
        for (int value = 0; value < valueCount; ++value) {
            Restore(*group->GetValue(value), profile.m_values, nextInt, nextFloat);
        }
    }

    const gdStatsOfflineCharacter* const characters = GetCharacters(controller);
    const int savedCount = profile.m_characters.GetCount();
    for (int i = 0; i < savedCount; ++i) {
        const gdStatsProfileNamedGroup& saved = profile.m_characters[i];
        const int character = g_pCharDataMgr->FindCharacter(saved.m_name);
        if (character < 0 || character >= characters->m_characterCount) {
            continue;
        }
        int nextCharacterInt = 0;
        int nextCharacterFloat = 0;
        for (gdStatValue& value : characters->m_pCharacters[character]) {
            Restore(value, saved, nextCharacterInt, nextCharacterFloat);
        }
    }

    UpdateFavorite(gdStatsOfflineGeneral::VALUE_MOST_CHOSEN, controller);
    UpdateFavorite(gdStatsOfflineGeneral::VALUE_MOST_MATCHES_WON, controller);
    UpdateFavorite(gdStatsOfflineGeneral::VALUE_MOST_MATCHES_LOST, controller);
    PostGameMessage(msgUI::kStatsChanged, kMessageTargetsStats, 1, &controller);
}

// ─────────────────────────────────────────────────────────────────────────────
// Screen
// ─────────────────────────────────────────────────────────────────────────────

/** gdStatsMgr::GetLineCount @ 0x821E7170 | size: 0x10 */
int gdStatsMgr::GetLineCount() {
    return m_pList->m_items.m_count;
}

/** gdStatsMgr::GetLines @ 0x821E7180 | size: 0x2A8 */
void gdStatsMgr::GetLines(int gamer, int firstLine, hudListLine* lines, int count) {
    const int lineCount = GetLineCount();
    for (int i = firstLine; i < firstLine + count && i < lineCount; ++i) {
        hudListLine& line = lines[i - firstLine];
        const listItemData& item = *m_pList->m_items[i];
        for (int column = 0; column < listItemData::kColumns; ++column) {
            line.m_columns[column].m_type = item.m_columns[column].m_type;
        }

        if (item.m_group < 0 || item.m_value < 0) {
            for (int column = 0; column < listItemData::kColumns; ++column) {
                if (item.m_columns[column].m_pText != nullptr) {
                    CopyLocalizedText(item.m_columns[column].m_pText, line.m_columns[column].m_text,
                                      sizeof(line.m_columns[column].m_text));
                }
            }
            continue;
        }

        // The first column has the name of the value, the last one the value.
        char textName[0x20];
        bool hasValue = true;
        switch (item.m_group) {
        case GROUP_OFFLINE_CPU:         // the names are those of GROUP_OFFLINE_HUMAN
            snprintf(textName, sizeof(textName), "stat_%d_%d", GROUP_OFFLINE_HUMAN, item.m_value);
            break;
        case GROUP_OFFLINE_CIRCUIT:
            snprintf(textName, sizeof(textName), "stat_%d_%d", GROUP_OFFLINE_CIRCUIT,
                     item.m_value % gdStatsOfflineCircuit::VALUES_PER_CIRCUIT);
            break;
        case GROUP_OFFLINE_CHARACTER:
            if (const char* text = item.m_columns[0].m_pText) {
                // The heading of a character
                const int character = GetCharacters(gamer)->GetCharacter(item.m_value);
                const char* const name = g_pCharDataMgr->m_ppCharacters[character]->m_pCreature->m_modelNames[0][0];
                if (g_pUnlockMgr->IsLocked(gamer, kUnlockGroupCharacters, name)) {
                    text = "stxt_label_locked";
                }
                CopyName(textName, text);
                hasValue = false;
            } else {
                snprintf(textName, sizeof(textName), "stat_%d_%d", GROUP_OFFLINE_CHARACTER,
                         item.m_value % gdStatsOfflineCharacter::VALUES_PER_CHARACTER);
            }
            break;
        default:
            snprintf(textName, sizeof(textName), "stat_%d_%d", item.m_group, item.m_value);
            break;
        }
        CopyLocalizedText(textName, line.m_columns[0].m_text, sizeof(line.m_columns[0].m_text));
        if (hasValue) {
            hudListLine::Column& column = line.m_columns[listItemData::kColumns - 1];
            m_groups[gamer][item.m_group]->GetText(column.m_text, sizeof(column.m_text), item.m_value);
        }
    }
}

/** gdStatsMgr::GetFirstRepeatDelay @ 0x821E7428 | size: 0x10 */
float gdStatsMgr::GetFirstRepeatDelay() {
    return m_pList->m_maxScrollDelay;
}

/** gdStatsMgr::GetShortestRepeatDelay @ 0x821E7438 | size: 0x10 */
float gdStatsMgr::GetShortestRepeatDelay() {
    return m_pList->m_minScrollDelay;
}

/** gdStatsMgr::GetRepeatAcceleration @ 0x821E7448 | size: 0x10 */
float gdStatsMgr::GetRepeatAcceleration() {
    return m_pList->m_scrollAcceleration;
}
