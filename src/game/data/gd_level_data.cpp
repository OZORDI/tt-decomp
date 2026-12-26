/**
 * gd_level_data.cpp — the levels of the game
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "gd_level_data.hpp"

#include "game/camera/inline_cinematics.hpp"
#include "game/level/lvl_level_mgr.hpp"
#include "rage/data/xml_field_types.hpp"
#include "rage/debug_log.h"
#include "rage/game_loop_types.h"
#include "rage/fiAssetManager.hpp"
#include "rage/math/refined_estimate.hpp"
#include "rage/rage_string.h"
#include "rage/sys_param.hpp"

extern pongInlineCinematics* g_pInlineCinematics;       // @ 0x82606424
extern gameLoop* g_pShell;                              // @ 0x825EAB30
extern int32_t g_levelVersion;                          // @ 0x826064F8
uint8_t g_isLevelForcedOn = 0;                          // @ 0x8260648F  "forcelevelon" was given; never read

namespace {

sysParam s_forceLevelOnOption("forcelevelon");          // @ 0x825CB3E8

enum : uint32_t {
    TYPE_LEVEL_REGIONAL_BIAS = 0x825C752C,
    TYPE_LEVEL_PIECE = 0x825C7530,
    TYPE_LEVEL_DATA = 0x825C7544,
    TYPE_LEVEL_ROOT = 0x825C7548,
};

bool IsSameName(const char* a, const char* b) {
    return _stricmp(a, b) == 0;
}

/** Number of the level that the match is played in. */
int32_t GetLevelOfMatch() {
    return static_cast<const lvlLevelMgr*>(g_pLevelMgr)->m_currentLevel;
}

/** Registers fields whose names begin with that of a light group. */
class LightFields {
public:
    LightFields(gdLevelData* level, int group) : m_pLevel(level) {
        switch (group) {
        case gdLevelData::LIGHTS_NEAR_CHAR:
            rage_snprintf(m_group, sizeof(m_group), "LightsNearChar");
            break;
        case gdLevelData::LIGHTS_FAR_CHAR:
            rage_snprintf(m_group, sizeof(m_group), "LightsFarChar");
            break;
        case gdLevelData::LIGHTS_LEVEL:
            rage_snprintf(m_group, sizeof(m_group), "LightsLevel");
            break;
        case gdLevelData::LIGHTS_CROWD:
            rage_snprintf(m_group, sizeof(m_group), "LightsCrowd");
            break;
        default:
            rage_DebugLog("gdLevelData::AddValues() - unhandled light group %d!", group);
            break;
        }
    }

    void Add(const char* format, void* field, const void* type) {
        char name[0x20];
        rage_snprintf(name, sizeof(name), format, m_group);
        RegisterSerializedField(m_pLevel, name, field, type, 0);
    }
    void Add(const char* format, int light, void* field, const void* type) {
        char name[0x20];
        rage_snprintf(name, sizeof(name), format, m_group, light);
        RegisterSerializedField(m_pLevel, name, field, type, 0);
    }

private:
    gdLevelData* m_pLevel;
    char m_group[0x10];
};

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// gdLevelDataRoot
// ─────────────────────────────────────────────────────────────────────────────

/** gdLevelDataRoot::~gdLevelDataRoot @ 0x821DBE80 */
gdLevelDataRoot::~gdLevelDataRoot() {}

/** gdLevelDataRoot::IsType @ 0x821DBEE0 | size: 0x48 */
bool gdLevelDataRoot::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_LEVEL_ROOT);
}

/** gdLevelDataRoot::GetTypeName @ 0x821DBF28 | size: 0xC */
const char* gdLevelDataRoot::GetTypeName() const {
    return "gdLevelDataRoot";
}

// ─────────────────────────────────────────────────────────────────────────────
// gdLevelRegionalBias
// ─────────────────────────────────────────────────────────────────────────────

