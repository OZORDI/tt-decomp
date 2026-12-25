/**
 * gd_clip_data.cpp — the graphs of cameras in tune/camera/clips.xml
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "gd_clip_data.hpp"

#include <cstring>

#include "gd_shot_data.hpp"
#include "rage/data/xml_field_types.hpp"
#include "rage/fiAssetManager.hpp"

extern "C" void rage_DebugLog(const char* format, ...);     // debug text, compiled out

extern void* g_pShotDataMgr;            // @ 0x8271A314  gdShotDataMgr
extern void* g_pLogicalClipDataMgr;     // @ 0x8271A380  gdLogicalClipDataMgr

namespace {

bool IsEmpty(const char* pText) {
    return pText == nullptr || *pText == '\0';
}

template <typename Node>
Node* FindByName(const xmlArray<Node*>& nodes, const char* pName) {
    for (int i = 0; i < nodes.m_count; ++i) {
        if (std::strcmp(pName, nodes[i]->m_pName) == 0) {
            return nodes[i];
        }
    }
    return nullptr;
}

const char* const kUnknownNode = "unknown node type found in clips.xml: %s";

}  // namespace

// ── gdEnvelope ──────────────────────────────────────────────────

/** gdEnvelope::IsType @ 0x8220CA08 | size: 0x48 */
bool gdEnvelope::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, kTypeId);
}

/** gdEnvelope::AddValues @ 0x8220CB08 | size: 0xFC */
void gdEnvelope::AddValues() {
    RegisterSerializedField(this, "Attack", &m_attack, &g_floatFieldType, 0);
    RegisterSerializedField(this, "Decay", &m_decay, &g_floatFieldType, 0);
    RegisterSerializedField(this, "Sustain", &m_sustain, &g_floatFieldType, 0);
    RegisterSerializedField(this, "Release", &m_release, &g_floatFieldType, 0);
    RegisterSerializedField(this, "APS", &m_aps, &g_floatFieldType, 0);
    RegisterSerializedField(this, "Timewarp", &m_timeWarp, &g_floatFieldType, 0);
    RegisterSerializedField(this, "AnimSpeedFactorCompensate", &m_animSpeedFactorCompensate, &g_boolFieldType, 0);
}

/** gdEnvelope::GetTypeName @ 0x8220CA50 | size: 0xC */
const char* gdEnvelope::GetTypeName() const {
    return "gdEnvelope";
}

// ── gdCameraDest ────────────────────────────────────────────────

/** gdCameraDest::~gdCameraDest @ 0x8220BB80 | size: 0x64, deleting destructor @ 0x8220BBE8 */
gdCameraDest::~gdCameraDest() {
    rage_free(m_pAction);
    rage_free(m_pOrCondition);
    rage_free(m_pAndCondition);
    rage_free(m_pCondition);
    rage_free(m_pCameraInstanceName);
}

/** gdCameraDest::PostLoadProperties @ 0x8220BE70 | size: 0x54 */
void gdCameraDest::PostLoadProperties() {
    if (IsEmpty(m_pCameraInstanceName)) {
        rage_DebugLog("gdCameraDest::PostLoadProperties--no name specified");
    }
    rage::xmlNodeStruct::PostLoadProperties();
}

/** gdCameraDest::IsType @ 0x8220BC38 | size: 0x48 */
bool gdCameraDest::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, kTypeId);
}

/** gdCameraDest::AddValues @ 0x8220BD48 | size: 0x124 */
void gdCameraDest::AddValues() {
    RegisterSerializedField(this, "CameraInstanceName", &m_pCameraInstanceName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "Condition", &m_pCondition, &g_stringFieldType, 0);
    RegisterSerializedField(this, "AndCondition", &m_pAndCondition, &g_stringFieldType, 0);
    RegisterSerializedField(this, "OrCondition", &m_pOrCondition, &g_stringFieldType, 0);
    RegisterSerializedField(this, "ConditionTimeBias", &m_conditionTimeBias, &g_floatFieldType, 0);
    RegisterSerializedField(this, "ConditionParamU", &m_conditionParamU, &g_floatFieldType, 0);
    RegisterSerializedField(this, "ConditionParamV", &m_conditionParamV, &g_floatFieldType, 0);
    RegisterSerializedField(this, "Dontcare", &m_dontCare, &g_boolFieldType, 0);
    RegisterSerializedField(this, "Action", &m_pAction, &g_stringFieldType, 0);
}

