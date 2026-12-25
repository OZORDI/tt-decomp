/**
 * gd_shot_data.cpp — cameras, views and shots, and the manager that reads them
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "gd_shot_data.hpp"

#include <cstring>

#include "game/camera/pong_camera.hpp"
#include "xml_enum_types.hpp"
#include "rage/fiAssetManager.hpp"

extern "C" void rage_DebugLog(const char* format, ...);     // debug text, compiled out
extern void* crAnimation_Construct(const char* name, int openFlag, int unused);   // @ 0x82248F98

extern void* g_pActiveCamera;   // @ 0x8271A32C  ActiveCamera

namespace {

bool IsEmpty(const char* pText) {
    return pText == nullptr || *pText == '\0';
}

template <typename Node, typename Name>
int32_t FindByName(const xmlArray<Node*>& entries, Name Node::*name, const char* pName) {
    for (int32_t i = 0; i < entries.m_count; ++i) {
        if (std::strcmp(pName, entries[i]->*name) == 0) {
            return i;
        }
    }
    return -1;
}

/** Puts a value that is out of range back to 0. */
void CheckRange(int32_t& value, int32_t count, const char* pMessage) {
    if (value < 0 || value >= count) {
        rage_DebugLog(pMessage, value);
        value = 0;
    }
}

}  // namespace

// ── gdCamData ───────────────────────────────────────────────────

/** gdCamData::~gdCamData @ 0x82217858 | size: 0x78 */
gdCamData::~gdCamData() {
    rage_free(m_pTuningFileName);
    rage_free(m_pAnimName);
    rage_free(m_pCamName);
}

/** gdCamData::PostLoadProperties @ 0x82217BA0 | size: 0x1BC */
void gdCamData::PostLoadProperties() {
    if (IsEmpty(m_pCamName)) {
        rage_DebugLog("no name specified for cam");
    }
    CheckRange(m_camType, CAM_TYPE_COUNT, "gdCamData: invalid camera type found (defaulting to swing cam): %d");
    CheckRange(m_animType, kAnimTypeCount, "gdCamData: invalid anim type: %i (defaulting to ANIM_STRAIGHT)");
    CheckRange(m_trackingType, kTrackingTypeCount, "gdCamData: invalid tracking type: %i (defaulting to TRACK_NONE)");
    CheckRange(m_dofTrackingType, DOF_TRACK_PLAYER_A + 1,
               "gdCamData: invalid  DOF tracking type: %i (defaulting to DOF_TRACK_NONE)");
    CheckRange(m_unlockablePlayType, UL_PLAY_STANDARD_LEVEL + 1,
               "gdCamData: invalid  Unlockable play type: %i (defaulting to UL_PLAY_ALWAYS)");

    if (m_camType >= CAM_ANIMATED && m_camType <= CAM_REPLAY) {
        fiAssetManager_PushFolder(&g_assetManager, "$/camera");
        m_pAnimation = static_cast<crAnimation*>(crAnimation_Construct(m_pAnimName, 0, 0));
        --g_assetManager.m_folderDepth;
        if (m_pAnimation == nullptr) {
            rage_DebugLog("missing anim '%s' for CAM_ANIMATED*", m_pAnimName);
        }
    }
    rage::xmlNodeStruct::PostLoadProperties();
}

/** gdCamData::IsType @ 0x822178D0 | size: 0x48 */
bool gdCamData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, kTypeId);
}

/** gdCamData::AddValues @ 0x822179F8 | size: 0x1A4 */
void gdCamData::AddValues() {
    RegisterSerializedField(this, "CamName", &m_pCamName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "AnimName", &m_pAnimName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "AnimType", &m_animType, &g_intFieldType, 0);
    RegisterSerializedField(this, "TrackingType", &m_trackingType, &g_intFieldType, 0);
    RegisterSerializedField(this, "DOFTrackingType", &m_dofTrackingType, &g_intFieldType, 0);
    RegisterSerializedField(this, "DOFFocalPlaneDist", &m_dofFocalPlaneDist, &g_floatFieldType, 0);
    RegisterSerializedField(this, "DOFFalloffRange", &m_dofFalloffRange, &g_floatFieldType, 0);
    RegisterSerializedField(this, "DOFBlurMax", &m_dofBlurMax, &g_floatFieldType, 0);
    RegisterSerializedField(this, "UnlockablePlayType", &m_unlockablePlayType, &g_intFieldType, 0);
    RegisterSerializedField(this, "SideNegZ", &m_sideNegZ, &g_boolFieldType, 0);
    RegisterSerializedField(this, "CamType", &m_camType, &g_camTypeFieldType, 0);
    RegisterSerializedField(this, "SubCamType", &m_subCamType, &g_subCamTypeFieldType, 0);
    RegisterSerializedField(this, "TuningFileName", &m_pTuningFileName, &g_stringFieldType, 0);
}