/** gdLevelRegionalBias::~gdLevelRegionalBias @ 0x821DA570 */
gdLevelRegionalBias::~gdLevelRegionalBias() {
    rage_free(m_pCharacterName);
}

/** gdLevelRegionalBias::IsType @ 0x821DA5D8 | size: 0x48 */
bool gdLevelRegionalBias::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_LEVEL_REGIONAL_BIAS);
}

/** gdLevelRegionalBias::AddValues @ 0x821DA6B8 | size: 0x68 */
void gdLevelRegionalBias::AddValues() {
    RegisterSerializedField(this, "CharacterName", &m_pCharacterName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "BiasRating", &m_biasRating, &g_intFieldType, 0);
}

/** gdLevelRegionalBias::GetTypeName @ 0x821DA620 | size: 0xC */
const char* gdLevelRegionalBias::GetTypeName() const {
    return "gdLevelRegionalBias";
}

// ─────────────────────────────────────────────────────────────────────────────
// gdLevelPieceData
// ─────────────────────────────────────────────────────────────────────────────

gdLevelPieceData::gdLevelPieceData() {
    g_isLevelForcedOn = s_forceLevelOnOption.IsSet();
}

/** gdLevelPieceData::~gdLevelPieceData @ 0x821DA720 */
gdLevelPieceData::~gdLevelPieceData() {}

/**
 * gdLevelPieceData::PostLoadProperties @ 0x821DA978 | size: 0xB0
 *
 * Makes sure that there is a value for each view. The values that were read are
 * dropped when there are too few of them, and only the missing ones are cleared.
 */
void gdLevelPieceData::PostLoadProperties() {
    if (m_visibleFromViews.m_count != kViewCount) {
        rage_DebugLog("wrong number of views in gdLevelPieceData \"%s\", got %d, expected %d", m_entityName.m_pText,
                      m_visibleFromViews.m_count, kViewCount);
        if (m_visibleFromViews.m_count < kViewCount) {
            m_visibleFromViews.Allocate(kViewCount);
            while (m_visibleFromViews.m_count < kViewCount) {
                m_visibleFromViews.Append(false);
            }
        }
    }
    rage::xmlNodeStruct::PostLoadProperties();
}

/** gdLevelPieceData::IsType @ 0x821DA7A0 | size: 0x48 */
bool gdLevelPieceData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_LEVEL_PIECE);
}

/** gdLevelPieceData::AddValues @ 0x821DA8B0 | size: 0xC4 */
void gdLevelPieceData::AddValues() {
    static const rage::xmlNodeStruct::xmlNodeStructArray<char> s_charArrayType;  // @ 0x8271ACC8
    RegisterSerializedField(this, "EntityName", &m_entityName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "EnableFog", &m_bEnableFog, &g_boolFieldType, 0);
    RegisterSerializedField(this, "VisibleFromViews", &m_visibleFromViews, &s_charArrayType, 0);
}

/**
 * gdLevelPieceData::IsVisible @ 0x821DC2F8 | size: 0x11C
 *
 * The views are those of the match cameras. The cameras of the short scenes between the points can see all
 * pieces, except for some buckets in some of the scenes.
 */
bool gdLevelPieceData::IsVisible(int view, int bucket, bool /*unused*/, bool checksCinematic) const {
    const bool isVisible = m_visibleFromViews[view];
    if (!checksCinematic) {
        return isVisible;
    }
    const int cinematic = g_pInlineCinematics->m_camera.m_request.m_type;
    if (cinematic == -1) {
        return isVisible;
    }
    enum { FOCUS = 0, LUNGE = 1, SERVE = 10, SERVE_READY = 11 };        // see kInlineNames of the match camera
    const bool usesViewsFor1And2 =
        cinematic == FOCUS || cinematic == LUNGE || cinematic == SERVE || cinematic == SERVE_READY;
    const bool usesViewsFor8And9 = cinematic == FOCUS || cinematic == SERVE || cinematic == SERVE_READY;
    const bool usesViewsFor7 = cinematic == FOCUS || cinematic == SERVE_READY;
    if ((usesViewsFor1And2 && (bucket == 1 || bucket == 2)) || (usesViewsFor8And9 && (bucket == 8 || bucket == 9)) ||
        (usesViewsFor7 && bucket == 7)) {
        return isVisible;
    }
    return true;
}

