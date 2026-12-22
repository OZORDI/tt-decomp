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

// Hash map from string to pointer, see src/rage/data/at_types.cpp.
extern "C" void atHashMap_Clear(void* map);                             // @ 0x8234C0E0
extern "C" void atHashMap_Init(void* map, uint16_t bucketCount);        // @ 0x8221CAB8
extern "C" uint16_t atHashMap_ChooseBucketCount(uint16_t entryCount);   // @ 0x8223A710
extern "C" void atHashMap_Insert(void* map, const char* key, void* const* value);   // @ 0x8221C980
namespace rage {
uint32_t ComputeHash(const char* text);                                 // @ 0x8223A818
}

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

bool IsCondition(const xmlDataNode* node) {
    for (const uint32_t type : kConditionTypes) {
        if (node->IsType(type)) {
            return true;
        }
    }
    return false;
}

struct HashNode {
    const char* m_pKey;         // +0x00
    void* m_pValue;             // +0x04
    HashNode* m_pNext;          // +0x08
};

/** Value of an entry of a hash map, null if there is none. */
void* FindInMap(void* const* buckets, uint16_t bucketCount, const char* key) {
    if (bucketCount == 0) {
        return nullptr;
    }
    const HashNode* node = static_cast<const HashNode*>(buckets[rage::ComputeHash(key) % bucketCount]);
    while (node != nullptr && strcmp(key, node->m_pKey) != 0) {
        node = node->m_pNext;
    }
    return node != nullptr ? node->m_pValue : nullptr;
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
        rage_debugLog("no rule name specified");
    } else if (strlen(m_pName) >= kNameSize) {
        rage_debugLog("rule name [%s] is too long by %d characters!", m_pName, strlen(m_pName) - (kNameSize - 1));
    }
    xmlDataNode::PostLoadProperties();
}

