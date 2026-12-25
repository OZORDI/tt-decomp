/**
 * gd_unlock_data.cpp — reading of the unlock rules and items
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "gd_unlock_data.hpp"

#include <cstring>

#include "gd_unlock_conditions.hpp"
#include "gd_unlock_group.hpp"
#include "gd_unlock_internal.hpp"
#include "gd_unlock_mgr.hpp"

namespace {

enum : uint32_t {
    TYPE_UNLOCK_ITEM_RULE = 0x825C5A3C,
    TYPE_UNLOCK_ITEM = 0x825C5A40,
    TYPE_UNLOCK_GROUP = 0x825C5A60,
    TYPE_UNLOCK_RULE = 0x825C5B44,
};

// The names have to fit in the saved game.
const int kNameSize = 32;
const int kDialogIdLimit = 210;

const char kRulesFile[] = "rules.xml";
const char kGroupsFile[] = "unlockables.xml";

/** In the order the original tries them. */
const uint32_t kConditionTypes[] = {
    TYPE_CONDITION_WIN_TOURNAMENT,
    TYPE_CONDITION_WIN_MATCH,
    TYPE_CONDITION_SETTINGS,
    TYPE_CONDITION_CPU_MATCH_WINS,
    TYPE_CONDITION_CHAR_MATCH_COUNT,
    TYPE_CONDITION_MATCH_TIME,
    TYPE_CONDITION_TOURNAMENT_TIME,
    TYPE_CONDITION_FINAL_HIT,
    TYPE_CONDITION_MULTI_BOUNCE,
    TYPE_CONDITION_NET_HIT,
    TYPE_CONDITION_SKUNK,
    TYPE_CONDITION_POINT_DEFICIT,
    TYPE_CONDITION_CHAR,
    TYPE_CONDITION_LEVEL,
    TYPE_CONDITION_VERSUS,
    TYPE_CONDITION_ACE,
    TYPE_CONDITION_RALLY_COUNT,
    TYPE_CONDITION_GAME_DEFICIT,
    TYPE_CONDITION_BEAT_TRAINING,
    TYPE_CONDITION_BEAT_ALL_TOURNEYS,
    TYPE_CONDITION_PLAY_TIME,
    TYPE_CONDITION_UNLOCKED_GROUP,
    TYPE_CONDITION_RANKED_SKUNKS,
    TYPE_CONDITION_RANKED_TOURNEY_WINS,
    TYPE_CONDITION_RANKED_WIN_STREAK,
    TYPE_CONDITION_HIGHEST_SKILL,
    TYPE_CONDITION_ONLINE_MATCHES,
    TYPE_CONDITION_SPECTATED_MATCH,
};

bool IsCondition(const xmlNode* node) {
    for (const uint32_t type : kConditionTypes) {
        if (node->IsType(type)) {
            return true;
        }
    }
    return false;
}

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// gdUnlockRuleData
// ─────────────────────────────────────────────────────────────────────────────

/** gdUnlockRuleData::~gdUnlockRuleData @ 0x82214938 | size: 0x78 */
gdUnlockRuleData::~gdUnlockRuleData() {
    ::operator delete(m_pHint);
    ::operator delete(m_pName);
}

/** gdUnlockRuleData::PostLoadProperties @ 0x8221B7A8 | size: 0xB0 */
void gdUnlockRuleData::PostLoadProperties() {
    if (m_pName == nullptr) {
        rage_DebugLog("no rule name specified");
    } else if (strlen(m_pName) >= kNameSize) {
        rage_DebugLog("rule name [%s] is too long by %d characters!", m_pName, strlen(m_pName) - (kNameSize - 1));
    }
    xmlDataNode::PostLoadProperties();
}

/** gdUnlockRuleData::PostLoadChildren @ 0x8221B858 | size: 0x9F0 */
void gdUnlockRuleData::PostLoadChildren() {
    int conditionCount = 0;
    for (xmlNode* child = m_pFirstChild; child != nullptr; child = child->m_pNextSibling) {
        if (IsCondition(child)) {
            ++conditionCount;
        } else {
            const char* const childName = child->GetName();
            rage_DebugLog("unknown node type found in %s node: %s", GetName(), childName);
        }
    }

    m_conditions.Allocate(conditionCount);
    for (xmlNode* child = m_pFirstChild; child != nullptr; child = child->m_pNextSibling) {
        if (IsCondition(child)) {
            m_conditions.Append(static_cast<gdUnlockCondition*>(child));
        }
    }
}

/** gdUnlockRuleData::IsType @ 0x8221B698 | size: 0x48 */
bool gdUnlockRuleData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_UNLOCK_RULE);
}