/** gdLevelPieceData::GetTypeName @ 0x821DA7E8 | size: 0xC */
const char* gdLevelPieceData::GetTypeName() const {
    return "gdLevelPieceData";
}

// ─────────────────────────────────────────────────────────────────────────────
// gdLevelData
// ─────────────────────────────────────────────────────────────────────────────

/** gdLevelData::~gdLevelData @ 0x821DAD98 */
gdLevelData::~gdLevelData() {
    rage_free(m_pIntroMusic);
    rage_free(m_pCrowdBankName);
    rage_free(m_pBallBankName);
    rage_free(m_pJudgeName);
    rage_free(m_pTableName);
    rage_free(m_pLevelName);
    rage_free(m_pFriendlyName);
}

/** gdLevelData::IsType @ 0x821DAE30 | size: 0x48 */
bool gdLevelData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_LEVEL_DATA);
}

/** gdLevelData::GetTypeName @ 0x821DAE78 | size: 0xC */
const char* gdLevelData::GetTypeName() const {
    return "gdLevelData";
}

/** gdLevelData::PostLoadChildren @ 0x821DBA38 | size: 0x200 */
void gdLevelData::PostLoadChildren() {
    m_pieceCount = 0;
    m_biasCount = 0;
    for (xmlNode* child = m_pFirstChild; child != nullptr; child = child->m_pNextSibling) {
        if (child->IsType(TYPE_LEVEL_PIECE)) {
            ++m_pieceCount;
        } else if (child->IsType(TYPE_LEVEL_REGIONAL_BIAS)) {
            ++m_biasCount;
        } else {
            rage_DebugLog("unknown node type (%s) found in gdLevelData", child->GetName());
        }
    }

    m_ppPieces = new gdLevelPieceData*[m_pieceCount];
    m_ppBiases = new gdLevelRegionalBias*[static_cast<uint32_t>(m_biasCount)];
    m_pieceCount = 0;
    m_biasCount = 0;
    for (xmlNode* child = m_pFirstChild; child != nullptr; child = child->m_pNextSibling) {
        if (child->IsType(TYPE_LEVEL_PIECE)) {
            m_ppPieces[m_pieceCount++] = static_cast<gdLevelPieceData*>(child);
        } else if (child->IsType(TYPE_LEVEL_REGIONAL_BIAS)) {
            m_ppBiases[m_biasCount++] = static_cast<gdLevelRegionalBias*>(child);
        }
    }
}

