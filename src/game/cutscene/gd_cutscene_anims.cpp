/**
 * gd_cutscene_anims.cpp — the animations and camera shots of cut scenes, and
 * the random choice between them
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Shots and animations are not repeated until all have been used, if the
 * script asks for that.
 */

#include "game/gd_cutscene.hpp"

#include <cstring>
#include <strings.h>

#include "cutscene_internal.hpp"
#include "game/gd_cutscene_strings.hpp"
#include "rage/audio/aud_string_map.hpp"

extern void* g_pGameData;               // @ 0x825EAB28  the characters picked for a match
extern void* g_pIntensityMgr;           // @ 0x8271A308  see MatchEmotionView
extern void* plrPlayerMgr_GetCharData(void* slots, uint32_t playerIndex);  // @ 0x821C9C00 (was pg_9C00_g)  character of a player

int32_t g_cutSceneShotSetIndex = -1;    // @ 0x825C46C4
float g_emotionRangeTolerance = 0.0f;   // @ 0x82715FAC  widens every emotion range; nothing that sets it was found

namespace {

struct MatchEmotionView {
    uint8_t m_unk00[0x40];
    float   m_emotion[2];               // +0x40  by player index
};

struct CharacterView {
    struct Info {
        uint8_t     m_unk00[0x10];
        const char* m_pName;            // +0x10
    };
    uint8_t     m_unk00[0x2C];
    const Info* m_pInfo;                // +0x2C
};

/** A command line option: its name, then its value or null. */
struct CommandLineOption {
    const char* m_pName;
    const char* m_pValue;
    uint32_t    m_unk08[3];
};

// @ 0x825D1C44. Nothing that sets the value has been found.
const CommandLineOption g_noCutSceneDebugOption = {"nocsdebug", nullptr, {}};

// @ 0x82602020  file name of the last animation chosen for a character. A scene
// with two characters uses it to give the second one a different animation.
char g_lastCharacterAnimation[64];

// @ 0x8262F660  animation files by name
rage::audStringMap<XmlTree*> g_cutSceneAnimations;

bool IsEmpty(const char* text) {
    return text == nullptr || *text == '\0';
}

bool IsCutSceneDebugEnabled() {
    return g_noCutSceneDebugOption.m_pValue == nullptr;
}

/** @ 0x821DD298 | size: 0x80 — position of a shot in a shot set, or -1. */
int32_t FindShotInSet(const gdShotSet* set, const char* shotName) {
    for (int32_t i = 0; i < set->m_shotNameCount; ++i) {
        if (std::strcmp(shotName, set->m_ppShotNames[i]->m_pName) == 0) {
            return i;
        }
    }
    return -1;
}

/** Stores the children that are of type Node. Expanded inline in the original. */
template <typename Node>
void CollectChildren(xmlDataNode* parent, gdCSArray<Node*>& children) {
    uint32_t count = 0;
    for (const xmlDataNode* child = parent->m_pFirstChild; child != nullptr; child = child->m_pNextSibling) {
        if (child->IsType(Node::kTypeId)) {
            ++count;
        }
    }
    children.Allocate(count);
    for (xmlDataNode* child = parent->m_pFirstChild; child != nullptr; child = child->m_pNextSibling) {
        if (child->IsType(Node::kTypeId)) {
            children.Append(static_cast<Node*>(child));
        }
    }
}

/** Makes one flag for each entry of another array. */
void InitFlags(gdCSArray<bool>& flags, int count, bool value) {
    flags.Allocate(count);
    for (int i = 0; i < count; ++i) {
        flags.Append(value);
    }
}

/**
 * Picks an enabled shot at random, by weight. If noRepeat is set, only shots
 * that have not been used yet qualify. The body of 0x8240CF30 and 0x8240E3D8.
 *
 * A total weight of 0 is a division by zero, as in the original.
 */
template <typename Shot>
Shot* PickRandomShot(gdCSArray<Shot*>& shots, gdCSArray<bool>& isUsed, bool noRepeat) {
    bool areAllUsed = true;
    for (int i = 0; i < isUsed.m_count && areAllUsed; ++i) {
        areAllUsed = isUsed[i] || !shots[i]->m_isEnabled;
    }
    if (areAllUsed) {
        for (int i = 0; i < isUsed.m_count; ++i) {
            isUsed[i] = false;
        }
    }

    const auto qualifies = [&](int i) { return shots[i]->m_isEnabled && !(noRepeat && isUsed[i]); };

    int32_t totalWeight = 0;
    for (int i = 0; i < shots.m_count; ++i) {
        if (qualifies(i)) {
            totalWeight += shots[i]->m_weight;
        }
    }

    int32_t remaining = NextRandom() % totalWeight;
    for (int i = 0; i < shots.m_count; ++i) {
        if (qualifies(i)) {
            remaining -= shots[i]->m_weight;
            if (remaining < 0) {
                isUsed[i] = true;
                return shots[i];
            }
        }
    }
    return nullptr;
}

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// gdCSCharCamShotName, gdCSCharCamShotNameSeq
// ─────────────────────────────────────────────────────────────────────────────

/** gdCSCharCamShotName::~gdCSCharCamShotName @ 0x8240FBA8 | size: 0x64, shared */
gdCSCharCamShotName::~gdCSCharCamShotName() {
    rage_free(m_shotNameNegZ);
    rage_free(m_shotNamePosZ);
}

/** gdCSCharCamShotName::PostLoadProperties @ 0x8240C5C0 | size: 0x12C */
void gdCSCharCamShotName::PostLoadProperties() {
    xmlDataNode::PostLoadProperties();
    if (m_weight < 0) {
        rage_debugLog("gdCSCharCamShotName::PostLoadProperties() - cannot have negative weight");
    }
    if (IsEmpty(m_shotNamePosZ)) {
        rage_debugLog("gdCSCharCamShotName::PostLoadProperties() - missing property 'ShotNamePosZ'");
    }
    if (IsEmpty(m_shotNameNegZ)) {
        rage_debugLog("gdCSCharCamShotName::PostLoadProperties() - missing property 'ShotNameNegZ'");
    }

    static const char kShotNotFound[] =
        "gdCSCharCamShotName::PostLoadProperties() - shot name '%s' does not exist in set '%s'";
    const gdShotSet* const set = GetCutSceneShotSet();
    m_shotPosZ = FindShotInSet(set, m_shotNamePosZ);
    if (m_shotPosZ == -1) {
        rage_debugLog(kShotNotFound, m_shotNamePosZ, "CutScene");
    }
    m_shotNegZ = FindShotInSet(set, m_shotNameNegZ);
    if (m_shotNegZ == -1) {
        rage_debugLog(kShotNotFound, m_shotNameNegZ, "CutScene");
    }
}

/** gdCSCharCamShotName::IsType @ 0x8240C420 | size: 0x48 */
bool gdCSCharCamShotName::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, kTypeId);
}