/** gdUnlockRuleData::RegisterFields @ 0x8221B6E0 | size: 0xC4 */
void gdUnlockRuleData::RegisterFields() {
    RegisterSerializedField(this, "Name", &m_pName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "Hint", &m_pHint, &g_stringFieldType, 0);
    RegisterSerializedField(this, "DialogID", &m_dialogId, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "GlobalLimit", &m_globalLimit, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "PerUpdateLimit", &m_perUpdateLimit, &g_xmlType_Int, 0);
}

/** gdUnlockRuleData::GetTypeName @ 0x82214868 | size: 0xC */
const char* gdUnlockRuleData::GetTypeName() const {
    return "Rule";
}

// ─────────────────────────────────────────────────────────────────────────────
// gdUnlockItemRuleData
// ─────────────────────────────────────────────────────────────────────────────

/** gdUnlockItemRuleData::~gdUnlockItemRuleData, code shared with other nodes @ 0x821D05D8 */
gdUnlockItemRuleData::~gdUnlockItemRuleData() {
    ::operator delete(m_pName);
}

/** gdUnlockItemRuleData::PostLoadProperties @ 0x8221C308 | size: 0x78 */
void gdUnlockItemRuleData::PostLoadProperties() {
    if (m_pName == nullptr) {
        rage_DebugLog("no rule name specified");
    } else {
        m_pRule = g_pUnlockMgr->m_data.FindRule(m_pName);
        if (m_pRule == nullptr) {
            rage_DebugLog("invalid rule name: %s", m_pName);
        }
    }
    xmlDataNode::PostLoadProperties();
}

/** gdUnlockItemRuleData::IsType @ 0x8221C258 | size: 0x48 */
bool gdUnlockItemRuleData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_UNLOCK_ITEM_RULE);
}

/** gdUnlockItemRuleData::RegisterFields @ 0x8221C2A0 | size: 0x64 */
void gdUnlockItemRuleData::RegisterFields() {
    RegisterSerializedField(this, "Name", &m_pName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "Required", &m_required, &g_xmlType_Int, 0);
}

/** gdUnlockItemRuleData::GetTypeName @ 0x82213460 | size: 0xC */
const char* gdUnlockItemRuleData::GetTypeName() const {
    return "UnlockRule";
}

// ─────────────────────────────────────────────────────────────────────────────
// gdUnlockItemData
// ─────────────────────────────────────────────────────────────────────────────

/** gdUnlockItemData::gdUnlockItemData @ 0x822134F8 | size: 0xA0 */
gdUnlockItemData::gdUnlockItemData() = default;

/** gdUnlockItemData::~gdUnlockItemData @ 0x82213610 | size: 0x70 */
gdUnlockItemData::~gdUnlockItemData() {
    ::operator delete(m_pName);
}

/** gdUnlockItemData::PostLoadProperties @ 0x8221C600 | size: 0xD0 */
void gdUnlockItemData::PostLoadProperties() {
    if (m_pName == nullptr) {
        rage_DebugLog("no item name specified");
    } else if (strlen(m_pName) >= kNameSize) {
        rage_DebugLog("unlock item name [%s] is too long by %d characters!", m_pName,
                      strlen(m_pName) - (kNameSize - 1));
    }
    if (m_dialogId < 0 || m_dialogId >= kDialogIdLimit) {
        rage_DebugLog("Invalid unlock dialog message found: %d for item: %s", m_dialogId, m_pName);
    }
    xmlDataNode::PostLoadProperties();
}

/** gdUnlockItemData::PostLoadChildren @ 0x8221C4C8 | size: 0x134 */
void gdUnlockItemData::PostLoadChildren() {
    int ruleCount = 0;
    for (xmlNode* child = m_pFirstChild; child != nullptr; child = child->m_pNextSibling) {
        if (child->IsType(TYPE_UNLOCK_ITEM_RULE)) {
            ++ruleCount;
        } else {
            const char* const childName = child->GetName();
            rage_DebugLog("unknown node type found in %s node: %s", GetName(), childName);
        }
    }

    m_rules.Allocate(ruleCount);
    for (xmlNode* child = m_pFirstChild; child != nullptr; child = child->m_pNextSibling) {
        if (child->IsType(TYPE_UNLOCK_ITEM_RULE)) {
            m_rules.Append(static_cast<gdUnlockItemRuleData*>(child));
        }
    }
}

/** gdUnlockItemData::IsType @ 0x8221C380 | size: 0x48 */
bool gdUnlockItemData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_UNLOCK_ITEM);
}