/** gdLevelData::gdLevelData @ 0x821DAA28 | size: 0x36C */
gdLevelData::gdLevelData() : m_version(g_levelVersion + 0x90) {
    // The original leaves w alone.
    m_fogColor.x = 1.0f;
    m_fogColor.y = 1.0f;
    m_fogColor.z = 1.0f;
    m_postScale.x = 1.0f;
    m_postScale.y = 0.0f;
    m_postScale.z = 0.0f;
    for (int group = 0; group < kLightGroupCount; ++group) {
        m_lights[group].Reset(-1);
        m_onFireLights[group].Reset(-1);
        m_onFireAmounts[group] = 0.0f;
        LightSettings& settings = m_lightSettings[group];
        for (int light = 0; light < kLightCount; ++light) {
            settings.m_positions[light] = {0.0f, 0.0f, 0.0f, 0.0f};
            settings.m_directions[light].x = 0.0f;
            settings.m_directions[light].y = -1.0f;
            settings.m_directions[light].z = 0.0f;
            settings.m_colors[light] = {0.0f, 0.0f, 0.0f, 0.0f};
            settings.m_intensities[light] = 1.0f;
            settings.m_falloffs[light] = 10.0f;
            settings.m_bIsPoint[light] = true;
            settings.m_isNegative[light] = 0;
        }
        settings.m_ambient = {{0.25f, 0.25f, 0.25f, 0.25f}};
        settings.m_ambientPosX = {{0.07f, 0.07f, 0.07f, 1.0f}};
        settings.m_ambientNegX = {{0.07f, 0.07f, 0.07f, 1.0f}};
        settings.m_ambientPosY = {{0.2f, 0.2f, 0.2f, 1.0f}};
        settings.m_ambientNegY = {{0.03f, 0.03f, 0.03f, 1.0f}};
        settings.m_ambientPosZ = {{0.07f, 0.07f, 0.07f, 1.0f}};
        settings.m_ambientNegZ = {{0.07f, 0.07f, 0.07f, 1.0f}};
    }
}