/** gdCSCharCamShotName::RegisterFields @ 0x8240C510 | size: 0xAC */
void gdCSCharCamShotName::RegisterFields() {
    RegisterSerializedField(this, "Weight", &m_weight, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "Enable", &m_isEnabled, &g_boolFieldType, 0);
    RegisterSerializedField(this, "ShotNamePosZ", &m_shotNamePosZ, &g_stringFieldType, 0);
    RegisterSerializedField(this, "ShotNameNegZ", &m_shotNameNegZ, &g_stringFieldType, 0);
}

/** gdCSCharCamShotName::GetTypeName @ 0x8240C468 | size: 0xC */
const char* gdCSCharCamShotName::GetTypeName() const {
    return "gdCSCharCamShotName";
}

/** gdCSCharCamShotNameSeq::PostLoadProperties @ 0x8240C878 | size: 0x44. The names of a sequence itself are not used. */
void gdCSCharCamShotNameSeq::PostLoadProperties() {
    xmlDataNode::PostLoadProperties();
    if (m_weight < 0) {
        rage_debugLog("gdCSCharCamShotNameSeq::PostLoadProperties() - cannot have negative weight");
    }
}

/** gdCSCharCamShotNameSeq::PostLoadChildren @ 0x8240C8C0 | size: 0xCC */
void gdCSCharCamShotNameSeq::PostLoadChildren() {
    CollectChildren(this, m_shots);
}

