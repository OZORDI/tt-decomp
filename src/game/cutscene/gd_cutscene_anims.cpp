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

#include "game/data/gd_char_data.hpp"
#include "game/data/gd_cr_data.hpp"
#include "game/data/gd_game_data.hpp"
#include "game/player/plyr_intensity_mgr.hpp"
#include "cutscene_internal.hpp"
#include "rage/at_map.hpp"
#include "rage/data/xml_field_types.hpp"
#include "rage/math/random.hpp"

extern void* g_pIntensityMgr;           // @ 0x8271A308
extern void* plrPlayerMgr_GetCharData(void* slots, uint32_t playerIndex);  // @ 0x821C9C00  character of a player

int32_t g_cutSceneShotSetIndex = -1;    // @ 0x825C46C4
float g_emotionRangeTolerance = 0.0f;   // @ 0x82715FAC  widens every emotion range; nothing that sets it was found

namespace {

/** A command line option: its name, then its value or null. */
struct CommandLineOption {
    const char* m_pName;
    const char* m_pValue;
    uint32_t    m_reserved[3];
};

// @ 0x825D1C44. Nothing that sets the value has been found.
const CommandLineOption g_noCutSceneDebugOption = {"nocsdebug", nullptr, {}};

// @ 0x82602020  file name of the last animation chosen for a character. A scene
// with two characters uses it to give the second one a different animation.
char g_lastCharacterAnimation[64];

// @ 0x8262F660  animation files by name. The original has its own copy of Insert (0x82346B28), Rehash (0x82346D00)
// and AllocateBuckets for this map.
// AllocateBuckets @ 0x82346C60 | size: 0xA0
rage::atMap<const char*, XmlTree*> g_cutSceneAnimations;

bool IsEmpty(const char* text) {
    return text == nullptr || *text == '\0';
}

bool IsCutSceneDebugEnabled() {
    return g_noCutSceneDebugOption.m_pValue == nullptr;
}

/** Calls `use` for the children that are of type Node. Expanded inline in the original. */
template <typename Node, typename Use>
void ForEachChild(xmlNode* parent, Use use) {
    for (xmlNode* child = parent->m_pFirstChild; child != nullptr; child = child->m_pNextSibling) {
        if (child->IsType(Node::kTypeId)) {
            use(static_cast<Node*>(child));
        }
    }
}

template <typename Node>
uint32_t CountChildren(xmlNode* parent) {
    uint32_t count = 0;
    ForEachChild<Node>(parent, [&count](Node*) { ++count; });
    return count;
}

/** Stores the shots of a sequence. */
template <typename Shot>
void CollectShots(xmlNode* parent, xmlArray<Shot*>& shots) {
    if (const uint32_t count = CountChildren<Shot>(parent)) {
        shots.Allocate(count);
        ForEachChild<Shot>(parent, [&shots](Shot* shot) { shots.Append(shot); });
    }
}

/**
 * Picks an enabled shot at random, by weight. If noRepeat is set, only shots
 * that have not been used yet qualify. The body of 0x8240CF30 and 0x8240E3D8.
 *
 * `recycleMessage` is reported when all of them have been used, unless it is null.
 * A total weight of 0 is a division by zero, as in the original.
 */
template <typename Shot>
Shot* PickRandomShot(xmlArray<Shot*>& shots, xmlArray<bool>& isUsed, bool noRepeat, const char* recycleMessage) {
    bool areAllUsed = true;
    for (int i = 0; i < isUsed.m_count && areAllUsed; ++i) {
        areAllUsed = isUsed[i] || !shots[i]->m_enable;
    }
    if (areAllUsed) {
        if (recycleMessage != nullptr) {
            rage_DebugLog(recycleMessage);
        }
        for (int i = 0; i < isUsed.m_count; ++i) {
            isUsed[i] = false;
        }
    }

    const auto qualifies = [&](int i) { return shots[i]->m_enable && !(noRepeat && isUsed[i]); };

    int32_t totalWeight = 0;
    for (int i = 0; i < shots.m_count; ++i) {
        if (qualifies(i)) {
            totalWeight += shots[i]->m_weight;
        }
    }

    int32_t remaining = g_random.GetInt() % totalWeight;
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
    rage::xmlNodeStruct::PostLoadProperties();
    if (m_weight < 0) {
        rage_DebugLog("gdCSCharCamShotName::PostLoadProperties() - cannot have negative weight");
    }
    if (IsEmpty(m_shotNamePosZ)) {
        rage_DebugLog("gdCSCharCamShotName::PostLoadProperties() - missing property 'ShotNamePosZ'");
    }
    if (IsEmpty(m_shotNameNegZ)) {
        rage_DebugLog("gdCSCharCamShotName::PostLoadProperties() - missing property 'ShotNameNegZ'");
    }

    static const char kShotNotFound[] =
        "gdCSCharCamShotName::PostLoadProperties() - shot name '%s' does not exist in set '%s'";
    const gdShotSet* const set = GetCutSceneShotSet();
    m_shotPosZ = set->FindPosition(m_shotNamePosZ);
    if (m_shotPosZ == -1) {
        rage_DebugLog(kShotNotFound, m_shotNamePosZ, "CutScene");
    }
    m_shotNegZ = set->FindPosition(m_shotNameNegZ);
    if (m_shotNegZ == -1) {
        rage_DebugLog(kShotNotFound, m_shotNameNegZ, "CutScene");
    }
}

/** gdCSCharCamShotName::IsType @ 0x8240C420 | size: 0x48 */
bool gdCSCharCamShotName::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, kTypeId);
}