/** gdLevelData::AddValues @ 0x821DAEF0 | size: 0xAE0 */
void gdLevelData::AddValues() {
    RegisterSerializedField(this, "FriendlyName", &m_pFriendlyName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "LevelName", &m_pLevelName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "TableName", &m_pTableName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "JudgeName", &m_pJudgeName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "IsUnlockable", &m_bIsUnlockable, &g_boolFieldType, 0);
    RegisterSerializedField(this, "IsSelectable", &m_bIsSelectable, &g_boolFieldType, 0);
    RegisterSerializedField(this, "IsInterior", &m_bIsInterior, &g_boolFieldType, 0);
    RegisterSerializedField(this, "HasCrowd", &m_bHasCrowd, &g_boolFieldType, 0);
    RegisterSerializedField(this, "HasAmbientTuning", &m_bHasAmbientTuning, &g_boolFieldType, 0);
    RegisterSerializedField(this, "BallBankName", &m_pBallBankName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "CrowdBankName", &m_pCrowdBankName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "IntroMusic", &m_pIntroMusic, &g_stringFieldType, 0);
    RegisterSerializedField(this, "ReverbLevel", &m_reverbLevel, &g_floatFieldType, 0);
    RegisterSerializedField(this, "Room", &m_room, &g_intFieldType, 0);
    RegisterSerializedField(this, "RoomHF", &m_roomHF, &g_intFieldType, 0);
    RegisterSerializedField(this, "RoomRolloffFactor", &m_roomRolloffFactor, &g_floatFieldType, 0);
    RegisterSerializedField(this, "DecayTime", &m_decayTime, &g_floatFieldType, 0);
    RegisterSerializedField(this, "DecayHFRatio", &m_decayHFRatio, &g_floatFieldType, 0);
    RegisterSerializedField(this, "Reflections", &m_reflections, &g_intFieldType, 0);
    RegisterSerializedField(this, "ReflectionsDelay", &m_reflectionsDelay, &g_floatFieldType, 0);
    RegisterSerializedField(this, "Reverb", &m_reverb, &g_intFieldType, 0);
    RegisterSerializedField(this, "ReverbDelay", &m_reverbDelay, &g_floatFieldType, 0);
    RegisterSerializedField(this, "Diffusion", &m_diffusion, &g_floatFieldType, 0);
    RegisterSerializedField(this, "Density", &m_density, &g_floatFieldType, 0);
    RegisterSerializedField(this, "HFReference", &m_hfReference, &g_floatFieldType, 0);
    RegisterSerializedField(this, "CalloutProbability", &m_calloutProbability, &g_floatFieldType, 0);
    RegisterSerializedField(this, "SpeechInnerRadius", &m_speechInnerRadius, &g_floatFieldType, 0);
    RegisterSerializedField(this, "SpeechOuterRadius", &m_speechOuterRadius, &g_floatFieldType, 0);
    RegisterSerializedField(this, "NoizSpecialSamples", &m_noizSpecialSamples, &g_intFieldType, 0);
    RegisterSerializedField(this, "NoizSuperSamples", &m_noizSuperSamples, &g_intFieldType, 0);
    RegisterSerializedField(this, "FogColor", &m_fogColor, &g_vectorFieldType, 0);
    RegisterSerializedField(this, "FogStartPos", &m_fogStartPos, &g_floatFieldType, 0);
    RegisterSerializedField(this, "FogEndPos", &m_fogEndPos, &g_floatFieldType, 0);
    RegisterSerializedField(this, "FogMaxColorDensity", &m_fogMaxColorDensity, &g_floatFieldType, 0);
    RegisterSerializedField(this, "FogMaxDesatDensity", &m_fogMaxDesatDensity, &g_floatFieldType, 0);
    RegisterSerializedField(this, "FloorBlur", &m_floorBlur, &g_intFieldType, 0);
    RegisterSerializedField(this, "FloorFadeDist", &m_floorFadeDist, &g_floatFieldType, 0);
    RegisterSerializedField(this, "FloorReflectionBrightness", &m_floorReflectionBrightness, &g_floatFieldType, 0);
    RegisterSerializedField(this, "TableBlur", &m_tableBlur, &g_intFieldType, 0);
    RegisterSerializedField(this, "TableFadeDist", &m_tableFadeDist, &g_floatFieldType, 0);
    RegisterSerializedField(this, "TableReflectionBrightness", &m_tableReflectionBrightness, &g_floatFieldType, 0);
    RegisterSerializedField(this, "CrowdScaleFactor", &m_crowdScaleFactor, &g_floatFieldType, 0);

    for (int group = 0; group < kLightGroupCount; ++group) {
        LightFields fields(this, group);
        LightSettings& settings = m_lightSettings[group];
        for (int light = 0; light < kLightCount; ++light) {
            fields.Add("%sL%dDir", light, &settings.m_directions[light], &g_vectorFieldType);
            fields.Add("%sL%dPos", light, &settings.m_positions[light], &g_vectorFieldType);
            fields.Add("%sL%dIntensity", light, &settings.m_intensities[light], &g_floatFieldType);
            fields.Add("%sL%dFalloff", light, &settings.m_falloffs[light], &g_floatFieldType);
            fields.Add("%sL%dColor", light, &settings.m_colors[light], &g_vectorFieldType);
        }
        fields.Add("%sAmbient", &settings.m_ambient, &g_vector4FieldType);
        fields.Add("%sAmbPosX", &settings.m_ambientPosX, &g_vector4FieldType);
        fields.Add("%sAmbNegX", &settings.m_ambientNegX, &g_vector4FieldType);
        fields.Add("%sAmbPosY", &settings.m_ambientPosY, &g_vector4FieldType);
        fields.Add("%sAmbNegY", &settings.m_ambientNegY, &g_vector4FieldType);
        fields.Add("%sAmbPosZ", &settings.m_ambientPosZ, &g_vector4FieldType);
        fields.Add("%sAmbNegZ", &settings.m_ambientNegZ, &g_vector4FieldType);
    }

    RegisterSerializedField(this, "OnFireLightIncrease", &m_onFireLightIncrease, &g_floatFieldType, 0);
    RegisterSerializedField(this, "OnFireAmbIncrease", &m_onFireAmbIncrease, &g_floatFieldType, 0);
    RegisterSerializedField(this, "OnFireLevelDimming", &m_onFireLevelDimming, &g_floatFieldType, 0);
    RegisterSerializedField(this, "PostExposure", &m_postExposure, &g_floatFieldType, 0);
    RegisterSerializedField(this, "PostBrightPassThreshold", &m_postBrightPassThreshold, &g_floatFieldType, 0);
    RegisterSerializedField(this, "PostBrightPassOffset", &m_postBrightPassOffset, &g_floatFieldType, 0);
    RegisterSerializedField(this, "PostMiddleGray", &m_postMiddleGray, &g_floatFieldType, 0);
    RegisterSerializedField(this, "PostAdapt", &m_postAdapt, &g_floatFieldType, 0);
    RegisterSerializedField(this, "PostBloomIntensity", &m_postBloomIntensity, &g_floatFieldType, 0);
    RegisterSerializedField(this, "PostColorCorrect", &m_postColorCorrect, &g_vector4FieldType, 0);
    RegisterSerializedField(this, "PostConstAdd", &m_postConstAdd, &g_vector4FieldType, 0);
    RegisterSerializedField(this, "PostdeSat", &m_postdeSat, &g_floatFieldType, 0);
    RegisterSerializedField(this, "PostScale", &m_postScale, &g_vectorFieldType, 0);
    RegisterSerializedField(this, "PostRHO", &m_postRHO, &g_floatFieldType, 0);
    RegisterSerializedField(this, "PostContrast", &m_postContrast, &g_floatFieldType, 0);
    RegisterSerializedField(this, "PostDofParamters", &m_postDofParamters, &g_vector4FieldType, 0);
    RegisterSerializedField(this, "PostChooseTechnique", &m_postChooseTechnique, &g_intFieldType, 0);
    RegisterSerializedField(this, "PostShowRenderTargets", &m_bPostShowRenderTargets, &g_boolFieldType, 0);
    RegisterSerializedField(this, "PostShowRenderTargets", &m_bAdaptsLuminance, &g_boolFieldType, 0);
    RegisterSerializedField(this, "PostChoose10bit", &m_bPostChoose10bit, &g_boolFieldType, 0);
    RegisterSerializedField(this, "BallColor", &m_ballColor, &g_vector4FieldType, 0);
}