/** gdUnlockRuleData::PostLoadChildren @ 0x8221B858 | size: 0x9F0 */
void gdUnlockRuleData::PostLoadChildren() {
    int conditionCount = 0;
    for (xmlDataNode* child = m_pFirstChild; child != nullptr; child = child->m_pNextSibling) {
        if (IsCondition(child)) {
            ++conditionCount;
        } else {
            const char* const childName = child->GetName();
            rage_debugLog("unknown node type found in %s node: %s", GetName(), childName);
        }
    }

    m_conditions.Allocate(conditionCount);
    for (xmlDataNode* child = m_pFirstChild; child != nullptr; child = child->m_pNextSibling) {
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
        rage_debugLog("no rule name specified");
    } else {
        m_pRule = g_pUnlockMgr->m_data.FindRule(m_pName);
        if (m_pRule == nullptr) {
            rage_debugLog("invalid rule name: %s", m_pName);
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
        rage_debugLog("no item name specified");
    } else if (strlen(m_pName) >= kNameSize) {
        rage_debugLog("unlock item name [%s] is too long by %d characters!", m_pName,
                      strlen(m_pName) - (kNameSize - 1));
    }
    if (m_dialogId < 0 || m_dialogId >= kDialogIdLimit) {
        rage_debugLog("Invalid unlock dialog message found: %d for item: %s", m_dialogId, m_pName);
    }
    xmlDataNode::PostLoadProperties();
}

/** gdUnlockItemData::PostLoadChildren @ 0x8221C4C8 | size: 0x134 */
void gdUnlockItemData::PostLoadChildren() {
    int ruleCount = 0;
    for (xmlDataNode* child = m_pFirstChild; child != nullptr; child = child->m_pNextSibling) {
        if (child->IsType(TYPE_UNLOCK_ITEM_RULE)) {
            ++ruleCount;
        } else {
            const char* const childName = child->GetName();
            rage_debugLog("unknown node type found in %s node: %s", GetName(), childName);
        }
    }

    m_rules.Allocate(ruleCount);
    for (xmlDataNode* child = m_pFirstChild; child != nullptr; child = child->m_pNextSibling) {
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
    return static_cast<gdUnlockItemData*>(
        FindInMap(m_itemsByName.m_ppBuckets, m_itemsByName.m_bucketCount, name));
}

// ─────────────────────────────────────────────────────────────────────────────
// gdUnlockDataMgr
// ─────────────────────────────────────────────────────────────────────────────

/** gdUnlockDataMgr::~gdUnlockDataMgr @ 0x82214A00 | size: 0x60 */
gdUnlockDataMgr::~gdUnlockDataMgr() {
    atHashMap_Clear(&m_rulesByName);
    delete[] m_rules.m_pData;
    m_rules.m_pData = nullptr;
    xmlTree_Destroy(&m_groupTree);
    xmlTree_Destroy(&m_ruleTree);
}

/**
 * gdUnlockDataMgr::AddRuleNodeTypes @ 0x82214A60 | size: 0xC10
 *
 * The original makes an object of each class to ask it for its element name.
 */
void gdUnlockDataMgr::AddRuleNodeTypes() {
    AddXmlNodeType<gdUnlockRuleData>(m_ruleTree, "Rule");
    AddXmlNodeType<gdUnlockConditionWinTournamentData>(m_ruleTree, "Condition_Win_Tournament");
    AddXmlNodeType<gdUnlockConditionWinMatchData>(m_ruleTree, "Condition_Win_Match");
    AddXmlNodeType<gdUnlockConditionSettingsData>(m_ruleTree, "Condition_Settings");
    AddXmlNodeType<gdUnlockConditionCPUMatchWinsData>(m_ruleTree, "Condition_CPU_Match_Wins");
    AddXmlNodeType<gdUnlockConditionCharMatchCountData>(m_ruleTree, "Condition_Char_Match_Count");
    AddXmlNodeType<gdUnlockConditionMatchTimeData>(m_ruleTree, "Condition_Match_Time");
    AddXmlNodeType<gdUnlockConditionTourneyTimeData>(m_ruleTree, "Condition_Tournament_Time");
    AddXmlNodeType<gdUnlockConditionFinalHitData>(m_ruleTree, "Condition_Final_Hit");
    AddXmlNodeType<gdUnlockConditionMultiBounce>(m_ruleTree, "Condition_Multi_Bounce");
    AddXmlNodeType<gdUnlockConditionNetHit>(m_ruleTree, "Condition_Net_Hit");
    AddXmlNodeType<gdUnlockConditionSkunk>(m_ruleTree, "Condition_Skunk");
    AddXmlNodeType<gdUnlockConditionPointDeficit>(m_ruleTree, "Condition_Point_Deficit");
    AddXmlNodeType<gdUnlockConditionChar>(m_ruleTree, "Condition_Char");
    AddXmlNodeType<gdUnlockConditionLevel>(m_ruleTree, "Condition_Level");
    AddXmlNodeType<gdUnlockConditionVersus>(m_ruleTree, "Condition_Versus");
    AddXmlNodeType<gdUnlockConditionAce>(m_ruleTree, "Condition_Ace");
    AddXmlNodeType<gdUnlockConditionRallyCount>(m_ruleTree, "Condition_Rally_Count");
    AddXmlNodeType<gdUnlockConditionGameDeficit>(m_ruleTree, "Condition_Game_Deficit");
    AddXmlNodeType<gdUnlockConditionBeatTraining>(m_ruleTree, "Condition_Beat_Training");
    AddXmlNodeType<gdUnlockConditionBeatAllTourneys>(m_ruleTree, "Condition_Beat_All_Tourneys");
    AddXmlNodeType<gdUnlockConditionPlayTime>(m_ruleTree, "Condition_Play_Time");
    AddXmlNodeType<gdUnlockConditionUnlockedGroup>(m_ruleTree, "Condition_Unlocked_Group");
    AddXmlNodeType<gdUnlockConditionRankedSkunks>(m_ruleTree, "Condition_Ranked_Skunks");
    AddXmlNodeType<gdUnlockConditionRankedTourneyWins>(m_ruleTree, "Condition_Ranked_Tourney_Wins");
    AddXmlNodeType<gdUnlockConditionRankedWinStreak>(m_ruleTree, "Condition_Ranked_Win_Streak");
    AddXmlNodeType<gdUnlockConditionHighestSkill>(m_ruleTree, "Condition_Highest_Skill");
    AddXmlNodeType<gdUnlockConditionOnlineMatches>(m_ruleTree, "Condition_Online_Matches");
    AddXmlNodeType<gdUnlockConditionSpectatedMatch>(m_ruleTree, "Condition_Spectated_Match");
}

/** gdUnlockDataMgr::AddGroupNodeTypes @ 0x82215670 | size: 0x1C0 */
void gdUnlockDataMgr::AddGroupNodeTypes() {
    AddXmlNodeType<gdUnlockGroupData>(m_groupTree, "UnlockGroup");
    AddXmlNodeType<gdUnlockItemData>(m_groupTree, "UnlockItem");
    AddXmlNodeType<gdUnlockItemRuleData>(m_groupTree, "UnlockRule");
}

/** gdUnlockDataMgr::LoadRules @ 0x82215830 | size: 0x1B8 */
void gdUnlockDataMgr::LoadRules() {
    rage_debugLog("Loading unlock rules...");
    xmlTree_Load(&m_ruleTree, kRulesFile, nullptr, 1);

    uint16_t ruleCount = 0;
    for (xmlDataNode* node = m_ruleTree.m_pRoot->m_pFirstChild; node != nullptr; node = node->m_pNextSibling) {
        if (node->IsType(TYPE_UNLOCK_RULE)) {
            ++ruleCount;
        } else {
            rage_debugLog("unknown node type found in %s: %s", kRulesFile, node->GetName());
        }
    }

    m_rules.Allocate(ruleCount);
    atHashMap_Init(&m_rulesByName, atHashMap_ChooseBucketCount(ruleCount));
    for (xmlDataNode* node = m_ruleTree.m_pRoot->m_pFirstChild; node != nullptr; node = node->m_pNextSibling) {
        if (!node->IsType(TYPE_UNLOCK_RULE)) {
            continue;
        }
        gdUnlockRuleData* const rule = static_cast<gdUnlockRuleData*>(node);
        if (rule->m_globalLimit >= 0) {
            ++m_limitedRuleCount;
        }
        m_rules.Append(rule);
        void* const value = rule;
        atHashMap_Insert(&m_rulesByName, rule->m_pName, &value);
    }
    rage_debugLog("Unlock rules load done...");
}

/**
 * gdUnlockDataMgr::LoadGroups @ 0x822159E8 | size: 0x128
 *
 * The original reports a group with a bad type and then uses it all the same.
 */
void gdUnlockDataMgr::LoadGroups() {
    rage_debugLog("Loading unlock groups...");
    xmlTree_Load(&m_groupTree, kGroupsFile, nullptr, 1);

    for (xmlDataNode* node = m_groupTree.m_pRoot->m_pFirstChild; node != nullptr; node = node->m_pNextSibling) {
        if (!node->IsType(TYPE_UNLOCK_GROUP)) {
            rage_debugLog("unknown node type found in %s: %s", kGroupsFile, node->GetName());
            continue;
        }
        gdUnlockGroupData* const group = static_cast<gdUnlockGroupData*>(node);
        const int type = group->m_type;
        if (type < 0 || type >= UNLOCK_GROUP_COUNT) {
            rage_debugLog("invalid unlock group id[ %d ]", type);
        }
        if (m_groups[type] == nullptr) {
            m_groups[type] = group;
        } else {
            rage_debugLog("Multiple group definitions for group[ %d ], ignored...", type);
        }
    }
    rage_debugLog("Unlock groups load done...");
}

/** gdUnlockDataMgr::FindRule @ 0x821EDBE8 | size: 0xBC */
gdUnlockRuleData* gdUnlockDataMgr::FindRule(const char* name) const {
    return static_cast<gdUnlockRuleData*>(
        FindInMap(m_rulesByName.m_ppBuckets, m_rulesByName.m_bucketCount, name));
}
