/**
 * asset_versions.cpp — Asset version records read from the game's XML data
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "asset_versions.hpp"

extern "C" void rage_free(void* ptr);                       // @ 0x820C00C0
void RegisterSerializedField(void* obj, const void* fieldKey, void* fieldPtr,
                             const void* schemaDesc, uint32_t flags);  // @ 0x821A8F58
namespace rage {
void ReleaseSingleton(void* obj);                // @ 0x821A9420 - base-class destructor
}

// Field type objects. The original passes the addresses of static objects.
extern void* g_enumFieldType;                    // @ 0x825CAF90 - type of the version numbers
extern void* g_stringFieldType;                  // @ 0x825CAF88

// Each class has a static whose value is its own address, used as a unique type
// id. These are the values in the image.
static const uint32_t kAssetVersionsTypeId = 0x825C5864;
static const uint32_t kAssetVersionsCharTypeId = 0x825C5868;
static const uint32_t kAssetVersionsCharSpecificTypeId = 0x825C586C;
static const uint32_t kBaseTypeId1 = 0x825C803C;               // ids of the two base classes
static const uint32_t kBaseTypeId2 = 0x825C8038;

static bool IsTypeOrBase(uint32_t typeId, uint32_t ownTypeId) {
    return typeId == ownTypeId || typeId == kBaseTypeId1 || typeId == kBaseTypeId2;
}

// ─────────────────────────────────────────────────────────────────────────────
// assetVersions
// ─────────────────────────────────────────────────────────────────────────────

/** assetVersions::~assetVersions @ 0x82227FE8 | size: 0x5C (deleting destructor) */
assetVersions::~assetVersions() {
    rage::ReleaseSingleton(this);
}

/** assetVersions::IsType @ 0x82228048 | size: 0x48 — true for this class's id and its bases'. */
bool assetVersions::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, kAssetVersionsTypeId);
}

/** assetVersions::RegisterFields @ 0x82227D30 | size: 0x2B8 */
void assetVersions::RegisterFields() {
    RegisterSerializedField(this, "Level", &m_level, &g_enumFieldType, 0);
    RegisterSerializedField(this, "LvlAmbient", &m_levelAmbient, &g_enumFieldType, 0);
    RegisterSerializedField(this, "CharAmbient", &m_charAmbient, &g_enumFieldType, 0);
    RegisterSerializedField(this, "FrontEnd", &m_frontEnd, &g_enumFieldType, 0);
    RegisterSerializedField(this, "PauseMenu", &m_pauseMenu, &g_enumFieldType, 0);
    RegisterSerializedField(this, "DialogMenu", &m_dialogMenu, &g_enumFieldType, 0);
    RegisterSerializedField(this, "HUD", &m_hud, &g_enumFieldType, 0);
    RegisterSerializedField(this, "LoadingScreen", &m_loadingScreen, &g_enumFieldType, 0);
    RegisterSerializedField(this, "CreditsScreen", &m_creditsScreen, &g_enumFieldType, 0);
    RegisterSerializedField(this, "Leaderboard", &m_leaderboard, &g_enumFieldType, 0);
    RegisterSerializedField(this, "BootScreen", &m_bootScreen, &g_enumFieldType, 0);
    RegisterSerializedField(this, "LegalScreen", &m_legalScreen, &g_enumFieldType, 0);
    RegisterSerializedField(this, "PropPaddle", &m_propPaddle, &g_enumFieldType, 0);
    RegisterSerializedField(this, "CrowdAmbient", &m_crowdAmbient, &g_enumFieldType, 0);
    RegisterSerializedField(this, "InstCrowdAmbient", &m_instCrowdAmbient, &g_enumFieldType, 0);
    RegisterSerializedField(this, "CharViewMenu", &m_charViewMenu, &g_enumFieldType, 0);
    RegisterSerializedField(this, "TrainingPopUp", &m_trainingPopUp, &g_enumFieldType, 0);
    RegisterSerializedField(this, "TrainingHUD", &m_trainingHud, &g_enumFieldType, 0);
    RegisterSerializedField(this, "SubTitleHUD", &m_subTitleHud, &g_enumFieldType, 0);
    RegisterSerializedField(this, "ListHUD", &m_listHud, &g_enumFieldType, 0);
    RegisterSerializedField(this, "ShellHUD", &m_shellHud, &g_enumFieldType, 0);
    RegisterSerializedField(this, "ControllerHUD", &m_controllerHud, &g_enumFieldType, 0);
    RegisterSerializedField(this, "UnlocksHUD", &m_unlocksHud, &g_enumFieldType, 0);
}

/** assetVersions::GetTypeName @ 0x82228090 | size: 0xC */
const char* assetVersions::GetTypeName() const {
    return "assetVersions";
}

// ─────────────────────────────────────────────────────────────────────────────
// assetVersionsChar
// ─────────────────────────────────────────────────────────────────────────────

/** assetVersionsChar::~assetVersionsChar @ 0x82228198 | size: 0x5C (deleting destructor) */
assetVersionsChar::~assetVersionsChar() {
    rage::ReleaseSingleton(this);
}

/** assetVersionsChar::IsType @ 0x822281F8 | size: 0x48 */
bool assetVersionsChar::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, kAssetVersionsCharTypeId);
}

/** assetVersionsChar::RegisterFields @ 0x82228178 | size: 0x1C */
void assetVersionsChar::RegisterFields() {
    RegisterSerializedField(this, "Character", &m_character, &g_enumFieldType, 0);
}

/** assetVersionsChar::GetTypeName @ 0x82228240 | size: 0xC */
const char* assetVersionsChar::GetTypeName() const {
    return "assetVersionsChar";
}

// ─────────────────────────────────────────────────────────────────────────────
// assetVersionsCharSpecific
// ─────────────────────────────────────────────────────────────────────────────

/** assetVersionsCharSpecific::~assetVersionsCharSpecific @ 0x82228360 | size: 0x68 (deleting destructor) */
assetVersionsCharSpecific::~assetVersionsCharSpecific() {
    rage_free(m_pName);
    rage::ReleaseSingleton(this);
}

/** assetVersionsCharSpecific::IsType @ 0x822283C8 | size: 0x48 */
bool assetVersionsCharSpecific::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, kAssetVersionsCharSpecificTypeId);
}

/** assetVersionsCharSpecific::RegisterFields @ 0x822282D0 | size: 0x8C */
void assetVersionsCharSpecific::RegisterFields() {
    RegisterSerializedField(this, "Name", &m_pName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "Version", &m_version, &g_enumFieldType, 0);
    RegisterSerializedField(this, "LowResVer", &m_lowResVersion, &g_enumFieldType, 0);
}

/** assetVersionsCharSpecific::GetTypeName @ 0x82228410 | size: 0xC */
const char* assetVersionsCharSpecific::GetTypeName() const {
    return "assetVersionsCharSpecific";
}