/** gdLevelData::PostLoadProperties @ 0x821DB9D0 | size: 0x64 */
void gdLevelData::PostLoadProperties() {
    SetUpLights();
    SetOnFireAmount(LIGHTS_NEAR_CHAR, 0.0f);
    SetOnFireAmount(LIGHTS_FAR_CHAR, 0.0f);
    rage::xmlNodeStruct::PostLoadProperties();
}

/** gdLevelData::SetOnFireAmount @ 0x821DBC38 | size: 0x88 */
void gdLevelData::SetOnFireAmount(int group, float amount) {
    m_onFireAmounts[group] = amount;
    grcLightGroup& lights = m_onFireLights[group];
    lights = m_lights[group];
    for (int i = 0; i < lights.m_count; ++i) {
        lights.m_lights[i].m_intensity *= m_onFireAmounts[group] * m_onFireLightIncrease + 1.0f;
    }
}

/** gdLevelData::SetUpLights @ 0x821DBD48 | size: 0x134 */
void gdLevelData::SetUpLights() {
    for (int group = 0; group < kLightGroupCount; ++group) {
        const LightSettings& settings = m_lightSettings[group];
        for (int i = 0; i < kLightCount; ++i) {
            grcLight& light = m_lights[group].m_lights[i];
            const vec3 direction = rage::RefinedNormalized(settings.m_directions[i]);
            light.m_direction = {{direction.x, direction.y, direction.z, direction.w}};
            const vec3& position = settings.m_positions[i];
            light.m_position = {{position.x, position.y, position.z, position.w}};
            light.m_intensity = settings.m_intensities[i];
            light.m_falloff = settings.m_falloffs[i];
            const vec3& color = settings.m_colors[i];
            light.m_color = {{color.x, color.y, color.z, color.w}};
            light.m_type = settings.m_bIsPoint[i] ? grcLight::kPoint : grcLight::kDirectional;
            light.m_isNegative = settings.m_isNegative[i] != 0;
        }
        m_lights[group].m_ambient = settings.m_ambient;
    }
}