/** gdCamData::GetTypeName @ 0x82217918 | size: 0xC */
const char* gdCamData::GetTypeName() const {
    return "gdCamData";
}

// ── gdViewData ──────────────────────────────────────────────────

/** gdViewData::~gdViewData @ 0x82217D60 | size: 0x68 */
gdViewData::~gdViewData() {
    rage_free(m_pViewName);
}

/** gdViewData::PostLoadProperties @ 0x82217F68 | size: 0x54 */
void gdViewData::PostLoadProperties() {
    if (IsEmpty(m_pViewName)) {
        rage_DebugLog("no name specified for view");
    }
    rage::xmlNodeStruct::PostLoadProperties();
}

/** gdViewData::IsType @ 0x82217DC8 | size: 0x48 */
bool gdViewData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, kTypeId);
}

/** gdViewData::AddValues @ 0x82217EB8 | size: 0xAC */
void gdViewData::AddValues() {
    RegisterSerializedField(this, "ViewName", &m_pViewName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "OnSidePosZ", &m_onSidePosZ, &g_boolFieldType, 0);
    RegisterSerializedField(this, "NearAlpha", &m_nearAlpha, &g_floatFieldType, 0);
    RegisterSerializedField(this, "FarAlpha", &m_farAlpha, &g_floatFieldType, 0);
}

/** gdViewData::GetTypeName @ 0x82217E10 | size: 0xC */
const char* gdViewData::GetTypeName() const {
    return "gdViewData";
}

// ── gdShotData ──────────────────────────────────────────────────

/** gdShotData::~gdShotData @ 0x821DCAC8 | size: 0x78 */
gdShotData::~gdShotData() {
    rage_free(m_pViewName);
    rage_free(m_pCamName);
    rage_free(m_pName);
}

/** gdShotData::PostLoadProperties @ 0x821DCCB0 | size: 0x70 */
void gdShotData::PostLoadProperties() {
    if (IsEmpty(m_pCamName) || IsEmpty(m_pViewName)) {
        rage_DebugLog("empty name specified for either cam or view in shot %s", m_pName);
    }
    rage::xmlNodeStruct::PostLoadProperties();
}

/** gdShotData::IsType @ 0x821DCB40 | size: 0x48 */
bool gdShotData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, kTypeId);
}

/** gdShotData::AddValues @ 0x821DCC28 | size: 0x88 */
void gdShotData::AddValues() {
    RegisterSerializedField(this, "Name", &m_pName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "CamName", &m_pCamName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "ViewName", &m_pViewName, &g_stringFieldType, 0);
}

/** gdShotData::GetTypeName @ 0x821DCB88 | size: 0xC */
const char* gdShotData::GetTypeName() const {
    return "gdShotData";
}

// ── gdShotDataMgr ───────────────────────────────────────────────

/** gdShotDataMgr::~gdShotDataMgr @ 0x821DD958 | size: 0x98, deleting destructor @ 0x821DD908 */
gdShotDataMgr::~gdShotDataMgr() = default;

/**
 * gdShotDataMgr::AddNodeTypes @ 0x821DDBF0 | size: 0x19C
 *
 * The functions that create the nodes are 0x821DCB98, 0x82217928, 0x82217E20, 0x821DCDE0, 0x821DCF98 and
 * 0x821DD508, in this order.
 */
void gdShotDataMgr::AddNodeTypes() {
    m_tree.AddNodeType<gdShotData>("gdShotData");          // creator @ 0x821DCB98
    m_tree.AddNodeType<gdCamData>("gdCamData");            // creator @ 0x82217928
    m_tree.AddNodeType<gdViewData>("gdViewData");          // creator @ 0x82217E20
    m_tree.AddNodeType<gdShotName>("gdShotName");          // creator @ 0x821DCDE0
    m_tree.AddNodeType<gdShotSet>("gdShotSet");            // creator @ 0x821DCF98
    m_tree.AddNodeType<gdShotMultiSet>("gdShotMultiSet");  // creator @ 0x821DD508
}