/** gdCSCharCamShotNameSeq::IsType @ 0x8240C6F0 | size: 0x58 */
bool gdCSCharCamShotNameSeq::IsType(uint32_t typeId) const {
    return typeId == kTypeId || gdCSCharCamShotName::IsType(typeId);
}

/** gdCSCharCamShotNameSeq::GetTypeName @ 0x8240C748 | size: 0xC */
const char* gdCSCharCamShotNameSeq::GetTypeName() const {
    return "gdCSCharCamShotNameSeq";
}

// ─────────────────────────────────────────────────────────────────────────────
// gdCSCamAnimShotName, gdCSCamAnimShotNameSeq
// ─────────────────────────────────────────────────────────────────────────────

/** gdCSCamAnimShotName::~gdCSCamAnimShotName @ 0x8240DCB8 | size: 0x5C, shared */
gdCSCamAnimShotName::~gdCSCamAnimShotName() {
    rage_free(m_shotName);
}

/** gdCSCamAnimShotName::PostLoadProperties @ 0x8240DDC0 | size: 0xF4 */
void gdCSCamAnimShotName::PostLoadProperties() {
    xmlDataNode::PostLoadProperties();
    if (m_weight < 0) {
        rage_debugLog(g_str_gdCSCamAnimShotName_negWeight);
    }
    if (IsEmpty(m_shotName)) {
        rage_debugLog(g_str_gdCSCamAnimShotName_missingShotName);
    }
    if (m_timeOffset < 0.0f) {
        rage_debugLog(g_str_gdCSCamAnimShotName_negTimeOffset);
    }
    m_shot = FindShotInSet(GetCutSceneShotSet(), m_shotName);
    if (m_shot == -1) {
        rage_debugLog(g_str_gdCSCamAnimShotName_shotNotFound, m_shotName, "CutScene");
    }
}

/** gdCSCamAnimShotName::IsType @ 0x8240DBC0 | size: 0x48 */
bool gdCSCamAnimShotName::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, kTypeId);
}

/** gdCSCamAnimShotName::RegisterFields @ 0x8240DD18 | size: 0xA4 */
void gdCSCamAnimShotName::RegisterFields() {
    RegisterSerializedField(this, "Weight", &m_weight, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "Enable", &m_isEnabled, &g_boolFieldType, 0);
    RegisterSerializedField(this, "ShotName", &m_shotName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "TimeOffset", &m_timeOffset, &g_floatFieldType, 0);
}

/** gdCSCamAnimShotName::GetTypeName @ 0x8240DC08 | size: 0xC */
const char* gdCSCamAnimShotName::GetTypeName() const {
    return "gdCSCamAnimShotName";
}

/** gdCSCamAnimShotNameSeq::PostLoadProperties @ 0x8240E038 | size: 0x44. The name of a sequence itself is not used. */
void gdCSCamAnimShotNameSeq::PostLoadProperties() {
    xmlDataNode::PostLoadProperties();
    if (m_weight < 0) {
        rage_debugLog("gdCSCamAnimShotNameSeq::PostLoadProperties() - cannot have negative weight");
    }
}

/** gdCSCamAnimShotNameSeq::PostLoadChildren @ 0x8240E080 | size: 0xCC */
void gdCSCamAnimShotNameSeq::PostLoadChildren() {
    CollectChildren(this, m_shots);
}

/** gdCSCamAnimShotNameSeq::IsType @ 0x8240DEB8 | size: 0x58 */
bool gdCSCamAnimShotNameSeq::IsType(uint32_t typeId) const {
    return typeId == kTypeId || gdCSCamAnimShotName::IsType(typeId);
}

/** gdCSCamAnimShotNameSeq::GetTypeName @ 0x8240DF10 | size: 0xC */
const char* gdCSCamAnimShotNameSeq::GetTypeName() const {
    return "gdCSCamAnimShotNameSeq";
}

// ─────────────────────────────────────────────────────────────────────────────
// gdCSCamAnimNames
// ─────────────────────────────────────────────────────────────────────────────

/** gdCSCamAnimNames::PostLoadChildren @ 0x8240E2D8 | size: 0x100 */
void gdCSCamAnimNames::PostLoadChildren() {
    CollectChildren(this, m_shots);
    InitFlags(m_isShotUsed, m_shots.m_count, false);
}