/** gdCSCharCamShotName::AddValues @ 0x8240C510 | size: 0xAC */
void gdCSCharCamShotName::AddValues() {
    RegisterSerializedField(this, "Weight", &m_weight, &g_intFieldType, 0);
    RegisterSerializedField(this, "Enable", &m_enable, &g_boolFieldType, 0);
    RegisterSerializedField(this, "ShotNamePosZ", &m_shotNamePosZ, &g_stringFieldType, 0);
    RegisterSerializedField(this, "ShotNameNegZ", &m_shotNameNegZ, &g_stringFieldType, 0);
}

/** gdCSCharCamShotName::GetTypeName @ 0x8240C468 | size: 0xC */
const char* gdCSCharCamShotName::GetTypeName() const {
    return "gdCSCharCamShotName";
}

/** gdCSCharCamShotNameSeq::PostLoadProperties @ 0x8240C878 | size: 0x44. The names of a sequence itself are not used. */
void gdCSCharCamShotNameSeq::PostLoadProperties() {
    rage::xmlNodeStruct::PostLoadProperties();
    if (m_weight < 0) {
        rage_DebugLog("gdCSCharCamShotNameSeq::PostLoadProperties() - cannot have negative weight");
    }
}

/** gdCSCharCamShotNameSeq::PostLoadChildren @ 0x8240C8C0 | size: 0xCC */
void gdCSCharCamShotNameSeq::PostLoadChildren() {
    CollectShots(this, m_shots);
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
    rage::xmlNodeStruct::PostLoadProperties();
    if (m_weight < 0) {
        rage_DebugLog("gdCSCamAnimShotName::PostLoadProperties() - cannot have negative weight");
    }
    if (IsEmpty(m_shotName)) {
        rage_DebugLog("gdCSCamAnimShotName::PostLoadProperties() - missing property 'ShotName'");
    }
    if (m_timeOffset < 0.0f) {
        rage_DebugLog("gdCSCamAnimShotName::PostLoadProperties() - 'TimeOffset' cannot be negative");
    }
    m_shot = GetCutSceneShotSet()->FindPosition(m_shotName);
    if (m_shot == -1) {
        rage_DebugLog("gdCSCamAnimShotName::PostLoadProperties() - shot name '%s' does not exist in set '%s'",
                      m_shotName, "CutScene");
    }
}

/** gdCSCamAnimShotName::IsType @ 0x8240DBC0 | size: 0x48 */
bool gdCSCamAnimShotName::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, kTypeId);
}

/** gdCSCamAnimShotName::AddValues @ 0x8240DD18 | size: 0xA4 */
void gdCSCamAnimShotName::AddValues() {
    RegisterSerializedField(this, "Weight", &m_weight, &g_intFieldType, 0);
    RegisterSerializedField(this, "Enable", &m_enable, &g_boolFieldType, 0);
    RegisterSerializedField(this, "ShotName", &m_shotName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "TimeOffset", &m_timeOffset, &g_floatFieldType, 0);
}

/** gdCSCamAnimShotName::GetTypeName @ 0x8240DC08 | size: 0xC */
const char* gdCSCamAnimShotName::GetTypeName() const {
    return "gdCSCamAnimShotName";
}

