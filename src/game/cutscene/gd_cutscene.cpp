/**
 * gd_cutscene.cpp — cut scene scripts, as read from XML
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The messages about missing properties are compiled out in the shipped game;
 * a script with a mistake is used as it is.
 */

#include "game/gd_cutscene.hpp"

#include <cstring>
#include <strings.h>

#include "game/message_names.hpp"

extern void rage_debugLog(const void* fmt, ...);    // @ 0x8240E6D0, no-op in the shipped game
extern "C" void rage_free(void* block);             // @ 0x820C00C0

namespace {

// Table at 0x825C2B34, in the order of gdCSActionIfData::Condition.
const char* const kConditionNames[gdCSActionIfData::kConditionCount] = {
    "FocusPlayer", "IsServer", "WinPoint", "LosePoint", "Random", "GameType", "ArenaType",
};

constexpr int32_t kLevelIntroMusic = 7;

bool IsEmpty(const char* text) {
    return text == nullptr || *text == '\0';
}

/** What every IsType of an action does. */
bool IsActionTypeOrBase(uint32_t typeId, uint32_t ownTypeId) {
    return typeId == gdCSActionData::kTypeId || IsTypeOrBase(typeId, ownTypeId);
}

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// gdCutSceneNames, gdCSNameData
// ─────────────────────────────────────────────────────────────────────────────

/** gdCutSceneNames::IsType @ 0x8240E5F8 | size: 0x48 */
bool gdCutSceneNames::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, kTypeId);
}

/** gdCutSceneNames::GetTypeName @ 0x8240E640 | size: 0xC */
const char* gdCutSceneNames::GetTypeName() const {
    return "gdCutSceneNames";
}

/** gdCSNameData::~gdCSNameData @ 0x821D0168, shared with other nodes that own two strings */
gdCSNameData::~gdCSNameData() {
    rage_free(m_triggerMessage);
    rage_free(m_fileName);
}

/** gdCSNameData::PostLoadProperties @ 0x8240E828 | size: 0xA8 */
void gdCSNameData::PostLoadProperties() {
    xmlDataNode::PostLoadProperties();
    if (IsEmpty(m_fileName)) {
        rage_debugLog("gdCSNameData::PostLoadProperties() - missing property 'FileName'");
    }
    if (m_triggerMessage != nullptr) {
        m_triggerMessageId = FindMsgCS(m_triggerMessage);
        if (m_triggerMessageId == 0) {
            rage_debugLog("gdCSNameData::PostLoadProperties() - unknown trigger message '%s'", m_triggerMessage);
        }
    }
}

/** gdCSNameData::IsType @ 0x8240E6D8 | size: 0x48 */
bool gdCSNameData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, kTypeId);
}

/** gdCSNameData::RegisterFields @ 0x8240E7B8 | size: 0x6C */
void gdCSNameData::RegisterFields() {
    RegisterSerializedField(this, "FileName", &m_fileName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "TriggerMsg", &m_triggerMessage, &g_stringFieldType, 0);
}

/** gdCSNameData::GetTypeName @ 0x8240E720 | size: 0xC */
const char* gdCSNameData::GetTypeName() const {
    return "gdCSNameData";
}

// ─────────────────────────────────────────────────────────────────────────────
// gdCSActionData
// ─────────────────────────────────────────────────────────────────────────────

/** Only inlined copies of this exist, as every action has its own. */
bool gdCSActionData::IsType(uint32_t typeId) const {
    return IsActionTypeOrBase(typeId, kTypeId);
}

/** gdCSActionData::RegisterFields @ 0x8240E8D0 | size: 0x1C. Inlined in the actions that have more fields. */
void gdCSActionData::RegisterFields() {
    RegisterSerializedField(this, "EndDependent", &m_isEndDependent, &g_boolFieldType, 0);
}

// ─────────────────────────────────────────────────────────────────────────────
// gdCutSceneData
// ─────────────────────────────────────────────────────────────────────────────

/** gdCutSceneData::~gdCutSceneData @ 0x8240E948, shared with other nodes that own one string */
gdCutSceneData::~gdCutSceneData() {
    rage_free(m_skipMessage);
}