/** gdLevelData::GetRegionalBias @ 0x821DBCC0 | size: 0x88 */
int32_t gdLevelData::GetRegionalBias(const char* characterName) const {
    if (m_bHasCrowd) {
        for (int i = 0; i < m_biasCount; ++i) {
            if (IsSameName(characterName, m_ppBiases[i]->m_pCharacterName)) {
                return m_ppBiases[i]->m_biasRating;
            }
        }
    }
    return 0;
}

// ─────────────────────────────────────────────────────────────────────────────
// gdLevelDataManager
// ─────────────────────────────────────────────────────────────────────────────

/** gdLevelDataManager::AddNodeTypes @ 0x821DBFB8 | size: 0x11C */
void gdLevelDataManager::AddNodeTypes() {
    m_tree.AddNodeType<gdLevelDataRoot>("gdLevelDataRoot");          // creator @ 0x821DBF38
    m_tree.AddNodeType<gdLevelData>("gdLevelData");                  // creator @ 0x821DAE88
    m_tree.AddNodeType<gdLevelPieceData>("gdLevelPieceData");        // creator @ 0x821DA7F8
    m_tree.AddNodeType<gdLevelRegionalBias>("gdLevelRegionalBias");  // creator @ 0x821DA630
}

/** gdLevelDataManager::Load @ 0x821DC0D8 | size: 0x138 */
void gdLevelDataManager::Load() {
    fiAssetManager_PushFolder(&g_assetManager, "level");
    m_tree.Load("levels.xml", 0, 1);
    --g_assetManager.m_folderDepth;

    m_levelCount = 0;
    m_selectableCount = 0;
    for (xmlNode* node = m_tree.m_pRoot->m_pFirstChild; node != nullptr; node = node->m_pNextSibling) {
        if (!node->IsType(TYPE_LEVEL_DATA)) {
            rage_DebugLog("found non-leveldata node in level tree");
            continue;
        }
        const gdLevelData* const level = static_cast<gdLevelData*>(node);
        if (IsSameName(level->m_pLevelName, "lvl_training")) {
            m_trainingLevel = m_levelCount;
        } else if (IsSameName(level->m_pLevelName, "frontend")) {
            m_frontEndLevel = m_levelCount;
        }
        ++m_levelCount;
        if (level->m_bIsSelectable) {
            ++m_selectableCount;
        }
    }
}

/** gdLevelDataManager::FindLevel @ 0x821DC210 | size: 0x90. Nodes of other types count too, as in GetLevel. */
int32_t gdLevelDataManager::FindLevel(const char* name) const {
    int32_t index = 0;
    for (xmlNode* node = m_tree.m_pRoot->m_pFirstChild; node != nullptr; node = node->m_pNextSibling) {
        if (node->IsType(TYPE_LEVEL_DATA) && IsSameName(static_cast<gdLevelData*>(node)->m_pLevelName, name)) {
            return index;
        }
        ++index;
    }
    return -1;
}

/** gdLevelDataManager::GetLevel @ 0x821DC2A0 | size: 0x54 */
gdLevelData* gdLevelDataManager::GetLevel(uint32_t index) const {
    xmlNode* node = m_tree.m_pRoot->m_pFirstChild;
    while (node != nullptr && index != 0) {
        node = node->m_pNextSibling;
        --index;
    }
    return static_cast<gdLevelData*>(node);
}

/** gdLevelDataManager::GetLevelBrightness @ 0x821DC418 | size: 0x74 */
float gdLevelDataManager::GetLevelBrightness() const {
    const int32_t current = g_pShell->m_bClearColor ? g_pLevelDataManager->m_frontEndLevel : GetLevelOfMatch();
    const gdLevelData* const level = g_pLevelDataManager->GetLevel(current >= 0 ? current : 0);
    return 1.0f - level->m_onFireLevelDimming * m_onFireAmount;
}