/** gdCSCamAnimShotNameSeq::PostLoadProperties @ 0x8240E038 | size: 0x44. The name of a sequence itself is not used. */
void gdCSCamAnimShotNameSeq::PostLoadProperties() {
    rage::xmlNodeStruct::PostLoadProperties();
    if (m_weight < 0) {
        rage_DebugLog("gdCSCamAnimShotNameSeq::PostLoadProperties() - cannot have negative weight");
    }
}

/** gdCSCamAnimShotNameSeq::PostLoadChildren @ 0x8240E080 | size: 0xCC */
void gdCSCamAnimShotNameSeq::PostLoadChildren() {
    CollectShots(this, m_shots);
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
    const uint32_t count = CountChildren<gdCSCamAnimShotName>(this);
    m_shots.Allocate(count);
    m_isShotUsed.Allocate(count);
    ForEachChild<gdCSCamAnimShotName>(this, [this](gdCSCamAnimShotName* shot) {
        m_shots.Append(shot);
        m_isShotUsed.Append(false);
    });
}

/** gdCSCamAnimNames::IsType @ 0x8240E150 | size: 0x48 */
bool gdCSCamAnimNames::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, kTypeId);
}

/** gdCSCamAnimNames::GetTypeName @ 0x8240E198 | size: 0xC */
const char* gdCSCamAnimNames::GetTypeName() const {
    return "gdCSCamAnimNames";
}

/** gdCSCamAnimNames::FindRandShot @ 0x8240E3D8 | size: 0x21C */
gdCSCamAnimShotName* gdCSCamAnimNames::FindRandShot(bool noRepeat) {
    return PickRandomShot(m_shots, m_isShotUsed, noRepeat, "all available cameras used once, NEED TO RECYCLE!!!");
}

// ─────────────────────────────────────────────────────────────────────────────
// gdCSCharAnimData
// ─────────────────────────────────────────────────────────────────────────────

/** gdCSCharAnimData::~gdCSCharAnimData @ 0x8240CAE0, body 0x8240CB30 | size: 0xA0 */
gdCSCharAnimData::~gdCSCharAnimData() {
    m_shots.Clear();
    m_isShotUsed.Clear();
    rage_free(m_fileName);
}

/** gdCSCharAnimData::PostLoadProperties @ 0x8240CD00 | size: 0xE8 */
void gdCSCharAnimData::PostLoadProperties() {
    rage::xmlNodeStruct::PostLoadProperties();
    if (IsEmpty(m_fileName)) {
        rage_DebugLog("gdCSCharAnimData::PostLoadProperties() - missing property 'FileName'");
    }
    if (m_timeOffset < 0.0f) {
        rage_DebugLog("gdCSCharAnimData::PostLoadProperties() - 'TimeOffset' cannot be negative");
    }
    if (m_weight < 0) {
        rage_DebugLog("gdCSCharAnimData::PostLoadProperties() - cannot have negative weight");
    }
    if (m_emoteMin < -1.0f || m_emoteMax > 1.0f || m_emoteMin > m_emoteMax) {
        rage_DebugLog("gdCSCharAnimData::PostLoadProperties() - invalid emote range");
    }
}

/** gdCSCharAnimData::PostLoadChildren @ 0x8240CDE8 | size: 0x148 */
void gdCSCharAnimData::PostLoadChildren() {
    uint32_t count = 0;
    for (const xmlNode* child = m_pFirstChild; child != nullptr; child = child->m_pNextSibling) {
        if (child->IsType(gdCSCharCamShotName::kTypeId)) {
            ++count;
        } else {
            const char* const childName = child->GetName();
            rage_DebugLog("unknown node type found in %s node: %s", GetName(), childName);
        }
    }
    m_shots.Allocate(count);
    m_isShotUsed.Allocate(count);
    ForEachChild<gdCSCharCamShotName>(this, [this](gdCSCharCamShotName* shot) {
        m_shots.Append(shot);
        m_isShotUsed.Append(false);
    });
}

/** gdCSCharAnimData::IsType @ 0x8240C990 | size: 0x48 */
bool gdCSCharAnimData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, kTypeId);
}