/** gdCutSceneData::PostLoadProperties @ 0x8240EA10 | size: 0x68 */
void gdCutSceneData::PostLoadProperties() {
    xmlDataNode::PostLoadProperties();
    if (m_skipMessage != nullptr) {
        m_skipMessageId = FindMsgCS(m_skipMessage);
        if (m_skipMessageId == 0) {
            rage_debugLog("gdCutSceneData::PostLoadProperties() - unknown skip message '%s'", m_skipMessage);
        }
    }
}

/** gdCutSceneData::IsType @ 0x8240E8F0 | size: 0x58 */
bool gdCutSceneData::IsType(uint32_t typeId) const {
    return IsActionTypeOrBase(typeId, kTypeId);
}

/** gdCutSceneData::RegisterFields @ 0x8240E9A8 | size: 0x64. A script has no "EndDependent". */
void gdCutSceneData::RegisterFields() {
    RegisterSerializedField(this, "SkipMsg", &m_skipMessage, &g_stringFieldType, 0);
    RegisterSerializedField(this, "SkippableBy", &m_skippableBy, &g_xmlType_Int, 0);
}

/** gdCutSceneData::GetTypeName @ 0x82347030 | size: 0xC */
const char* gdCutSceneData::GetTypeName() const {
    return "CutScene";
}

// ─────────────────────────────────────────────────────────────────────────────
// Actions that contain others
// ─────────────────────────────────────────────────────────────────────────────

/** gdCSActionDoTogetherData::IsType @ 0x8240EA78 | size: 0x58 */
bool gdCSActionDoTogetherData::IsType(uint32_t typeId) const {
    return IsActionTypeOrBase(typeId, kTypeId);
}

/** gdCSActionDoTogetherData::GetTypeName @ 0x823470D8 | size: 0xC */
const char* gdCSActionDoTogetherData::GetTypeName() const {
    return "DoTogether";
}

/** gdCSActionDoInOrderData::IsType @ 0x8240EAD0 | size: 0x58 */
bool gdCSActionDoInOrderData::IsType(uint32_t typeId) const {
    return IsActionTypeOrBase(typeId, kTypeId);
}

/** gdCSActionDoInOrderData::GetTypeName @ 0x82347170 | size: 0xC */
const char* gdCSActionDoInOrderData::GetTypeName() const {
    return "DoInOrder";
}

/** gdCSActionLoopData::IsType @ 0x8240EB28 | size: 0x58 */
bool gdCSActionLoopData::IsType(uint32_t typeId) const {
    return IsActionTypeOrBase(typeId, kTypeId);
}

/** gdCSActionLoopData::RegisterFields @ 0x8240EB80 | size: 0x64 */
void gdCSActionLoopData::RegisterFields() {
    gdCSActionData::RegisterFields();
    RegisterSerializedField(this, "NumTimes", &m_numTimes, &g_xmlType_Int, 0);
}

/** gdCSActionLoopData::GetTypeName @ 0x82347208 | size: 0xC */
const char* gdCSActionLoopData::GetTypeName() const {
    return "Loop";
}

/** gdCSActionElseData::IsType @ 0x8240F0A0 | size: 0x58 */
bool gdCSActionElseData::IsType(uint32_t typeId) const {
    return IsActionTypeOrBase(typeId, kTypeId);
}

/** gdCSActionElseData::GetTypeName @ 0x82347360 | size: 0xC */
const char* gdCSActionElseData::GetTypeName() const {
    return "Else";
}

// ─────────────────────────────────────────────────────────────────────────────
// gdCSActionIfData
// ─────────────────────────────────────────────────────────────────────────────

/** gdCSActionIfData::~gdCSActionIfData @ 0x8240EC40 | size: 0x6C */
gdCSActionIfData::~gdCSActionIfData() {
    rage_free(m_arenaTypeName);
    rage_free(m_gameTypeName);
    rage_free(m_conditionName);
}

/**
 * gdCSActionIfData::PostLoadProperties @ 0x8240ED80 | size: 0x320
 *
 * Turns the names into numbers and reports what the condition needs but does
 * not have. A missing "Condition" crashes here, as in the original.
 */