/** gdUnlockItemData::RegisterFields @ 0x8221C3C8 | size: 0x100 */
void gdUnlockItemData::RegisterFields() {
    RegisterSerializedField(this, "Name", &m_pName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "NumRequired", &m_requiredRuleCount, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "DialogID", &m_dialogId, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "AchievementID", &m_achievementId, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "GamerPictureID", &m_gamerPictureId, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "IconID", &m_iconId, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "DontSave", &m_bDontSave, &g_boolFieldType, 0);
}

/** gdUnlockItemData::GetTypeName @ 0x82213598 | size: 0xC */
const char* gdUnlockItemData::GetTypeName() const {
    return "UnlockItem";
}

/** gdUnlockGroupData::FindItem @ 0x82104510 | size: 0xB8 */
gdUnlockItemData* gdUnlockGroupData::FindItem(const char* name) const {
    gdUnlockItemData* const* const item = m_itemsByName.Find(name);
    return item != nullptr ? *item : nullptr;
}

// ─────────────────────────────────────────────────────────────────────────────
// gdUnlockDataMgr
// ─────────────────────────────────────────────────────────────────────────────

/** gdUnlockDataMgr::~gdUnlockDataMgr @ 0x82214A00 | size: 0x60, deleting destructor @ 0x822149B0 */
gdUnlockDataMgr::~gdUnlockDataMgr() = default;

/**
 * gdUnlockDataMgr::AddRuleNodeTypes @ 0x82214A60 | size: 0xC10
 *
 * The original makes an object of each class to ask it for its element name.
 */
void gdUnlockDataMgr::AddRuleNodeTypes() {
    gdUnlockRuleData unlockRule;
    m_ruleTree.AddNodeType(unlockRule);  // creator @ 0x82214878
    gdUnlockConditionWinTournamentData winTournament;
    m_ruleTree.AddNodeType(winTournament);  // creator @ 0x822137D0
    gdUnlockConditionWinMatchData winMatch;
    m_ruleTree.AddNodeType(winMatch);  // creator @ 0x82213860
    gdUnlockConditionSettingsData settings;
    m_ruleTree.AddNodeType(settings);  // creator @ 0x822138F0
    gdUnlockConditionCPUMatchWinsData cpuMatchWins;
    m_ruleTree.AddNodeType(cpuMatchWins);  // creator @ 0x82213998
    gdUnlockConditionCharMatchCountData charMatchCount;
    m_ruleTree.AddNodeType(charMatchCount);  // creator @ 0x82213A30
    gdUnlockConditionMatchTimeData matchTime;
    m_ruleTree.AddNodeType(matchTime);  // creator @ 0x82213AC8
    gdUnlockConditionTourneyTimeData tourneyTime;
    m_ruleTree.AddNodeType(tourneyTime);  // creator @ 0x82213B60
    gdUnlockConditionFinalHitData finalHit;
    m_ruleTree.AddNodeType(finalHit);  // creator @ 0x82213BF8
    gdUnlockConditionMultiBounce multiBounce;
    m_ruleTree.AddNodeType(multiBounce);  // creator @ 0x82213CA8
    gdUnlockConditionNetHit netHit;
    m_ruleTree.AddNodeType(netHit);  // creator @ 0x82213D38
    gdUnlockConditionSkunk skunk;
    m_ruleTree.AddNodeType(skunk);  // creator @ 0x82213DC8
    gdUnlockConditionPointDeficit pointDeficit;
    m_ruleTree.AddNodeType(pointDeficit);  // creator @ 0x82213EF0
    gdUnlockConditionChar character;
    m_ruleTree.AddNodeType(character);  // creator @ 0x82214018
    gdUnlockConditionLevel level;
    m_ruleTree.AddNodeType(level);  // creator @ 0x82213F88
    gdUnlockConditionVersus versus;
    m_ruleTree.AddNodeType(versus);  // creator @ 0x822140A8
    gdUnlockConditionAce ace;
    m_ruleTree.AddNodeType(ace);  // creator @ 0x82214140
    gdUnlockConditionRallyCount rallyCount;
    m_ruleTree.AddNodeType(rallyCount);  // creator @ 0x822141D8
    gdUnlockConditionGameDeficit gameDeficit;
    m_ruleTree.AddNodeType(gameDeficit);  // creator @ 0x82213E58
    gdUnlockConditionBeatTraining beatTraining;
    m_ruleTree.AddNodeType(beatTraining);  // creator @ 0x82214270
    gdUnlockConditionBeatAllTourneys beatAllTourneys;
    m_ruleTree.AddNodeType(beatAllTourneys);  // creator @ 0x82214300
    gdUnlockConditionPlayTime playTime;
    m_ruleTree.AddNodeType(playTime);  // creator @ 0x82214390
    gdUnlockConditionUnlockedGroup unlockedGroup;
    m_ruleTree.AddNodeType(unlockedGroup);  // creator @ 0x82214430
    gdUnlockConditionRankedSkunks rankedSkunks;
    m_ruleTree.AddNodeType(rankedSkunks);  // creator @ 0x822144C0
    gdUnlockConditionRankedTourneyWins rankedTourneyWins;
    m_ruleTree.AddNodeType(rankedTourneyWins);  // creator @ 0x82214550
    gdUnlockConditionRankedWinStreak rankedWinStreak;
    m_ruleTree.AddNodeType(rankedWinStreak);  // creator @ 0x82214630
    gdUnlockConditionHighestSkill highestSkill;
    m_ruleTree.AddNodeType(highestSkill);  // creator @ 0x822147E8
    gdUnlockConditionOnlineMatches onlineMatches;
    m_ruleTree.AddNodeType(onlineMatches);  // creator @ 0x822146C0
    gdUnlockConditionSpectatedMatch spectatedMatch;
    m_ruleTree.AddNodeType(spectatedMatch);  // creator @ 0x82214758
}