/** gdCSCharAnimData::AddValues @ 0x8240CBD0 | size: 0x130 */
void gdCSCharAnimData::AddValues() {
    RegisterSerializedField(this, "FileName", &m_fileName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "Enable", &m_enable, &g_boolFieldType, 0);
    RegisterSerializedField(this, "Position", m_position, &g_vectorFieldType, 0);
    RegisterSerializedField(this, "Orientation", m_orientation, &g_vectorFieldType, 0);
    RegisterSerializedField(this, "TimeOffset", &m_timeOffset, &g_floatFieldType, 0);
    RegisterSerializedField(this, "Weight", &m_weight, &g_intFieldType, 0);
    RegisterSerializedField(this, "EmoteMin", &m_emoteMin, &g_floatFieldType, 0);
    RegisterSerializedField(this, "EmoteMax", &m_emoteMax, &g_floatFieldType, 0);
    RegisterSerializedField(this, "IgnoreEmotion", &m_ignoreEmotion, &g_boolFieldType, 0);
}

/** gdCSCharAnimData::GetTypeName @ 0x8240C9D8 | size: 0xC */
const char* gdCSCharAnimData::GetTypeName() const {
    return "gdCSCharAnimData";
}

/** gdCSCharAnimData::FindRandShot @ 0x8240CF30 | size: 0x1FC */
gdCSCharCamShotName* gdCSCharAnimData::FindRandShot(bool noRepeat) {
    return PickRandomShot(m_shots, m_isShotUsed, noRepeat, nullptr);
}

// ─────────────────────────────────────────────────────────────────────────────
// gdCSCharAnimNames
// ─────────────────────────────────────────────────────────────────────────────