void gdCSActionIfData::PostLoadProperties() {
    xmlDataNode::PostLoadProperties();

    int condition = 0;
    while (condition < kConditionCount && std::strcmp(kConditionNames[condition], m_conditionName) != 0) {
        ++condition;
    }
    if (condition < kConditionCount) {
        m_condition = condition;
    } else {
        rage_debugLog("gdCSActionIfData::PostLoadProperties() - unknown if-statement condition '%s'", m_conditionName);
    }

    switch (m_condition) {
        case kFocusPlayer:
        case kIsServer:
        case kWinPoint:
        case kLosePoint:
            if (m_playerId == -1) {
                rage_debugLog("gdCSActionIfData::PostLoadProperties() - condition '%s' requires property 'PlayerID'",
                              m_conditionName);
            }
            break;

        case kRandom:
            if (m_percent == -1) {
                rage_debugLog("gdCSActionIfData::PostLoadProperties() - condition '%s' requires property 'Percent'",
                              m_conditionName);
            } else if (m_percent > 100) {
                rage_debugLog("gdCSActionIfData::PostLoadProperties() - property 'Percent' cannot exceed %d", 100);
            }
            break;

        case kGameType:
            if (IsEmpty(m_gameTypeName)) {
                rage_debugLog("gdCSActionIfData::PostLoadProperties() - condition '%s' requires property 'GameType'",
                              m_conditionName);
            } else if (std::strcmp(m_gameTypeName, "Tournament") == 0) {
                m_gameType = kTournament;
            } else if (std::strcmp(m_gameTypeName, "Exhibition") == 0) {
                m_gameType = kExhibition;
            } else {
                rage_debugLog("gdCSActionIfData::PostLoadProperties() - property 'GameType' has invalid value '%s'",
                              m_gameTypeName);
            }
            break;

        case kArenaType:
            if (IsEmpty(m_arenaTypeName)) {
                rage_debugLog("gdCSActionIfData::PostLoadProperties() - condition '%s' requires property 'ArenaType'",
                              m_conditionName);
            } else if (std::strcmp(m_arenaTypeName, "Arena") == 0) {
                m_arenaType = kArena;
            } else if (std::strcmp(m_arenaTypeName, "NonArena") == 0) {
                m_arenaType = kNonArena;
            } else {
                rage_debugLog("gdCSActionIfData::PostLoadProperties() - property 'ArenaType' has invalid value '%s'",
                              m_arenaTypeName);
            }
            break;

        default:
            break;
    }
}

/** gdCSActionIfData::IsType @ 0x8240EBE8 | size: 0x58 */
bool gdCSActionIfData::IsType(uint32_t typeId) const {
    return IsActionTypeOrBase(typeId, kTypeId);
}

/** gdCSActionIfData::RegisterFields @ 0x8240ECB0 | size: 0xD0 */
void gdCSActionIfData::RegisterFields() {
    gdCSActionData::RegisterFields();
    RegisterSerializedField(this, "Condition", &m_conditionName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "PlayerID", &m_playerId, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "Percent", &m_percent, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "GameType", &m_gameTypeName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "ArenaType", &m_arenaTypeName, &g_stringFieldType, 0);
}

/** gdCSActionIfData::GetTypeName @ 0x823472A8 | size: 0xC */
const char* gdCSActionIfData::GetTypeName() const {
    return "If";
}

// ─────────────────────────────────────────────────────────────────────────────
// gdCSActionWaitData
// ─────────────────────────────────────────────────────────────────────────────

/** gdCSActionWaitData::IsType @ 0x8240F0F8 | size: 0x58 */
bool gdCSActionWaitData::IsType(uint32_t typeId) const {
    return IsActionTypeOrBase(typeId, kTypeId);
}

/** gdCSActionWaitData::RegisterFields @ 0x8240F150 | size: 0x64 */
void gdCSActionWaitData::RegisterFields() {
    gdCSActionData::RegisterFields();
    RegisterSerializedField(this, "Time", &m_time, &g_floatFieldType, 0);
}

/** gdCSActionWaitData::GetTypeName @ 0x823473F8 | size: 0xC */
const char* gdCSActionWaitData::GetTypeName() const {
    return "Wait";
}

// ─────────────────────────────────────────────────────────────────────────────
// gdCSActionCamAnimData
// ─────────────────────────────────────────────────────────────────────────────

/** gdCSActionCamAnimData::~gdCSActionCamAnimData @ 0x8240E948, shared */
gdCSActionCamAnimData::~gdCSActionCamAnimData() {
    rage_free(m_fileName);
}

/** gdCSActionCamAnimData::PostLoadProperties @ 0x8240F2A0 | size: 0x6C */
void gdCSActionCamAnimData::PostLoadProperties() {
    xmlDataNode::PostLoadProperties();
    if (IsEmpty(m_fileName)) {
        rage_debugLog("gdCSActionCamAnimData::PostLoadProperties() - missing property 'FileName'");
    }
}