/** gdCameraDest::GetTypeName @ 0x8220BC80 | size: 0xC */
const char* gdCameraDest::GetTypeName() const {
    return "gdCameraDest";
}

/** gdCameraDest::Bind @ 0x8220BEC8 | size: 0x19C */
void gdCameraDest::Bind() {
    rage::xmlNodeStruct* const pGraph = static_cast<rage::xmlNodeStruct*>(static_cast<rage::xmlNodeStruct*>(m_pParent)->m_pParent);
    if (pGraph->IsType(gdCameraDef::kTypeId)) {
        m_pTarget = FindByName(static_cast<gdCameraDef*>(pGraph)->m_insts, m_pCameraInstanceName);
        if (m_pTarget == nullptr) {
            rage_DebugLog("gdCameraDest - couldn't bind CameraInst %s\n", m_pCameraInstanceName);
        }
    } else {
        rage_DebugLog("bad parent to parent to (sic) gdCameraDest: '%s'", pGraph->GetName());
    }

    if (!IsEmpty(m_pCondition)) {
        return;
    }
    rage::xmlNodeStruct* const pParent = static_cast<rage::xmlNodeStruct*>(m_pParent);
    if (!pParent->IsType(gdCameraInst::kTypeId)) {
        rage_DebugLog("bad parent to gdCameraDest: '%s'", pGraph->GetName());
        return;
    }
    const gdCameraInst* const pSource = static_cast<gdCameraInst*>(pParent);
    if (!pSource->IsOneshot()) {
        rage_DebugLog("no condition for dest CamInst '%s' (of src CamInst '%s'), so src CamDef '%s' must be a Oneshot.",
                      m_pCameraInstanceName, pSource->m_pName, pSource->m_pDefinitionName);
    }
}

// ── gdCameraInst ────────────────────────────────────────────────

/** gdCameraInst::~gdCameraInst @ 0x8220C0B8 | size: 0x7C, deleting destructor @ 0x8220C068 */
gdCameraInst::~gdCameraInst() {
    m_dests.Clear();
    m_pDef = nullptr;
    rage_free(m_pDefinitionName);
    rage_free(m_pName);
}

/** gdCameraInst::PostLoadProperties @ 0x8220C2C0 | size: 0x78 */
void gdCameraInst::PostLoadProperties() {
    if (IsEmpty(m_pName)) {
        rage_DebugLog("gdCameraInst::PostLoadProperties--no instance name specified");
    }
    if (IsEmpty(m_pDefinitionName)) {
        rage_DebugLog("gdCameraInst::PostLoadProperties--no definition name specified");
    }
    rage::xmlNodeStruct::PostLoadProperties();
}

/** gdCameraInst::PostLoadChildren @ 0x8220C338 | size: 0x118 */
void gdCameraInst::PostLoadChildren() {
    int destCount = 0;
    for (xmlNode* pChild = m_pFirstChild; pChild != nullptr; pChild = pChild->m_pNextSibling) {
        if (pChild->IsType(gdCameraDest::kTypeId)) {
            ++destCount;
        } else {
            rage_DebugLog(kUnknownNode, pChild->GetName());
        }
    }
    m_dests.Allocate(destCount);
    for (xmlNode* pChild = m_pFirstChild; pChild != nullptr; pChild = pChild->m_pNextSibling) {
        if (pChild->IsType(gdCameraDest::kTypeId)) {
            m_dests.Append(static_cast<gdCameraDest*>(pChild));
        }
    }
}

/** gdCameraInst::IsType @ 0x8220C138 | size: 0x48 */
bool gdCameraInst::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, kTypeId);
}

/** gdCameraInst::AddValues @ 0x8220C230 | size: 0x8C */
void gdCameraInst::AddValues() {
    RegisterSerializedField(this, "Name", &m_pName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "DefinitionName", &m_pDefinitionName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "ShotDef", &m_shotDef, &g_boolFieldType, 0);
}

/** gdCameraInst::GetTypeName @ 0x8220C180 | size: 0xC */
const char* gdCameraInst::GetTypeName() const {
    return "gdCameraInst";
}