/** gdShotDataMgr::FindCam @ 0x821DD9F0 | size: 0x80 */
int32_t gdShotDataMgr::FindCam(const char* pName) const {
    return FindByName(m_cams, &gdCamData::m_pCamName, pName);
}

/** gdShotDataMgr::FindView @ 0x821DDA70 | size: 0x80 */
int32_t gdShotDataMgr::FindView(const char* pName) const {
    return FindByName(m_views, &gdViewData::m_pViewName, pName);
}

/** gdShotDataMgr::FindShot @ 0x821DDAF0 | size: 0x80 */
int32_t gdShotDataMgr::FindShot(const char* pName) const {
    return FindByName(m_shots, &gdShotData::m_pName, pName);
}

/** gdShotDataMgr::FindShotSet @ 0x821DDB70 | size: 0x80 */
int32_t gdShotDataMgr::FindShotSet(const char* pName) const {
    return FindByName(m_shotSets, &gdShotSet::m_name, pName);
}

/** gdShotDataMgr::Load @ 0x821DDD90 | size: 0x470 */
void gdShotDataMgr::Load() {
    rage_DebugLog("Loading camera shot data...");
    fiAssetManager_PushFolder(&g_assetManager, "$/tune/camera");
    m_tree.Load("shots.xml", 0, 1);
    --g_assetManager.m_folderDepth;

    int camCount = 0;
    int viewCount = 0;
    int shotCount = 0;
    int shotSetCount = 0;
    for (xmlNode* pNode = m_tree.m_pRoot->m_pFirstChild; pNode != nullptr; pNode = pNode->m_pNextSibling) {
        if (pNode->IsType(gdCamData::kTypeId)) {
            ++camCount;
        } else if (pNode->IsType(gdViewData::kTypeId)) {
            ++viewCount;
        } else if (pNode->IsType(gdShotData::kTypeId)) {
            ++shotCount;
        } else if (pNode->IsType(gdShotSet::kTypeId)) {
            ++shotSetCount;
        } else {
            rage_DebugLog("unknown node type found in shots.xml: %s", pNode->GetName());
        }
    }

    m_cams.Allocate(camCount);
    m_views.Allocate(viewCount);
    m_shots.Allocate(shotCount);
    m_shotSets.Allocate(shotSetCount);
    for (xmlNode* pNode = m_tree.m_pRoot->m_pFirstChild; pNode != nullptr; pNode = pNode->m_pNextSibling) {
        if (pNode->IsType(gdCamData::kTypeId)) {
            m_cams.Append(static_cast<gdCamData*>(pNode));
        } else if (pNode->IsType(gdViewData::kTypeId)) {
            m_views.Append(static_cast<gdViewData*>(pNode));
        } else if (pNode->IsType(gdShotData::kTypeId)) {
            m_shots.Append(static_cast<gdShotData*>(pNode));
        } else if (pNode->IsType(gdShotSet::kTypeId)) {
            m_shotSets.Append(static_cast<gdShotSet*>(pNode));
        }
    }

    for (int i = 0; i < shotCount; ++i) {
        const int32_t camIndex = FindCam(m_shots[i]->m_pCamName);
        if (camIndex < 0) {
            rage_DebugLog("shot %s has bad cam name: %s", m_shots[i]->m_pName, m_shots[i]->m_pCamName);
        }
        const int32_t viewIndex = FindView(m_shots[i]->m_pViewName);
        if (viewIndex < 0) {
            rage_DebugLog("shot %s has bad view name: %s", m_shots[i]->m_pName, m_shots[i]->m_pViewName);
        }
        // The original also reads in front of the lists if a name is bad.
        gdShotData* const pShot = m_shots[i];
        pShot->m_camIndex = camIndex;
        pShot->m_viewIndex = viewIndex;
        pShot->m_pView = m_views[viewIndex];
        pShot->m_pCam = m_cams[camIndex];
    }
    for (int i = 0; i < shotSetCount; ++i) {
        m_shotSets[i]->FindShots();
    }
    rage_DebugLog("Camera shot data load done...");

    ActiveCamera* const pActive = static_cast<ActiveCamera*>(g_pActiveCamera);
    const int32_t twoPlayerSet = FindShotSet("TwoPlayer");
    pActive->m_onePlayerShotSet = FindShotSet("OnePlayer");
    pActive->m_twoPlayerShotSet = twoPlayerSet;
}