/** gdCSActionCamAnimData::IsType @ 0x8240F1B8 | size: 0x58 */
bool gdCSActionCamAnimData::IsType(uint32_t typeId) const {
    return IsActionTypeOrBase(typeId, kTypeId);
}

/** gdCSActionCamAnimData::RegisterFields @ 0x8240F210 | size: 0x8C */
void gdCSActionCamAnimData::RegisterFields() {
    gdCSActionData::RegisterFields();
    RegisterSerializedField(this, "FileName", &m_fileName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "NoRepeat", &m_isNoRepeat, &g_boolFieldType, 0);
}

/** gdCSActionCamAnimData::GetTypeName @ 0x82347498 | size: 0xC */
const char* gdCSActionCamAnimData::GetTypeName() const {
    return "CamAnim";
}

// ─────────────────────────────────────────────────────────────────────────────
// gdCSActionCharAnimData
// ─────────────────────────────────────────────────────────────────────────────

/** gdCSActionCharAnimData::~gdCSActionCharAnimData @ 0x8240DCB8, shared */
gdCSActionCharAnimData::~gdCSActionCharAnimData() {
    rage_free(m_fileName);
}

/** gdCSActionCharAnimData::PostLoadProperties @ 0x8240F450 | size: 0x84 */
void gdCSActionCharAnimData::PostLoadProperties() {
    xmlDataNode::PostLoadProperties();
    if (m_playerId == -1) {
        rage_debugLog("gdCSActionCharAnimData::PostLoadProperties() - missing property 'PlayerID'");
    }
    if (IsEmpty(m_fileName)) {
        rage_debugLog("gdCSActionCharAnimData::PostLoadProperties() - missing property 'FileName'");
    }
}

/** gdCSActionCharAnimData::IsType @ 0x8240F310 | size: 0x58 */
bool gdCSActionCharAnimData::IsType(uint32_t typeId) const {
    return IsActionTypeOrBase(typeId, kTypeId);
}

/** gdCSActionCharAnimData::RegisterFields @ 0x8240F368 | size: 0xE4 */
void gdCSActionCharAnimData::RegisterFields() {
    gdCSActionData::RegisterFields();
    RegisterSerializedField(this, "PlayerID", &m_playerId, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "FileName", &m_fileName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "UseCamera", &m_isCameraUsed, &g_boolFieldType, 0);
    RegisterSerializedField(this, "NoRepeatAnim", &m_isNoRepeatAnim, &g_boolFieldType, 0);
    RegisterSerializedField(this, "NoRepeatCam", &m_isNoRepeatCam, &g_boolFieldType, 0);
}

/** gdCSActionCharAnimData::GetTypeName @ 0x82347538 | size: 0xC */
const char* gdCSActionCharAnimData::GetTypeName() const {
    return "CharAnim";
}

// ─────────────────────────────────────────────────────────────────────────────
// gdCSActionCharVisibleData
// ─────────────────────────────────────────────────────────────────────────────

/** gdCSActionCharVisibleData::PostLoadProperties @ 0x8240F5C0 | size: 0x44 */
void gdCSActionCharVisibleData::PostLoadProperties() {
    xmlDataNode::PostLoadProperties();
    if (m_playerId == -1) {
        rage_debugLog("gdCSActionCharVisibleData::PostLoadProperties() - missing property 'PlayerID'");
    }
}

/** gdCSActionCharVisibleData::IsType @ 0x8240F4D8 | size: 0x58 */
bool gdCSActionCharVisibleData::IsType(uint32_t typeId) const {
    return IsActionTypeOrBase(typeId, kTypeId);
}

/** gdCSActionCharVisibleData::RegisterFields @ 0x8240F530 | size: 0x8C */
void gdCSActionCharVisibleData::RegisterFields() {
    gdCSActionData::RegisterFields();
    RegisterSerializedField(this, "PlayerID", &m_playerId, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "Visible", &m_isVisible, &g_boolFieldType, 0);
}

/** gdCSActionCharVisibleData::GetTypeName @ 0x823475E8 | size: 0xC */
const char* gdCSActionCharVisibleData::GetTypeName() const {
    return "CharVisible";
}