/** gdCSCamAnimNames::IsType @ 0x8240E150 | size: 0x48 */
bool gdCSCamAnimNames::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, kTypeId);
}

/** gdCSCamAnimNames::GetTypeName @ 0x8240E198 | size: 0xC */
const char* gdCSCamAnimNames::GetTypeName() const {
    return "gdCSCamAnimNames";
}

/** game_E3D8 @ 0x8240E3D8 | size: 0x21C */
gdCSCamAnimShotName* gdCSCamAnimNames::FindRandShot(bool noRepeat) {
    return PickRandomShot(m_shots, m_isShotUsed, noRepeat);
}

// ─────────────────────────────────────────────────────────────────────────────
// gdCSCharAnimData
// ─────────────────────────────────────────────────────────────────────────────

/** gdCSCharAnimData::~gdCSCharAnimData @ 0x8240CAE0, body 0x8240CB30 | size: 0xA0 */
gdCSCharAnimData::~gdCSCharAnimData() {
    rage_free(m_fileName);
}

/** gdCSCharAnimData::PostLoadProperties @ 0x8240CD00 | size: 0xE8 */
void gdCSCharAnimData::PostLoadProperties() {
    xmlDataNode::PostLoadProperties();
    if (IsEmpty(m_fileName)) {
        rage_debugLog(g_str_gdCSCharAnimData_missingFileName);
    }
    if (m_timeOffset < 0.0f) {
        rage_debugLog(g_str_gdCSCharAnimData_negTimeOffset);
    }
    if (m_weight < 0) {
        rage_debugLog(g_str_gdCSCharAnimData_negWeight);
    }
    if (m_emoteMin < -1.0f || m_emoteMax > 1.0f || m_emoteMin > m_emoteMax) {
        rage_debugLog(g_str_gdCSCharAnimData_invalidEmote);
    }
}

/** gdCSCharAnimData::PostLoadChildren @ 0x8240CDE8 | size: 0x148 */
void gdCSCharAnimData::PostLoadChildren() {
    for (const xmlDataNode* child = m_pFirstChild; child != nullptr; child = child->m_pNextSibling) {
        if (!child->IsType(gdCSCharCamShotName::kTypeId)) {
            rage_debugLog(g_str_gdCSCharAnimData_unknownNode, GetName(), child->GetName());
        }
    }
    CollectChildren(this, m_shots);
    InitFlags(m_isShotUsed, m_shots.m_count, false);
}

/** gdCSCharAnimData::IsType @ 0x8240C990 | size: 0x48 */
bool gdCSCharAnimData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, kTypeId);
}

extern void* g_vectorFieldType;     // @ 0x825CAF9C

/** gdCSCharAnimData::RegisterFields @ 0x8240CBD0 | size: 0x130 */
void gdCSCharAnimData::RegisterFields() {
    RegisterSerializedField(this, "FileName", &m_fileName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "Enable", &m_isEnabled, &g_boolFieldType, 0);
    RegisterSerializedField(this, "Position", m_position, &g_vectorFieldType, 0);
    RegisterSerializedField(this, "Orientation", m_orientation, &g_vectorFieldType, 0);
    RegisterSerializedField(this, "TimeOffset", &m_timeOffset, &g_floatFieldType, 0);
    RegisterSerializedField(this, "Weight", &m_weight, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "EmoteMin", &m_emoteMin, &g_floatFieldType, 0);
    RegisterSerializedField(this, "EmoteMax", &m_emoteMax, &g_floatFieldType, 0);
    RegisterSerializedField(this, "IgnoreEmotion", &m_isEmotionIgnored, &g_boolFieldType, 0);
}

/** gdCSCharAnimData::GetTypeName @ 0x8240C9D8 | size: 0xC */
const char* gdCSCharAnimData::GetTypeName() const {
    return "gdCSCharAnimData";
}

/** pongCSActionCharAnim_CF30_wrh @ 0x8240CF30 | size: 0x1FC */
gdCSCharCamShotName* gdCSCharAnimData::FindRandShot(bool noRepeat) {
    return PickRandomShot(m_shots, m_isShotUsed, noRepeat);
}