/** gdCameraInst::IsOneshot @ 0x8220C450 | size: 0xB8 */
bool gdCameraInst::IsOneshot() const {
    if (!m_shotDef) {
        return m_pDef->m_isOneshot;
    }
    const rage::xmlNodeStruct* const pParent = static_cast<const rage::xmlNodeStruct*>(m_pParent);
    if (!pParent->IsType(gdCameraDef::kTypeId)) {
        rage_DebugLog("bad parent to gdCameraDest: '%s'", pParent->GetName());
        return false;
    }
    return static_cast<const gdCameraDef*>(pParent)->m_isOneshot;
}

// ── gdCameraDef ─────────────────────────────────────────────────

/** gdCameraDef::~gdCameraDef @ 0x8220C558 | size: 0x78, deleting destructor @ 0x8220C508 */
gdCameraDef::~gdCameraDef() {
    m_insts.Clear();
    rage_free(m_pEntryCondition);
    rage_free(m_pName);
}

/** gdCameraDef::PostLoadProperties @ 0x8220C7A8 | size: 0x90 */
void gdCameraDef::PostLoadProperties() {
    if (IsEmpty(m_pName)) {
        rage_DebugLog("gdCameraDef::PostLoadProperties--no name specified");
    }
    if (m_pickOneOf > kMaxPickOneOf) {
        rage_DebugLog("gdCameraDef::PostLoadProperties--'PickOneOf' must be less than or equal to %i\n", kMaxPickOneOf);
    }
    if (m_playerSide < -1 || m_playerSide > 1) {
        rage_DebugLog("gdCameraDef::PostLoadProperties--'PlayerSide' attribute=%i is out of range\n", m_playerSide);
    }
    rage::xmlNodeStruct::PostLoadProperties();
}

/** gdCameraDef::PostLoadChildren @ 0x8220C838 | size: 0x1D0 */
void gdCameraDef::PostLoadChildren() {
    int instCount = 0;
    for (xmlNode* pChild = m_pFirstChild; pChild != nullptr; pChild = pChild->m_pNextSibling) {
        if (pChild->IsType(gdEnvelope::kTypeId)) {
            m_pEnvelope = static_cast<gdEnvelope*>(pChild);
        } else if (pChild->IsType(gdCameraInst::kTypeId)) {
            ++instCount;
        } else {
            rage_DebugLog(kUnknownNode, pChild->GetName());
        }
    }
    m_insts.Allocate(instCount);

    int index = 0;
    for (xmlNode* pChild = m_pFirstChild; pChild != nullptr; pChild = pChild->m_pNextSibling) {
        if (!pChild->IsType(gdCameraInst::kTypeId)) {
            continue;
        }
        gdCameraInst* const pInst = static_cast<gdCameraInst*>(pChild);
        pInst->m_index = index++;
        m_insts.Append(pInst);
        if (std::strcmp(pInst->m_pDefinitionName, m_pName) == 0) {
            rage_DebugLog("camera recursion is illegal: CameraInst '%s' is parented to self", m_pName);
        }
    }
    if (m_pickOneOf > 0 && m_insts.m_count < m_pickOneOf + 1) {
        rage_DebugLog("CameraDef '%s' with 'PickOneOf=%i' has %i child CameraInsts--not enough!\n", m_pName,
                      m_pickOneOf, m_insts.m_count);
    }
}

/** gdCameraDef::IsType @ 0x8220C5D0 | size: 0x48 */
bool gdCameraDef::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, kTypeId);
}

/** gdCameraDef::AddValues @ 0x8220C6D8 | size: 0xD0 */
void gdCameraDef::AddValues() {
    RegisterSerializedField(this, "Name", &m_pName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "Oneshot", &m_isOneshot, &g_boolFieldType, 0);
    RegisterSerializedField(this, "PickOneOf", &m_pickOneOf, &g_intFieldType, 0);
    RegisterSerializedField(this, "PlayerSide", &m_playerSide, &g_intFieldType, 0);
    RegisterSerializedField(this, "EntryCondition", &m_pEntryCondition, &g_stringFieldType, 0);
    RegisterSerializedField(this, "UnlockablePlayType", &m_unlockablePlayType, &g_intFieldType, 0);
}