// ─────────────────────────────────────────────────────────────────────────────
// gdCSActionPlayAudioData
// ─────────────────────────────────────────────────────────────────────────────

/** gdCSActionPlayAudioData::~gdCSActionPlayAudioData @ 0x8240F9A0, shared */
gdCSActionPlayAudioData::~gdCSActionPlayAudioData() {
    rage_free(m_audioEventName);
    rage_free(m_audioEventTypeName);
}

/** gdCSActionPlayAudioData::PostLoadProperties @ 0x8240F6F0 | size: 0x128 */
void gdCSActionPlayAudioData::PostLoadProperties() {
    xmlDataNode::PostLoadProperties();
    if (IsEmpty(m_audioEventTypeName)) {
        rage_debugLog("gdCSActionPlayAudioData::PostLoadProperties() - missing property 'AudioEventType'");
    }
    if (m_audioEventName == nullptr) {
        rage_debugLog("gdCSActionPlayAudioData::PostLoadProperties() - missing property 'AudioEvent'");
    }

    if (strcasecmp("kMusic", m_audioEventTypeName) == 0) {
        m_audioEventType = kMusic;
    } else if (strcasecmp("kIntroAnnouncement", m_audioEventTypeName) == 0) {
        m_audioEventType = kIntroAnnouncement;
    } else {
        rage_debugLog("gdCSActionPlayAudioData::PostLoadProperties() - unknown audio event type: '%s'",
                      m_audioEventTypeName);
    }

    if (strcasecmp("LevelIntro", m_audioEventName) == 0) {
        m_musicCue = kLevelIntroMusic;
    } else if (m_audioEventType == kMusic) {
        rage_debugLog("gdCSActionPlayAudioData::PostLoadProperties() - unknown audio event ID: '%s'", m_audioEventName);
    }
}

/** gdCSActionPlayAudioData::IsType @ 0x8240F608 | size: 0x58 */
bool gdCSActionPlayAudioData::IsType(uint32_t typeId) const {
    return IsActionTypeOrBase(typeId, kTypeId);
}

/** gdCSActionPlayAudioData::RegisterFields @ 0x8240F660 | size: 0x8C */
void gdCSActionPlayAudioData::RegisterFields() {
    gdCSActionData::RegisterFields();
    RegisterSerializedField(this, "AudioEventType", &m_audioEventTypeName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "AudioEvent", &m_audioEventName, &g_stringFieldType, 0);
}

/** gdCSActionPlayAudioData::GetTypeName @ 0x82347688 | size: 0xC */
const char* gdCSActionPlayAudioData::GetTypeName() const {
    return "PlayAudio";
}

// ─────────────────────────────────────────────────────────────────────────────
// Actions of the level and its bystanders
// ─────────────────────────────────────────────────────────────────────────────

/** gdCSActionLvlAnimData::~gdCSActionLvlAnimData @ 0x8240E948, shared */
gdCSActionLvlAnimData::~gdCSActionLvlAnimData() {
    rage_free(m_animName);
}

/** gdCSActionLvlAnimData::PostLoadProperties @ 0x8240F8D8 | size: 0x6C */
void gdCSActionLvlAnimData::PostLoadProperties() {
    xmlDataNode::PostLoadProperties();
    if (IsEmpty(m_animName)) {
        rage_debugLog("gdCSActionLvlAnimData::PostLoadProperties() - missing property 'AnimName'");
    }
}

/** gdCSActionLvlAnimData::IsType @ 0x8240F818 | size: 0x58 */
bool gdCSActionLvlAnimData::IsType(uint32_t typeId) const {
    return IsActionTypeOrBase(typeId, kTypeId);
}

/** gdCSActionLvlAnimData::RegisterFields @ 0x8240F870 | size: 0x64 */
void gdCSActionLvlAnimData::RegisterFields() {
    gdCSActionData::RegisterFields();
    RegisterSerializedField(this, "AnimName", &m_animName, &g_stringFieldType, 0);
}

/** gdCSActionLvlAnimData::GetTypeName @ 0x82347730 | size: 0xC */
const char* gdCSActionLvlAnimData::GetTypeName() const {
    return "LvlAnim";
}

/** gdCSActionLvlAmbAnimData::~gdCSActionLvlAmbAnimData @ 0x8240F9A0, shared */
gdCSActionLvlAmbAnimData::~gdCSActionLvlAmbAnimData() {
    rage_free(m_animName);
    rage_free(m_ambName);
}