/** gdCSCharAnimNames::PostLoadChildren @ 0x8240D340 | size: 0x168 */
void gdCSCharAnimNames::PostLoadChildren() {
    const uint32_t count = CountChildren<gdCSCharAnimData>(this);
    m_anims.Allocate(count);
    m_isInEmotionRange.Allocate(count);
    m_isAnimUsed.Allocate(count);
    ForEachChild<gdCSCharAnimData>(this, [this](gdCSCharAnimData* anim) {
        m_anims.Append(anim);
        m_isInEmotionRange.Append(true);
        m_isAnimUsed.Append(false);
    });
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
    const float emotion = static_cast<const plyrIntensityMgr*>(g_pIntensityMgr)->m_emotion[playerId];
    if (IsCutSceneDebugEnabled()) {
        const gdCharData* const character =
            static_cast<const gdCharData*>(plrPlayerMgr_GetCharData(g_pGameData, playerId));
        rage_DebugLog("\nchoose a CS char anim for player[%d] (%s) with intensity %f", playerId,
                      character->m_pCreature->m_modelNames[0][0], static_cast<double>(emotion));
    }

    for (int i = 0; i < m_isInEmotionRange.m_count; ++i) {
        const gdCSCharAnimData* const anim = m_anims[i];
        m_isInEmotionRange[i] = anim->m_ignoreEmotion ||
                                (emotion >= anim->m_emoteMin - g_emotionRangeTolerance &&
                                 emotion <= anim->m_emoteMax + g_emotionRangeTolerance);
    }

    // Do not give this character the animation the other one has just got.
    const auto markLastAnimationUsed = [this](bool isReported) {
        for (int i = 0; i < m_anims.m_count; ++i) {
            if (strcasecmp(g_lastCharacterAnimation, m_anims[i]->m_fileName) == 0) {
                if (isReported) {
                    rage_DebugLog("other character selected '%s', remove it from possible choices",
                                  g_lastCharacterAnimation);
                }
                m_isAnimUsed[i] = true;
            }
        }
    };
    const auto isUnused = [this](int i) {
        return m_anims[i]->m_enable && m_isInEmotionRange[i] && !m_isAnimUsed[i];
    };
    if (g_lastCharacterAnimation[0] != '\0') {
        markLastAnimationUsed(IsCutSceneDebugEnabled());
    }

    bool areAllUsed = true;
    for (int i = 0; i < m_isAnimUsed.m_count && areAllUsed; ++i) {
        areAllUsed = !isUnused(i);
    }

    // Set while the last animation counts as used only for this choice.
    bool isLastMarked = false;
    if (areAllUsed) {
        if (IsCutSceneDebugEnabled()) {
            rage_DebugLog("all qualified animations used once, NEED TO RECYCLE!!!");
        }
        int recycledCount = 0;
        for (int i = 0; i < m_isAnimUsed.m_count; ++i) {
            if (m_isInEmotionRange[i]) {
                m_isAnimUsed[i] = false;
                if (m_anims[i]->m_enable) {
                    ++recycledCount;
                }
            }
        }
        if (noRepeat && m_lastAnim >= 0 && m_isInEmotionRange[m_lastAnim] && recycledCount > 1) {
            if (IsCutSceneDebugEnabled()) {
                rage_DebugLog("temporarily mark the last used animation '%s' before recycle as used again",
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
            markLastAnimationUsed(false);
        }
    }

    if (IsCutSceneDebugEnabled()) {
        rage_DebugLog("animations with qualified emote ranges:");
        for (int i = 0; i < m_isInEmotionRange.m_count; ++i) {
            if (m_isInEmotionRange[i]) {
                rage_DebugLog("%24s\t%8s\t%8s", m_anims[i]->m_fileName, m_isAnimUsed[i] ? "Used" : "Not Used",
                              m_anims[i]->m_enable ? "Enabled" : "Disabled");
            }
        }
    }

    const auto qualifies = [&](int i) {
        return m_anims[i]->m_enable && !(noRepeat && m_isAnimUsed[i]) && m_isInEmotionRange[i];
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
            rage_DebugLog("gdCSCharAnimNames::FindRandAnimData() - no animation data at all");
            return nullptr;
        }
        std::strncpy(g_lastCharacterAnimation, m_anims[0]->m_fileName, sizeof(g_lastCharacterAnimation));
        return m_anims[0];
    }

    int32_t remaining = g_random.GetInt() % totalWeight;
    for (int i = 0; i < m_anims.m_count; ++i) {
        if (!qualifies(i)) {
            continue;
        }
        remaining -= m_anims[i]->m_weight;
        if (remaining < 0) {
            if (IsCutSceneDebugEnabled()) {
                rage_DebugLog("selected animation: %s\n", m_anims[i]->m_fileName);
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

/** LoadCutSceneAnimation @ 0x823464D0 | size: 0x434 */
bool LoadCutSceneAnimation(const char* fileName) {
    XmlTree* const tree = new XmlTree;
    const gdCSCamAnimNames camAnimNames;
    tree->AddNodeType(camAnimNames);  // creates at 0x8240E1A8
    const gdCSCamAnimShotNameSeq camAnimShotNameSeq;
    tree->AddNodeType(camAnimShotNameSeq);  // 0x8240DF20
    const gdCSCamAnimShotName camAnimShotName;
    tree->AddNodeType(camAnimShotName);  // 0x8240DC18
    const gdCSCharAnimNames charAnimNames;
    tree->AddNodeType(charAnimNames);  // 0x8240D188
    const gdCSCharAnimData charAnimData;
    tree->AddNodeType(charAnimData);  // 0x8240C9E8
    const gdCSCharCamShotNameSeq charCamShotNameSeq;
    tree->AddNodeType(charCamShotNameSeq);  // 0x8240C758
    const gdCSCharCamShotName charCamShotName;
    tree->AddNodeType(charCamShotName);  // 0x8240C478

    // As in the original, the tree is lost when the file is missing.
    if (!tree->Load(fileName, 1, 1)) {
        return false;
    }
    g_cutSceneAnimations.Insert(fileName, tree);
    return true;
}

/** FindCutSceneAnimation @ 0x82348878 | size: 0xB4 */
XmlTree* const* FindCutSceneAnimation(const char* fileName) {
    return g_cutSceneAnimations.Find(fileName);
}

/** Expanded inline in the original; the caller there calls AllocateBuckets of the map. */
void CreateCutSceneAnimations(int bucketCount) {
    if (g_cutSceneAnimations.GetBucketCount() == 0) {
        g_cutSceneAnimations.AllocateBuckets(static_cast<uint16_t>(bucketCount));
    }
}

void DeleteCutSceneAnimations() {
    for (decltype(g_cutSceneAnimations)::Iterator i(g_cutSceneAnimations); !i.IsAtEnd(); i.Next()) {
        delete i->m_value;
    }
    ForgetCutSceneAnimations();
}

/** ForgetCutSceneAnimations @ 0x823469F8 | size: 0x12C */
void ForgetCutSceneAnimations() {
    g_cutSceneAnimations.Clear();
}