// ─────────────────────────────────────────────────────────────────────────────
// gdCSCharAnimNames
// ─────────────────────────────────────────────────────────────────────────────

/** gdCSCharAnimNames::PostLoadChildren @ 0x8240D340 | size: 0x168 */
void gdCSCharAnimNames::PostLoadChildren() {
    CollectChildren(this, m_anims);
    InitFlags(m_isInEmotionRange, m_anims.m_count, true);
    InitFlags(m_isAnimUsed, m_anims.m_count, false);
}

/** gdCSCharAnimNames::IsType @ 0x8240D130 | size: 0x48 */
bool gdCSCharAnimNames::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, kTypeId);
}

/** gdCSCharAnimNames::GetTypeName @ 0x8240D178 | size: 0xC */
const char* gdCSCharAnimNames::GetTypeName() const {
    return "gdCSCharAnimNames";
}

/** gdCSCharAnimNames::FindRandAnimData @ 0x8240D4A8 | size: 0x718 */
gdCSCharAnimData* gdCSCharAnimNames::FindRandAnimData(int playerId, bool noRepeat) {
    const float emotion = static_cast<const MatchEmotionView*>(g_pIntensityMgr)->m_emotion[playerId];
    if (IsCutSceneDebugEnabled()) {
        const CharacterView* const character = static_cast<const CharacterView*>(plrPlayerMgr_GetCharData(g_pGameData, playerId));
        rage_debugLog("\nchoose a CS char anim for player[%d] (%s) with intensity %f", playerId,
                      character->m_pInfo->m_pName, static_cast<double>(emotion));
    }

    for (int i = 0; i < m_isInEmotionRange.m_count; ++i) {
        const gdCSCharAnimData* const anim = m_anims[i];
        m_isInEmotionRange[i] = anim->m_isEmotionIgnored ||
                                (emotion >= anim->m_emoteMin - g_emotionRangeTolerance &&
                                 emotion <= anim->m_emoteMax + g_emotionRangeTolerance);
    }

    // Do not give this character the animation the other one has just got.
    const auto markLastAnimationUsed = [this] {
        for (int i = 0; i < m_anims.m_count; ++i) {
            if (strcasecmp(g_lastCharacterAnimation, m_anims[i]->m_fileName) == 0) {
                m_isAnimUsed[i] = true;
            }
        }
    };
    const auto isUnused = [this](int i) {
        return m_anims[i]->m_isEnabled && m_isInEmotionRange[i] && !m_isAnimUsed[i];
    };
    if (g_lastCharacterAnimation[0] != '\0') {
        markLastAnimationUsed();
    }

    bool areAllUsed = true;
    for (int i = 0; i < m_isAnimUsed.m_count && areAllUsed; ++i) {
        areAllUsed = !isUnused(i);
    }

    // Set while the last animation counts as used only for this choice.
    bool isLastMarked = false;
    if (areAllUsed) {
        if (IsCutSceneDebugEnabled()) {
            rage_debugLog("all qualified animations used once, NEED TO RECYCLE!!!");
        }
        int recycledCount = 0;
        for (int i = 0; i < m_isAnimUsed.m_count; ++i) {
            if (m_isInEmotionRange[i]) {
                m_isAnimUsed[i] = false;
                if (m_anims[i]->m_isEnabled) {
                    ++recycledCount;
                }
            }
        }
        if (noRepeat && m_lastAnim >= 0 && m_isInEmotionRange[m_lastAnim] && recycledCount > 1) {
            if (IsCutSceneDebugEnabled()) {
                rage_debugLog("temporarily mark the last used animation '%s' before recycle as used again",
                              m_anims[m_lastAnim]->m_fileName);
            }
            isLastMarked = true;
            m_isAnimUsed[m_lastAnim] = true;
        }
    }

    // The recycling may have freed the other character's animation again.
    if (g_lastCharacterAnimation[0] != '\0') {
        int unusedCount = 0;
        for (int i = 0; i < m_anims.m_count; ++i) {
            if (isUnused(i)) {
                ++unusedCount;
            }
        }
        if (unusedCount > 1) {
            markLastAnimationUsed();
        }
    }

    if (IsCutSceneDebugEnabled()) {
        rage_debugLog("animations with qualified emote ranges:");
        for (int i = 0; i < m_isInEmotionRange.m_count; ++i) {
            if (m_isInEmotionRange[i]) {
                rage_debugLog("%24s\t%8s\t%8s", m_anims[i]->m_fileName, m_isAnimUsed[i] ? "Used" : "Not Used",
                              m_anims[i]->m_isEnabled ? "Enabled" : "Disabled");
            }
        }
    }

    const auto qualifies = [&](int i) {
        return m_anims[i]->m_isEnabled && !(noRepeat && m_isAnimUsed[i]) && m_isInEmotionRange[i];
    };
    int32_t totalWeight = 0;
    for (int i = 0; i < m_anims.m_count; ++i) {
        if (qualifies(i)) {
            totalWeight += m_anims[i]->m_weight;
        }
    }
    if (totalWeight == 0) {
        if (m_anims.m_count == 0) {
            // The original goes on and divides by zero.
            rage_debugLog(g_str_gdCSCharAnimNames_noAnimData);
            return nullptr;
        }
        std::strncpy(g_lastCharacterAnimation, m_anims[0]->m_fileName, sizeof(g_lastCharacterAnimation));
        return m_anims[0];
    }

    int32_t remaining = NextRandom() % totalWeight;
    for (int i = 0; i < m_anims.m_count; ++i) {
        if (!qualifies(i)) {
            continue;
        }
        remaining -= m_anims[i]->m_weight;
        if (remaining < 0) {
            if (IsCutSceneDebugEnabled()) {
                rage_debugLog("selected animation: %s\n", m_anims[i]->m_fileName);
            }
            if (isLastMarked) {
                m_isAnimUsed[m_lastAnim] = false;
            }
            m_isAnimUsed[i] = true;
            m_lastAnim = i;
            std::strncpy(g_lastCharacterAnimation, m_anims[i]->m_fileName, sizeof(g_lastCharacterAnimation));
            return m_anims[i];
        }
    }
    return nullptr;
}

