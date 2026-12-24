/**
 * gd_unlock_mgr.cpp — unlocking of characters, arenas, outfits and the rest
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "gd_unlock_mgr.hpp"

#include <cstddef>

#include "rage/par_register.hpp"
#include "rage/fiAssetManager.hpp"
#include "gd_game_data.hpp"
#include "gd_unlock_conditions.hpp"
#include "gd_unlock_internal.hpp"

extern void PostGameMessage(int messageId, int targets, int count, void* arguments);    // @ 0x8225E6E0

/** Tells the console that a gamer has an achievement. False when nobody is signed in there. */

// Descriptions of the saved classes for rage::par, made when the game starts.
rage::parStructure* g_pUnlockProfileStructure;              // @ 0x826064AC
rage::parStructure* g_pUnlockProfileRuleStructure;          // @ 0x826064B0
rage::parStructure* g_pUnlockProfileItemStructure;          // @ 0x826064B4

namespace {

// gdUnlockProfileRule
rage::parMemberStringData s_ruleNameMember = rage::parStringMember("Name", 0x20);              // @ 0x825C6000
rage::parMemberSimpleData s_ruleCount = rage::parSimpleMember("Count", rage::PAR_MEMBER_INT);  // @ 0x825C6010
rage::parMemberData* const s_ruleMembers[] = {&s_ruleNameMember, &s_ruleCount, nullptr};       // @ 0x825C6020

// gdUnlockProfileItem
rage::parMemberStringData s_itemNameMember = rage::parStringMember("Name", 0x20);                     // @ 0x825C602C
rage::parMemberSimpleData s_itemGroup = rage::parSimpleMember("Group", rage::PAR_MEMBER_INT);         // @ 0x825C603C
rage::parMemberSimpleData s_itemLocked = rage::parSimpleMember("Locked", rage::PAR_MEMBER_BOOL);      // @ 0x825C604C
rage::parMemberSimpleData s_itemReminder =            // @ 0x825C605C
    rage::parSimpleMember("FrontendReminder", rage::PAR_MEMBER_BOOL);
rage::parMemberSimpleData s_itemTourney = rage::parSimpleMember("Tourney", rage::PAR_MEMBER_BOOL);    // @ 0x825C606C
rage::parMemberSimpleData s_itemDialogId = rage::parSimpleMember("DialogID", rage::PAR_MEMBER_INT);   // @ 0x825C607C
rage::parMemberData* const s_itemMembers[] = {        // @ 0x825C608C
    &s_itemNameMember, &s_itemGroup, &s_itemLocked, &s_itemReminder, &s_itemTourney, &s_itemDialogId, nullptr,
};

// gdUnlockProfile
const int kElementFlags = rage::PAR_MEMBER_IS_POINTER | rage::PAR_MEMBER_CAN_CREATE;
rage::parMemberStructData s_rule = rage::parStructMember("Item", kElementFlags);    // @ 0x825C5F8C
rage::parMemberArrayData s_rules =                                                  // @ 0x825CB564
    rage::parArrayMember<gdUnlockProfileRule*>("Rules", &s_rule, rage::PAR_MEMBER_IS_POINTER);
rage::parMemberStructData s_item = rage::parStructMember("Item", kElementFlags);    // @ 0x825C5FC0
rage::parMemberArrayData s_items =                                                  // @ 0x825CB58C
    rage::parArrayMember<gdUnlockProfileItem*>("Items", &s_item, rage::PAR_MEMBER_IS_POINTER);
rage::parMemberData* const s_profileMembers[] = {&s_rules, &s_items, nullptr};      // @ 0x825C5FF4

enum Message {
    MESSAGE_ENTER_FRONTEND = 0x801,
    MESSAGE_ENTER_PRE_MATCH = 0x840,
    MESSAGE_ITEM_UNLOCKED = 0x2003,
    MESSAGE_GAMER_PICTURE_UNLOCKED = 0x2004,
    MESSAGE_USER_SIGNED_IN = 0x200E,
    MESSAGE_USER_SIGNED_OUT = 0x200F,
    MESSAGE_ACHIEVEMENTS_LOADED = 0x2016,
    MESSAGE_STATS_LOADED = 0x2018,
    MESSAGE_CHEAT_ENTERED = 0x201E,
    MESSAGE_STATS_POINT_UPDATED = 0x2020,
    MESSAGE_STATS_GAME_UPDATED = 0x2021,
    MESSAGE_STATS_MATCH_UPDATED = 0x2022,
    MESSAGE_STATS_CIRCUIT_UPDATED = 0x2023,
    MESSAGE_UNLOCKS_CHANGED = 0x2028,
};

const int kMessageTargets = 0x80;
const int kAchievementDialogId = 164;

void PostUnlocksChanged(int controller) {
    PostGameMessage(MESSAGE_UNLOCKS_CHANGED, kMessageTargets, 1, &controller);
}

/** The rest of the destination stays as it is. */
void CopyName(char (&destination)[0x20], const char* source) {
    char* out = destination;
    while (*source != '\0' && out < destination + sizeof(destination) - 1) {
        *out++ = *source++;
    }
    *out = '\0';
}

bool IsHuman(int player) {
    return g_pGameData->m_controlModes[player] == gdGameData::CONTROL_HUMAN;
}

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// Saved form
// ─────────────────────────────────────────────────────────────────────────────

/** gdUnlockProfileRule::GetStructure @ 0x821EDCA8 | size: 0xC */
rage::parStructure* gdUnlockProfileRule::GetStructure() const {
    return g_pUnlockProfileRuleStructure;
}

/** gdUnlockProfileItem::GetStructure @ 0x821EDCB8 | size: 0xC */
rage::parStructure* gdUnlockProfileItem::GetStructure() const {
    return g_pUnlockProfileItemStructure;
}

/** gdUnlockProfile::GetStructure @ 0x821C7788 | size: 0xC */
rage::parStructure* gdUnlockProfile::GetStructure() const {
    return g_pUnlockProfileStructure;
}

/** gdUnlockProfileRule::RegisterStructure @ 0x821EDE70 | size: 0x178. The parser makes objects with 0x821EFC10. */
void gdUnlockProfileRule::RegisterStructure() {
    rage::parRegisterStructure<gdUnlockProfileRule>(
        g_pUnlockProfileRuleStructure, "gdUnlockProfileRule", s_ruleMembers,
        {offsetof(gdUnlockProfileRule, m_name), offsetof(gdUnlockProfileRule, m_useCount)});
}

/** gdUnlockProfileItem::RegisterStructure @ 0x821EDFE8 | size: 0x190. The parser makes objects with 0x821EFC88. */
void gdUnlockProfileItem::RegisterStructure() {
    rage::parRegisterStructure<gdUnlockProfileItem>(
        g_pUnlockProfileItemStructure, "gdUnlockProfileItem", s_itemMembers,
        {offsetof(gdUnlockProfileItem, m_name), offsetof(gdUnlockProfileItem, m_group),
         offsetof(gdUnlockProfileItem, m_bLocked), offsetof(gdUnlockProfileItem, m_bByRule),
         offsetof(gdUnlockProfileItem, m_bInTournament), offsetof(gdUnlockProfileItem, m_dialogId)});
}

/** gdUnlockProfile::RegisterStructure @ 0x821EDCC8 | size: 0x1A8. The parser makes objects with 0x821EFB70. */
void gdUnlockProfile::RegisterStructure() {
    s_rule.m_structureName = g_pUnlockProfileRuleStructure->m_name;
    s_item.m_structureName = g_pUnlockProfileItemStructure->m_name;
    rage::parRegisterStructure<gdUnlockProfile>(
        g_pUnlockProfileStructure, "gdUnlockProfile", s_profileMembers,
        {offsetof(gdUnlockProfile, m_rules), offsetof(gdUnlockProfile, m_items)});
}

/** gdUnlockMgr::AddProfileTo @ 0x821EF718 | size: 0x98 */
int gdUnlockMgr::AddProfileTo(rage::parRTStructure* list, int controller) {
    if (static_cast<uint32_t>(controller) < kControllerCount) {
        gdUnlockProfile& profile = m_profiles[controller];
        rage::parMember* const member = list->AddStructure("UNLOCKS", profile.GetStructure());
        member->GetMemberData().m_offset = reinterpret_cast<uintptr_t>(&profile);
    }
    return 0;
}

/** gdUnlockMgr::StoreProfile @ 0x821EF7B0 | size: 0x1A8 */
void gdUnlockMgr::StoreProfile(int controller) {
    if (static_cast<uint32_t>(controller) >= kControllerCount) {
        return;
    }
    gdUnlockProfile& profile = m_profiles[controller];

    int index = 0;
    for (int i = 0; i < m_data.m_rules.m_count; ++i) {
        const gdUnlockRuleData& rule = *m_data.m_rules[i];
        if (rule.m_globalLimit >= 0) {
            gdUnlockProfileRule& saved = *profile.m_rules[index++];
            CopyName(saved.m_name, rule.m_pName);
            saved.m_useCount = rule.m_useCounts[controller].m_total;
        }
    }

    index = 0;
    for (int groupIndex = 0; groupIndex < UNLOCK_GROUP_COUNT; ++groupIndex) {
        const gdUnlockGroupData& group = *m_data.m_groups[groupIndex];
        for (int i = 0; i < group.m_itemCount; ++i) {
            const gdUnlockItemData& item = *group.m_ppItems[i];
            if (item.m_bDontSave) {
                continue;
            }
            gdUnlockProfileItem& saved = *profile.m_items[index++];
            const gdUnlockItemData::State& state = item.m_states[controller];
            CopyName(saved.m_name, item.m_pName);
            saved.m_group = groupIndex;
            saved.m_bLocked = state.m_bLocked;
            saved.m_bByRule = state.m_bByRule;
            saved.m_bInTournament = state.m_bInTournament;
            saved.m_dialogId = state.m_dialogId;
        }
    }
}

/** gdUnlockMgr::RestoreProfile @ 0x821EF958 | size: 0x140 */
void gdUnlockMgr::RestoreProfile(int controller) {
    if (static_cast<uint32_t>(controller) >= kControllerCount) {
        return;
    }
    const gdUnlockProfile& profile = m_profiles[controller];

    for (int i = 0; i < profile.m_rules.m_count; ++i) {
        const gdUnlockProfileRule& saved = *profile.m_rules[i];
        gdUnlockRuleData* const rule = m_data.FindRule(saved.m_name);
        if (rule != nullptr) {
            rule->m_useCounts[controller].m_total = saved.m_useCount;
        }
    }
    for (int i = 0; i < profile.m_items.m_count; ++i) {
        const gdUnlockProfileItem& saved = *profile.m_items[i];
        const gdUnlockGroupData* const group = m_data.m_groups[saved.m_group];
        gdUnlockItemData* const item = group != nullptr ? group->FindItem(saved.m_name) : nullptr;
        if (item != nullptr) {
            gdUnlockItemData::State& state = item->m_states[controller];
            state.m_bLocked = saved.m_bLocked;
            state.m_bByRule = saved.m_bByRule;
            state.m_bInTournament = saved.m_bInTournament;
            state.m_dialogId = saved.m_dialogId;
        }
    }
    PostUnlocksChanged(controller);
}

// ─────────────────────────────────────────────────────────────────────────────
// gdUnlockMgr
// ─────────────────────────────────────────────────────────────────────────────

/** gdUnlockMgr::gdUnlockMgr @ 0x821EE178 | size: 0x1C0 */
gdUnlockMgr::gdUnlockMgr() : m_bCheating(false) {
    RegisterMessageSink(this, 0x12);
}

/** gdUnlockMgr::Load @ 0x821EE388 | size: 0x2A8 */
void gdUnlockMgr::Load() {
    fiAssetManager_PushFolder(&g_assetManager, "$/tune/unlockables");
    m_data.LoadRules();
    m_data.LoadGroups();
    --g_assetManager.m_folderDepth;

    const int savedRuleCount = m_data.m_limitedRuleCount;
    int savedItemCount = 0;
    for (const gdUnlockGroupData* group : m_data.m_groups) {
        for (int i = 0; i < group->m_itemCount; ++i) {
            if (!group->m_ppItems[i]->m_bDontSave) {
                ++savedItemCount;
            }
        }
    }

    for (gdUnlockProfile& profile : m_profiles) {
        profile.m_rules.Allocate(savedRuleCount);
        for (int i = 0; i < savedRuleCount; ++i) {
            profile.m_rules.Append(new gdUnlockProfileRule);
        }
        profile.m_items.Allocate(savedItemCount);
        for (int i = 0; i < savedItemCount; ++i) {
            profile.m_items.Append(new gdUnlockProfileItem);
        }
    }
    for (int i = 0; i < kControllerCount; ++i) {
        ResetProfile(i);
    }
}

/** gdUnlockMgr::ResetProfile @ 0x821EE6B8 | size: 0x118 */
void gdUnlockMgr::ResetProfile(int controller) {
    for (int i = 0; i < m_data.m_rules.m_count; ++i) {
        gdUnlockRuleData::UseCount& useCount = m_data.m_rules[i]->m_useCounts[controller];
        useCount.m_total = 0;
        useCount.m_thisUpdate = 0;
    }
    for (gdUnlockGroupData* group : m_data.m_groups) {
        for (int i = 0; i < group->m_itemCount; ++i) {
            group->m_ppItems[i]->m_states[controller] = gdUnlockItemData::State();
        }
    }
    // The flag has the name of the renderer's use of it; it is set in the front end.
    if (!g_pShell->m_bClearColor) {
        m_profiles[controller].m_bCanUnlock = false;
    }
    PostUnlocksChanged(controller);
}

/** gdUnlockMgr::IsLockedForAll @ 0x821EE630 | size: 0x88 */
bool gdUnlockMgr::IsLockedForAll(int group, const char* name) const {
    if (lbl_825C5EC8[CHEAT_EVERYTHING_UNLOCKED].m_bEntered) {
        return false;
    }
    for (int controller = 0; controller < kControllerCount; ++controller) {
        const gdUnlockItemData* const item = m_data.m_groups[group]->FindItem(name);
        if (item == nullptr || !item->m_states[controller].m_bLocked) {
            return false;
        }
    }
    return true;
}

/** gdUnlockMgr::IsLocked @ 0x821EE7D0 | size: 0x78 */
bool gdUnlockMgr::IsLocked(int controller, int group, const char* name) const {
    if (lbl_825C5EC8[CHEAT_EVERYTHING_UNLOCKED].m_bEntered) {
        return false;
    }
    const gdUnlockItemData* const item = m_data.m_groups[group]->FindItem(name);
    return item != nullptr && item->m_states[controller].m_bLocked;
}

/** gdUnlockMgr::Unlock @ 0x821EE848 | size: 0xA4 */
void gdUnlockMgr::Unlock(int controller, int group, const char* name, int dialogId, bool isForced) {
    if (!isForced && (m_bCheating || !m_profiles[controller].m_bCanUnlock)) {
        return;
    }
    gdUnlockItemData* const item = m_data.m_groups[group]->FindItem(name);
    if (item != nullptr && item->m_states[controller].m_bLocked) {
        item->m_states[controller].m_dialogId = dialogId;
        item->m_states[controller].m_bLocked = false;
    }
}

/** gdUnlockMgr::UnlockGroup @ 0x821EFA98 | size: 0x60 */
void gdUnlockMgr::UnlockGroup(int controller, int group, int dialogId) {
    const gdUnlockGroupData& data = *m_data.m_groups[group];
    for (int i = 0; i < data.m_itemCount; ++i) {
        gdUnlockItemData::State& state = data.m_ppItems[i]->m_states[controller];
        if (state.m_bLocked) {
            state.m_bLocked = false;
            state.m_dialogId = dialogId;
        }
    }
}

/** gdUnlockMgr::ClearNew @ 0x821EE8F0 | size: 0x108 */
void gdUnlockMgr::ClearNew() {
    for (int player = 0; player < gdGameData::kMaxPlayers; ++player) {
        const uint32_t controller = g_pInputDataMgr->m_playerControllers[player];
        if (!IsHuman(player) || controller >= kControllerCount) {
            continue;
        }
        for (int i = 0; i < m_data.m_rules.m_count; ++i) {
            m_data.m_rules[i]->m_useCounts[controller].m_thisUpdate = 0;
        }
        for (gdUnlockGroupData* group : m_data.m_groups) {
            group->m_updateCounts[controller] = 0;
            for (int i = 0; i < group->m_itemCount; ++i) {
                group->m_ppItems[i]->m_states[controller].m_bNew = false;
            }
        }
    }
}

/**
 * gdUnlockMgr::Update @ 0x821EE9F8 | size: 0x150
 *
 * Matches with two humans, matches on Xbox Live and training only count for
 * the achievements; training for its drills too.
 */
void gdUnlockMgr::Update(int event) {
    bool isAchievementsOnly = g_pGameData->IsOnlineMatch() || IsHuman(0) + IsHuman(1) > 1;
    for (int player = 0; player < gdGameData::kMaxPlayers; ++player) {
        const uint32_t controller = g_pInputDataMgr->m_playerControllers[player];
        if (!IsHuman(player) || controller >= kControllerCount) {
            continue;
        }
        if (event == UNLOCK_EVENT_TRAINING) {
            UpdateGroup(event, controller, player, m_data.m_groups[UNLOCK_GROUP_TRAINING_DRILLS]);
            isAchievementsOnly = true;
        }
        if (isAchievementsOnly) {
            UpdateGroup(event, controller, player, m_data.m_groups[UNLOCK_GROUP_ACHIEVEMENTS]);
        } else {
            for (gdUnlockGroupData* group : m_data.m_groups) {
                UpdateGroup(event, controller, player, group);
            }
        }
    }
}

/** gdUnlockMgr::UpdateGroup @ 0x821EEB48 | size: 0x158 */
void gdUnlockMgr::UpdateGroup(int event, int controller, int player, gdUnlockGroupData* group) {
    const int limit = group->m_perUpdateLimit;
    const int itemCount = group->m_itemCount;
    for (int i = 0; i < itemCount; ++i) {
        if (limit >= 0 && group->m_updateCounts[controller] >= limit) {
            return;
        }
        gdUnlockItemData* const item = group->m_ppItems[i];
        if (!UpdateItem(event, controller, player, item)) {
            continue;
        }
        if (group->m_bNotifyUser) {
            PostGameMessage(MESSAGE_ITEM_UNLOCKED, kMessageTargets, 0, nullptr);
        }
        pongLiveManager* const live = g_pLiveManager;
        if (item->m_achievementId >= 0) {
            live->AwardAchievement(controller, item->m_achievementId);
        }
        if (item->m_gamerPictureId >= 0) {
            if (live->m_gamers[controller].IsSignedIn()) {
                pongLiveManager::PendingPictures& pictures = live->m_pendingPictures[controller];
                pictures.m_ids[pictures.m_count++] = item->m_gamerPictureId;
            }
            int argument = controller;
            PostGameMessage(MESSAGE_GAMER_PICTURE_UNLOCKED, kMessageTargets, 1, &argument);
        }
        ++group->m_updateCounts[controller];
    }
}

/**
 * gdUnlockMgr::UpdateItem @ 0x821EECA0 | size: 0x280
 *
 * Unlocks an item when all its required rules are fulfilled and, with the
 * others, as many as it asks for. The rules that did it are counted. The
 * message is the one of the last of them, not the item's own.
 */
bool gdUnlockMgr::UpdateItem(int event, int controller, int player, gdUnlockItemData* item) {
    gdUnlockItemData::State& state = item->m_states[controller];
    if (m_bCheating || !m_profiles[controller].m_bCanUnlock || !state.m_bLocked) {
        return false;
    }

    const int requiredCount = item->m_requiredRuleCount;
    const int ruleCount = item->m_rules.m_count;
    int fulfilledCount = 0;
    for (int i = 0; i < ruleCount && fulfilledCount < requiredCount; ++i) {
        const gdUnlockItemRuleData& reference = *item->m_rules[i];
        if (IsRuleFulfilled(event, reference.m_pRule, controller, player)) {
            ++fulfilledCount;
        } else if (reference.m_required != 0) {
            return false;
        }
    }
    if (fulfilledCount < requiredCount) {
        return false;
    }

    int dialogId = -1;
    int usedCount = 0;
    for (int i = 0; i < ruleCount; ++i) {
        gdUnlockRuleData* const rule = item->m_rules[i]->m_pRule;
        if (item->m_rules[i]->m_required != 0) {
            ++rule->m_useCounts[controller].m_total;
            ++rule->m_useCounts[controller].m_thisUpdate;
            rage_debugLog("\tUsing Required Rule: %s", rule->m_pName);
            dialogId = rule->m_dialogId;
            ++usedCount;
        }
    }
    for (int i = 0; i < ruleCount && usedCount < requiredCount; ++i) {
        gdUnlockRuleData* const rule = item->m_rules[i]->m_pRule;
        if (item->m_rules[i]->m_required == 0 && IsRuleFulfilled(event, rule, controller, player)) {
            ++rule->m_useCounts[controller].m_total;
            ++rule->m_useCounts[controller].m_thisUpdate;
            rage_debugLog("\tUsing Non-Required Rule: %s", rule->m_pName);
            dialogId = rule->m_dialogId;
            ++usedCount;
        }
    }

    state.m_dialogId = dialogId;
    state.m_bLocked = false;
    state.m_bInTournament = g_pGameData->m_gameType == gdGameData::GAME_TOURNAMENT;
    state.m_bByRule = true;
    state.m_bNew = true;
    return true;
}

/** gdUnlockMgr::IsRuleFulfilled @ 0x821EEF20 | size: 0xC0 */
bool gdUnlockMgr::IsRuleFulfilled(int event, const gdUnlockRuleData* rule, int controller, int player) const {
    const gdUnlockRuleData::UseCount& useCount = rule->m_useCounts[controller];
    if (rule->m_globalLimit >= 0 && useCount.m_total >= rule->m_globalLimit) {
        return false;
    }
    if (rule->m_perUpdateLimit >= 0 && useCount.m_thisUpdate >= rule->m_perUpdateLimit) {
        return false;
    }
    const int conditionCount = rule->m_conditions.m_count;
    for (int i = 0; i < conditionCount; ++i) {
        if (!rule->m_conditions[i]->IsFulfilled(event, player)) {
            return false;
        }
    }
    return true;
}

/** gdUnlockMgr::GetUpdateCount @ 0x821EEFE0 | size: 0xF0 */
int gdUnlockMgr::GetUpdateCount(int controller) const {
    int count = 0;
    for (const gdUnlockGroupData* group : m_data.m_groups) {
        if (group->m_bNotifyUser) {
            count += group->m_updateCounts[controller];
        }
    }
    return count;
}

/** gdUnlockMgr::CountNewItems @ 0x821EFAF8 | size: 0x70 */
int gdUnlockMgr::CountNewItems(int controller) const {
    int count = 0;
    for (const gdUnlockGroupData* group : m_data.m_groups) {
        if (!group->m_bNotifyUser) {
            continue;
        }
        for (int i = 0; i < group->m_itemCount; ++i) {
            if (group->m_ppItems[i]->m_states[controller].m_bNew) {
                ++count;
            }
        }
    }
    return count;
}

/** gdUnlockMgr::OnMessage @ 0x821EF0D0 | size: 0x3D8 */
void gdUnlockMgr::OnMessage(const pongMessage* message) {
    switch (message->m_id) {
        case MESSAGE_ENTER_FRONTEND:
            for (gdUnlockProfile& profile : m_profiles) {
                profile.m_bCanUnlock = true;
            }
            break;

        case MESSAGE_ENTER_PRE_MATCH:
            if (!g_pGameData->m_unk1E) {
                ClearNew();
            }
            break;

        case MESSAGE_USER_SIGNED_OUT:
        case MESSAGE_USER_SIGNED_IN: {
            uint32_t controller;
            Message_ReadArguments(message, "i", &controller);
            if (controller < kControllerCount) {
                ResetProfile(controller);
            }
            break;
        }

        case MESSAGE_ACHIEVEMENTS_LOADED: {
            int controller;
            Message_ReadArguments(message, "i", &controller);
            OnAchievementsLoaded(controller);
            break;
        }

        case MESSAGE_STATS_LOADED: {
            gdUnlockItemData* const item = m_data.m_groups[UNLOCK_GROUP_ACHIEVEMENTS]->FindItem("goat");
            if (item == nullptr) {
                break;
            }
            // The conditions look at the controller of player 0.
            for (int controller = 0; controller < kControllerCount; ++controller) {
                const int activeController = g_pInputDataMgr->m_activeIndex;
                g_pInputDataMgr->m_activeIndex = controller;
                if (UpdateItem(UNLOCK_EVENT_NONE, controller, 0, item) && item->m_achievementId >= 0) {
                    g_pLiveManager->AwardAchievement(controller, item->m_achievementId);
                }
                g_pInputDataMgr->m_activeIndex = activeController;
            }
            break;
        }

        case MESSAGE_STATS_POINT_UPDATED:
            Update(UNLOCK_EVENT_POINT);
            break;

        case MESSAGE_STATS_GAME_UPDATED:
            Update(UNLOCK_EVENT_GAME);
            break;

        case MESSAGE_STATS_MATCH_UPDATED: {
            gdUnlockItemData* const item = m_data.m_groups[UNLOCK_GROUP_ACHIEVEMENTS]->FindItem("spectator");
            if (item != nullptr) {
                const uint32_t controller = g_pInputDataMgr->m_activeIndex;
                if (controller < kControllerCount && UpdateItem(UNLOCK_EVENT_MATCH, controller, 0, item) &&
                    item->m_achievementId >= 0) {
                    g_pLiveManager->AwardAchievement(controller, item->m_achievementId);
                }
            }
            Update(UNLOCK_EVENT_MATCH);
            break;
        }

        case MESSAGE_STATS_CIRCUIT_UPDATED:
            Update(UNLOCK_EVENT_TOURNAMENT);
            break;

        case MESSAGE_CHEAT_ENTERED: {
            int cheat;
            Message_ReadArguments(message, "i", &cheat);
            if (cheat == CHEAT_EVERYTHING_UNLOCKED) {
                for (int controller = 0; controller < kControllerCount; ++controller) {
                    PostUnlocksChanged(controller);
                }
            }
            m_bCheating = false;
            for (const CheatState& state : lbl_825C5EC8) {
                if (state.m_bEntered && !state.m_bAllowsUnlocks) {
                    m_bCheating = true;
                    break;
                }
            }
            break;
        }

        default:
            break;
    }
}

/**
 * gdUnlockMgr::OnAchievementsLoaded @ 0x821EF4A8 | size: 0x270
 *
 * An achievement stays with the gamer when the saved game is lost, so what
 * came with it is unlocked again.
 */
void gdUnlockMgr::OnAchievementsLoaded(int controller) {
    enum AchievementId {
        ACHIEVEMENT_ALL_GAME_MODES = 9,
        ACHIEVEMENT_AUSTRIA = 13,
        ACHIEVEMENT_JAPAN = 14,
        ACHIEVEMENT_EGYPT = 15,
        ACHIEVEMENT_BRAZIL = 16,
        ACHIEVEMENT_CASSIDY = 17,
        ACHIEVEMENT_KOREA = 18,
        ACHIEVEMENT_ENGLAND = 19,
        ACHIEVEMENT_ALL_LEVELS = 20,
        ACHIEVEMENT_ALL_OUTFITS = 21,
        ACHIEVEMENT_ALL_CHARACTERS = 22,
        ACHIEVEMENT_ALL_VIEWER = 23,
    };

    constexpr uint32_t kIsAchieved = 0x20000;   // XACHIEVEMENT_DETAILS_ACHIEVED

    const rage::rlAchievementReader& list = g_pLiveManager->m_achievementReaders[controller];
    const int count = list.GetCount();
    for (int i = 0; i < count; ++i) {
        const XACHIEVEMENT_DETAILS* const achievement =
            i < list.GetCount() ? &list.GetAchievements()[i] : nullptr;
        if (achievement == nullptr || (achievement->dwFlags & kIsAchieved) == 0) {
            continue;
        }

        const int id = static_cast<int>(achievement->dwId);
        const gdUnlockGroupData& achievements = *m_data.m_groups[UNLOCK_GROUP_ACHIEVEMENTS];
        for (int j = 0; j < achievements.m_itemCount; ++j) {
            gdUnlockItemData& item = *achievements.m_ppItems[j];
            if (item.m_achievementId == id) {
                item.m_states[controller].m_bLocked = false;
            }
        }

        const char* character = nullptr;
        switch (id) {
            case ACHIEVEMENT_ALL_CHARACTERS:
                UnlockGroup(controller, UNLOCK_GROUP_CHARACTERS, kAchievementDialogId);
                break;
            case ACHIEVEMENT_ALL_LEVELS:
                UnlockGroup(controller, UNLOCK_GROUP_LEVELS, kAchievementDialogId);
                break;
            case ACHIEVEMENT_ALL_OUTFITS:
                UnlockGroup(controller, UNLOCK_GROUP_OUTFITS, kAchievementDialogId);
                break;
            case ACHIEVEMENT_ALL_VIEWER:
                UnlockGroup(controller, UNLOCK_GROUP_VIEWER, kAchievementDialogId);
                break;
            case ACHIEVEMENT_ALL_GAME_MODES:
                UnlockGroup(controller, UNLOCK_GROUP_GAME_MODES, kAchievementDialogId);
                break;
            case ACHIEVEMENT_AUSTRIA:
                character = "char_austria";
                break;
            case ACHIEVEMENT_JAPAN:
                character = "char_japan";
                break;
            case ACHIEVEMENT_EGYPT:
                character = "char_egypt";
                break;
            case ACHIEVEMENT_BRAZIL:
                character = "char_brazil";
                break;
            case ACHIEVEMENT_CASSIDY:
                character = "char_cassidy";
                break;
            case ACHIEVEMENT_KOREA:
                character = "char_korea";
                break;
            case ACHIEVEMENT_ENGLAND:
                character = "char_england";
                break;
            default:
                break;
        }
        if (character != nullptr) {
            Unlock(controller, UNLOCK_GROUP_CHARACTERS, character, kAchievementDialogId, true);
        }
    }
    PostUnlocksChanged(controller);
}