/** gdCameraDef::GetTypeName @ 0x8220C618 | size: 0xC */
const char* gdCameraDef::GetTypeName() const {
    return "gdCameraDef";
}

// ── gdLogicalClipDataMgr ────────────────────────────────────────

/** gdLogicalClipDataMgr::~gdLogicalClipDataMgr @ 0x8220CC58 | size: 0x74, deleting destructor @ 0x8220CC08 */
gdLogicalClipDataMgr::~gdLogicalClipDataMgr() {
    m_defs.Clear();
}

/**
 * gdLogicalClipDataMgr::AddNodeTypes @ 0x8220CCD0 | size: 0x11C
 *
 * The functions that create the nodes are 0x8220CA60, 0x8220C628, 0x8220C190 and 0x8220BC90, in this order.
 */
void gdLogicalClipDataMgr::AddNodeTypes() {
    m_tree.AddNodeType<gdEnvelope>("gdEnvelope");      // creator @ 0x8220CA60
    m_tree.AddNodeType<gdCameraDef>("gdCameraDef");    // creator @ 0x8220C628
    m_tree.AddNodeType<gdCameraInst>("gdCameraInst");  // creator @ 0x8220C190
    m_tree.AddNodeType<gdCameraDest>("gdCameraDest");  // creator @ 0x8220BC90
}

/** gdLogicalClipDataMgr::FindDef @ 0x8220D0E0 | size: 0x74 */
gdCameraDef* gdLogicalClipDataMgr::FindDef(const char* pName) const {
    return FindByName(m_defs, pName);
}

/** gdLogicalClipDataMgr::Load @ 0x8220CDF0 | size: 0x2EC */
void gdLogicalClipDataMgr::Load() {
    rage_DebugLog("loading logical clip data...");
    fiAssetManager_PushFolder(&g_assetManager, "$/tune/camera");
    m_tree.Load("clips.xml", 0, 1);
    --g_assetManager.m_folderDepth;

    int defCount = 0;
    for (xmlNode* pNode = m_tree.m_pRoot->m_pFirstChild; pNode != nullptr; pNode = pNode->m_pNextSibling) {
        if (pNode->IsType(gdCameraDef::kTypeId)) {
            ++defCount;
        } else if (!pNode->IsType(gdShotData::kTypeId)) {
            rage_DebugLog("unknown node type found in shots.xml: %s", pNode->GetName());
        }
    }

    delete[] m_defs.m_pData;
    m_defs.m_count = 0;
    m_defs.Allocate(defCount);
    int index = 0;
    for (xmlNode* pNode = m_tree.m_pRoot->m_pFirstChild; pNode != nullptr; pNode = pNode->m_pNextSibling) {
        if (pNode->IsType(gdCameraDef::kTypeId)) {
            gdCameraDef* const pDef = static_cast<gdCameraDef*>(pNode);
            pDef->m_index = index++;
            m_defs.Append(pDef);
        }
    }

    const gdShotDataMgr* const pShots = static_cast<const gdShotDataMgr*>(g_pShotDataMgr);
    for (int i = 0; i < m_defs.m_count; ++i) {
        gdCameraDef* const pDef = m_defs[i];
        for (int j = 0; j < pDef->m_insts.m_count; ++j) {
            gdCameraInst* const pInst = pDef->m_insts[j];
            if (pInst->m_shotDef) {
                const int32_t shot = pShots->FindShot(pInst->m_pDefinitionName);
                pInst->m_pShot = shot != -1 ? pShots->m_shots[shot] : nullptr;
                if (pInst->m_pShot == nullptr) {
                    rage_DebugLog("gdCameraInst - could not bind to ShotDef %s\n", pInst->m_pDefinitionName);
                }
            } else {
                pInst->m_pDef = static_cast<gdLogicalClipDataMgr*>(g_pLogicalClipDataMgr)->FindDef(pInst->m_pDefinitionName);
                if (pInst->m_pDef == nullptr) {
                    rage_DebugLog("gdCameraInst - could not bind to CameraDef %s\n", pInst->m_pDefinitionName);
                }
            }
            for (int k = 0; k < pInst->m_dests.m_count; ++k) {
                pInst->m_dests[k]->Bind();
            }
        }
    }
    rage_DebugLog("logical clip data load done.");
}