/** gdUnlockDataMgr::AddGroupNodeTypes @ 0x82215670 | size: 0x1C0 */
void gdUnlockDataMgr::AddGroupNodeTypes() {
    gdUnlockGroupData unlockGroup;
    m_groupTree.AddNodeType(unlockGroup);  // creator @ 0x82213690
    gdUnlockItemData unlockItem;
    m_groupTree.AddNodeType(unlockItem);  // creator @ 0x822135A8
    gdUnlockItemRuleData unlockItemRule;
    m_groupTree.AddNodeType(unlockItemRule);  // creator @ 0x82213470
}

/** gdUnlockDataMgr::LoadRules @ 0x82215830 | size: 0x1B8 */
void gdUnlockDataMgr::LoadRules() {
    rage_DebugLog("Loading unlock rules...");
    m_ruleTree.Load(kRulesFile, 0, 1);

    uint16_t ruleCount = 0;
    for (xmlNode* node = m_ruleTree.m_pRoot->m_pFirstChild; node != nullptr; node = node->m_pNextSibling) {
        if (node->IsType(TYPE_UNLOCK_RULE)) {
            ++ruleCount;
        } else {
            rage_DebugLog("unknown node type found in %s: %s", kRulesFile, node->GetName());
        }
    }

    m_rules.Allocate(ruleCount);
    m_rulesByName.AllocateBuckets(atHashMap_ChooseBucketCount(ruleCount));
    for (xmlNode* node = m_ruleTree.m_pRoot->m_pFirstChild; node != nullptr; node = node->m_pNextSibling) {
        if (!node->IsType(TYPE_UNLOCK_RULE)) {
            continue;
        }
        gdUnlockRuleData* const rule = static_cast<gdUnlockRuleData*>(node);
        if (rule->m_globalLimit >= 0) {
            ++m_limitedRuleCount;
        }
        m_rules.Append(rule);
        m_rulesByName.Insert(rule->m_pName, rule);
    }
    rage_DebugLog("Unlock rules load done...");
}

/**
 * gdUnlockDataMgr::LoadGroups @ 0x822159E8 | size: 0x128
 *
 * The original reports a group with a bad type and then uses it all the same.
 */
void gdUnlockDataMgr::LoadGroups() {
    rage_DebugLog("Loading unlock groups...");
    m_groupTree.Load(kGroupsFile, 0, 1);

    for (xmlNode* node = m_groupTree.m_pRoot->m_pFirstChild; node != nullptr; node = node->m_pNextSibling) {
        if (!node->IsType(TYPE_UNLOCK_GROUP)) {
            rage_DebugLog("unknown node type found in %s: %s", kGroupsFile, node->GetName());
            continue;
        }
        gdUnlockGroupData* const group = static_cast<gdUnlockGroupData*>(node);
        const int type = group->m_type;
        if (type < 0 || type >= UNLOCK_GROUP_COUNT) {
            rage_DebugLog("invalid unlock group id[ %d ]", type);
        }
        if (m_groups[type] == nullptr) {
            m_groups[type] = group;
        } else {
            rage_DebugLog("Multiple group definitions for group[ %d ], ignored...", type);
        }
    }
    rage_DebugLog("Unlock groups load done...");
}

/** gdUnlockDataMgr::FindRule @ 0x821EDBE8 | size: 0xBC */
gdUnlockRuleData* gdUnlockDataMgr::FindRule(const char* name) const {
    gdUnlockRuleData* const* const rule = m_rulesByName.Find(name);
    return rule != nullptr ? *rule : nullptr;
}