void ResetLastCharacterAnimation() {
    std::strncpy(g_lastCharacterAnimation, "", sizeof(g_lastCharacterAnimation));
}

// ─────────────────────────────────────────────────────────────────────────────
// Animation files
// ─────────────────────────────────────────────────────────────────────────────

/** xe_64D0 @ 0x823464D0 | size: 0x434 */
bool LoadCutSceneAnimation(const char* fileName) {
    XmlTree* const tree = new XmlTree(MakeXmlTree());
    AddXmlNodeType<gdCSCamAnimNames>(*tree, "gdCSCamAnimNames");                // creates at 0x8240E1A8
    AddXmlNodeType<gdCSCamAnimShotNameSeq>(*tree, "gdCSCamAnimShotNameSeq");    // 0x8240DF20
    AddXmlNodeType<gdCSCamAnimShotName>(*tree, "gdCSCamAnimShotName");          // 0x8240DC18
    AddXmlNodeType<gdCSCharAnimNames>(*tree, "gdCSCharAnimNames");              // 0x8240D188
    AddXmlNodeType<gdCSCharAnimData>(*tree, "gdCSCharAnimData");                // 0x8240C9E8
    AddXmlNodeType<gdCSCharCamShotNameSeq>(*tree, "gdCSCharCamShotNameSeq");    // 0x8240C758
    AddXmlNodeType<gdCSCharCamShotName>(*tree, "gdCSCharCamShotName");          // 0x8240C478

    // The third argument is 1 here and 0 for the other files; what it does is
    // not known. As in the original, the tree is lost when the file is missing.
    if (!xmlTree_Load(tree, fileName, reinterpret_cast<void*>(1), 1)) {
        return false;
    }
    g_cutSceneAnimations.Insert(fileName, tree);
    return true;
}

/** pongCSActionCamAnim_8878 @ 0x82348878 | size: 0xB4 */
XmlTree* FindCutSceneAnimation(const char* fileName) {
    return g_cutSceneAnimations.Find(fileName);
}

/** atSingleton_69F8_fw @ 0x823469F8 | size: 0x12C */
void ForgetCutSceneAnimations() {
    g_cutSceneAnimations.Clear();
}