/** gdCSActionLvlAmbAnimData::PostLoadProperties @ 0x8240FAA0 | size: 0xAC */
void gdCSActionLvlAmbAnimData::PostLoadProperties() {
    xmlDataNode::PostLoadProperties();
    if (IsEmpty(m_ambName)) {
        rage_debugLog("gdCSActionLvlAmbAnimData::PostLoadProperties() - missing property 'AmbName'");
    }
    if (IsEmpty(m_animName)) {
        rage_debugLog("gdCSActionLvlAmbAnimData::PostLoadProperties() - missing property 'AnimName'");
    }
}

/** gdCSActionLvlAmbAnimData::IsType @ 0x8240F948 | size: 0x58 */
bool gdCSActionLvlAmbAnimData::IsType(uint32_t typeId) const {
    return IsActionTypeOrBase(typeId, kTypeId);
}

/** gdCSActionLvlAmbAnimData::RegisterFields @ 0x8240FA08 | size: 0x94 */
void gdCSActionLvlAmbAnimData::RegisterFields() {
    gdCSActionData::RegisterFields();
    RegisterSerializedField(this, "AmbName", &m_ambName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "AnimName", &m_animName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "Immediate", &m_isImmediate, &g_boolFieldType, 0);
}

/** gdCSActionLvlAmbAnimData::GetTypeName @ 0x823477C8 | size: 0xC */
const char* gdCSActionLvlAmbAnimData::GetTypeName() const {
    return "LvlAmbAnim";
}

/** gdCSActionCharAmbAnimData::~gdCSActionCharAmbAnimData @ 0x8240FBA8, shared */
gdCSActionCharAmbAnimData::~gdCSActionCharAmbAnimData() {
    rage_free(m_animName);
    rage_free(m_ambName);
}

/** gdCSActionCharAmbAnimData::PostLoadProperties @ 0x8240FCC8 | size: 0xC4 */
void gdCSActionCharAmbAnimData::PostLoadProperties() {
    xmlDataNode::PostLoadProperties();
    if (m_playerId == -1) {
        rage_debugLog("gdCSActionCharAmbAnimData::PostLoadProperties() - missing property 'PlayerID'");
    }
    if (IsEmpty(m_ambName)) {
        rage_debugLog("gdCSActionCharAmbAnimData::PostLoadProperties() - missing property 'AmbName'");
    }
    if (IsEmpty(m_animName)) {
        rage_debugLog("gdCSActionCharAmbAnimData::PostLoadProperties() - missing property 'AnimName'");
    }
}

/** gdCSActionCharAmbAnimData::IsType @ 0x8240FB50 | size: 0x58 */
bool gdCSActionCharAmbAnimData::IsType(uint32_t typeId) const {
    return IsActionTypeOrBase(typeId, kTypeId);
}

/** gdCSActionCharAmbAnimData::RegisterFields @ 0x8240FC10 | size: 0xB4 */
void gdCSActionCharAmbAnimData::RegisterFields() {
    gdCSActionData::RegisterFields();
    RegisterSerializedField(this, "PlayerID", &m_playerId, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "AmbName", &m_ambName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "AnimName", &m_animName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "Immediate", &m_isImmediate, &g_boolFieldType, 0);
}

/** gdCSActionCharAmbAnimData::GetTypeName @ 0x82347868 | size: 0xC */
const char* gdCSActionCharAmbAnimData::GetTypeName() const {
    return "CharAmbAnim";
}

/** gdCSActionShowAllAmbientsData::IsType @ 0x8240FD90 | size: 0x58 */
bool gdCSActionShowAllAmbientsData::IsType(uint32_t typeId) const {
    return IsActionTypeOrBase(typeId, kTypeId);
}

/** gdCSActionShowAllAmbientsData::RegisterFields @ 0x8240FDE8 | size: 0x6C */
void gdCSActionShowAllAmbientsData::RegisterFields() {
    gdCSActionData::RegisterFields();
    RegisterSerializedField(this, "Show", &m_isShown, &g_boolFieldType, 0);
}

/** gdCSActionShowAllAmbientsData::GetTypeName @ 0x82347910 | size: 0xC */
const char* gdCSActionShowAllAmbientsData::GetTypeName() const {
    return "ShowAllAmbients";
}
