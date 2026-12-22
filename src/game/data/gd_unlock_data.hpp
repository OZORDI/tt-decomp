/**
 * gd_unlock_data.hpp — what can be unlocked and by which rules
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * tune/unlockables/rules.xml has the rules with their conditions
 * (gd_unlock_conditions.hpp). unlockables.xml has groups of items
 * (gd_unlock_group.hpp), each with the names of the rules that unlock it.
 */
#pragma once

#include <cstdint>

#include "xml_node_types.hpp"

struct gdUnlockCondition;
struct gdUnlockGroupData;

/** A "Rule": all its conditions have to hold.  [vtable @ 0x8204AD5C], 0x4C bytes */
struct gdUnlockRuleData : public xmlDataNode {
    /** How often the rule has unlocked something for one controller. */
    struct UseCount {
        int32_t m_total = 0;            // +0x00  part of the saved game
        int32_t m_thisUpdate = 0;       // +0x04
    };

    char* m_pName = nullptr;            // +0x10  "Name", owned, at most 31 characters
    char* m_pHint = nullptr;            // +0x14  "Hint", owned
    int32_t m_dialogId = -1;            // +0x18  "DialogID"
    int32_t m_globalLimit = -1;         // +0x1C  "GlobalLimit", negative for none
    int32_t m_perUpdateLimit = -1;      // +0x20  "PerUpdateLimit", negative for none
    xmlArray<gdUnlockCondition*> m_conditions;  // +0x24
    UseCount m_useCounts[4];            // +0x2C

    ~gdUnlockRuleData() override;                   // [0]  @ 0x82214938
    void PostLoadProperties() override;             // [2]  @ 0x8221B7A8
    void PostLoadChildren() override;               // [3]  @ 0x8221B858
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8221B698
    void RegisterFields() override;                 // [21] @ 0x8221B6E0
    const char* GetTypeName() const override;       // [22] @ 0x82214868
};

/** An "UnlockRule", the reference of an item to a rule.  [vtable @ 0x8204AE9C], 0x1C bytes */
struct gdUnlockItemRuleData : public xmlDataNode {
    char* m_pName = nullptr;            // +0x10  "Name", owned
    int32_t m_required = 0;             // +0x14  "Required", not 0: the item needs this rule
    gdUnlockRuleData* m_pRule = nullptr;    // +0x18

    ~gdUnlockItemRuleData() override;               // [0]  @ 0x821D05D8, shared code
    void PostLoadProperties() override;             // [2]  @ 0x8221C308
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8221C258
    void RegisterFields() override;                 // [21] @ 0x8221C2A0
    const char* GetTypeName() const override;       // [22] @ 0x82213460
};

/** An "UnlockItem".  [vtable @ 0x8204ADC4], 0x54 bytes */
struct gdUnlockItemData : public xmlDataNode {
    /** State of the item for one controller. */
    struct State {
        bool m_bLocked = true;          // +0x00
        bool m_bByRule = false;         // +0x01  unlocked by its rules
        bool m_bNew = false;            // +0x02  unlocked since the last match began, not saved
        bool m_bInTournament = false;   // +0x03  unlocked during a tournament
        int32_t m_dialogId = 0;         // +0x04  message to show for it
    };

    char* m_pName = nullptr;            // +0x10  "Name", owned, at most 31 characters
    int32_t m_requiredRuleCount = 1;    // +0x14  "NumRequired"
    int32_t m_dialogId = 0;             // +0x18  "DialogID"
    int32_t m_achievementId = -1;       // +0x1C  "AchievementID"
    int32_t m_gamerPictureId = -1;      // +0x20  "GamerPictureID"
    int32_t m_iconId = 0;               // +0x24  "IconID"
    bool m_bDontSave = false;           // +0x28  "DontSave"
    xmlArray<gdUnlockItemRuleData*> m_rules;    // +0x2C
    State m_states[4];                  // +0x34

    gdUnlockItemData();                             //      @ 0x822134F8
    ~gdUnlockItemData() override;                   // [0]  @ 0x82213610
    void PostLoadProperties() override;             // [2]  @ 0x8221C600
    void PostLoadChildren() override;               // [3]  @ 0x8221C4C8
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8221C380
    void RegisterFields() override;                 // [21] @ 0x8221C3C8
    const char* GetTypeName() const override;       // [22] @ 0x82213598
};

/** xmlNodeStructGroupType */
enum gdUnlockGroupType : int32_t {
    UNLOCK_GROUP_CHARACTERS = 0,
    UNLOCK_GROUP_LEVELS = 1,
    UNLOCK_GROUP_OUTFITS = 2,
    UNLOCK_GROUP_VIEWER = 3,
    UNLOCK_GROUP_GAME_MODES = 4,
    UNLOCK_GROUP_TRAINING_DRILLS = 5,
    UNLOCK_GROUP_ACHIEVEMENTS = 6,
    UNLOCK_GROUP_COUNT = 7,
};

/** Both files.  [vtable @ 0x8204AE90], 0x54 bytes */
class gdUnlockDataMgr {
public:
    virtual ~gdUnlockDataMgr();         // [0] @ 0x822149B0 (body 0x82214A00)

    void AddRuleNodeTypes();            // @ 0x82214A60
    void AddGroupNodeTypes();           // @ 0x82215670
    void LoadRules();                   // @ 0x82215830
    void LoadGroups();                  // @ 0x822159E8

    gdUnlockRuleData* FindRule(const char* name) const;     // @ 0x821EDBE8

    XmlTree m_ruleTree = MakeXmlTree();         // +0x04
    XmlTree m_groupTree = MakeXmlTree();        // +0x14
    int32_t m_limitedRuleCount = 0;             // +0x24  rules with a GlobalLimit
    xmlArray<gdUnlockRuleData*> m_rules;        // +0x28
    struct {
        void** m_ppBuckets = nullptr;
        uint16_t m_bucketCount = 0;
        uint16_t m_entryCount = 0;
    } m_rulesByName;                            // +0x30  atHashMap from rule name to rule
    gdUnlockGroupData* m_groups[UNLOCK_GROUP_COUNT] = {};   // +0x38
};
