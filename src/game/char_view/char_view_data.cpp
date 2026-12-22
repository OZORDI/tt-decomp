/**
 * char_view_data.cpp — settings of the character viewer
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Read from tune/charviewer/settings.xml.
 */

#include "game/char_view.hpp"

#include <algorithm>

#include "char_view_types.hpp"

extern void rage_debugLog(const void* fmt, ...);    // @ 0x8240E6D0, no-op in the shipped game
extern "C" void rage_free(void* block);             // @ 0x820C00C0

extern "C" int32_t util_2458_FindCharacterIndex(void* gameData, const char* name);   // @ 0x821D2458

namespace {

constexpr float kPi = 3.14159265f;

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// charViewCharData
// ─────────────────────────────────────────────────────────────────────────────

/** charViewCharData::~charViewCharData @ 0x821D05D8, shared with other nodes that own one string */
charViewCharData::~charViewCharData() {
    rage_free(m_name);
}

/** charViewCharData::IsType @ 0x8240B238 | size: 0x48 */
bool charViewCharData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, kTypeId);
}

/** charViewCharData::RegisterFields @ 0x8240B280 | size: 0x8C */
void charViewCharData::RegisterFields() {
    RegisterSerializedField(this, "Name", &m_name, &g_stringFieldType, 0);
    RegisterSerializedField(this, "MaxHeightOffset", &m_maxHeightOffset, &g_floatFieldType, 0);
    RegisterSerializedField(this, "FarViewHeightOffset", &m_farViewHeightOffset, &g_floatFieldType, 0);
}

/** charViewCharData::GetTypeName @ 0x8230A4F8 */
const char* charViewCharData::GetTypeName() const {
    return "CharSettings";
}

// ─────────────────────────────────────────────────────────────────────────────
// charViewData
// ─────────────────────────────────────────────────────────────────────────────

/** charViewData::charViewData @ 0x8240B358 | size: 0x1D8 */
charViewData::charViewData() {
    m_axes[CHAR_VIEW_ROTATION].m_min = -kPi;
    m_axes[CHAR_VIEW_ROTATION].m_max = kPi;
    m_axes[CHAR_VIEW_ROTATION].m_limit = CharViewAxis::kWrap;
    m_axes[CHAR_VIEW_ZOOM].m_limit = CharViewAxis::kClamp;
    m_axes[CHAR_VIEW_HEIGHT].m_limit = CharViewAxis::kClamp;
}

/**
 * charViewData::~charViewData @ 0x8240B530 | size: 0x68
 *
 * The heights themselves are not freed, as in the original.
 */
charViewData::~charViewData() {
    if (m_heightCapacity != 0) {
        rage_free(m_ppHeights);
    }
}

/** charViewData::PostLoadProperties @ 0x8240B598 | size: 0x24 */
void charViewData::PostLoadProperties() {
    CharViewAxis& offset = m_axes[CHAR_VIEW_OFFSET];
    offset.m_min = std::min(offset.m_farValue, offset.m_nearValue);
    offset.m_max = std::max(offset.m_farValue, offset.m_nearValue);
    xmlDataNode::PostLoadProperties();
}

/**
 * charViewData::PostLoadChildren @ 0x8240B5C0 | size: 0x1AC
 *
 * Makes a table with the heights of every character of the game; those the file
 * does not mention stay 0.
 */
void charViewData::PostLoadChildren() {
    const uint32_t characterCount = GetGameCharacters()->m_characterCount;
    m_ppHeights = characterCount != 0 ? new CharacterHeight*[characterCount] : nullptr;
    m_heightCapacity = static_cast<uint16_t>(characterCount);
    for (uint32_t i = 0; i < characterCount; ++i) {
        m_ppHeights[m_heightCount++] = new CharacterHeight{0.0f, 0.0f};
    }

    for (xmlDataNode* node = m_pFirstChild; node != nullptr; node = node->m_pNextSibling) {
        if (!node->IsType(charViewCharData::kTypeId)) {
            rage_debugLog("unknown node type found in %s node: %s", GetName(), node->GetName());
            continue;
        }
        const charViewCharData* const settings = static_cast<const charViewCharData*>(node);
        if (settings->m_name == nullptr) {
            continue;
        }
        const int32_t character = util_2458_FindCharacterIndex(g_pCharDataMgr, settings->m_name);
        if (character >= 0 && character < m_heightCount) {
            m_ppHeights[character]->m_maxHeightOffset = settings->m_maxHeightOffset;
            m_ppHeights[character]->m_farViewHeightOffset = settings->m_farViewHeightOffset;
        }
    }
}

/** charViewData::IsType @ 0x8240B310 | size: 0x48 */
bool charViewData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, kTypeId);
}

/** charViewData::RegisterFields @ 0x8240B770 | size: 0x47C */
void charViewData::RegisterFields() {
    const auto registerFloat = [this](const char* name, float& field) {
        RegisterSerializedField(this, name, &field, &g_floatFieldType, 0);
    };
    CharViewAxis& rotation = m_axes[CHAR_VIEW_ROTATION];
    CharViewAxis& zoom = m_axes[CHAR_VIEW_ZOOM];
    CharViewAxis& height = m_axes[CHAR_VIEW_HEIGHT];
    CharViewAxis& offset = m_axes[CHAR_VIEW_OFFSET];

    registerFloat("DeadZone", m_deadZone);
    registerFloat("LowResTimer", m_lowResTimer);
    registerFloat("HighResTimer", m_highResTimer);
    RegisterSerializedField(this, "DrawCharacterStall", &m_drawCharacterStall, &g_xmlType_Int, 0);
    registerFloat("ViewTransTimer", m_viewTransTimer);
    registerFloat("MinAudioMotorSpeed", m_minAudioMotorSpeed);
    registerFloat("MinFOV", m_axes[CHAR_VIEW_FOV].m_min);
    registerFloat("MaxFOV", m_axes[CHAR_VIEW_FOV].m_max);
    registerFloat("MinNearClip", m_axes[CHAR_VIEW_NEAR_CLIP].m_min);
    registerFloat("MaxNearClip", m_axes[CHAR_VIEW_NEAR_CLIP].m_max);
    registerFloat("MinFarClip", m_axes[CHAR_VIEW_FAR_CLIP].m_min);
    registerFloat("MaxFarClip", m_axes[CHAR_VIEW_FAR_CLIP].m_max);

    registerFloat("InitialRotFarValue", rotation.m_farValue);
    registerFloat("InitialRotNearValue", rotation.m_nearValue);
    registerFloat("InitialRotSpeed", rotation.m_initialSpeed);
    registerFloat("RotFriction", rotation.m_friction);
    registerFloat("MaxRotSpeed", rotation.m_maxSpeed);
    registerFloat("RotAcceleration", rotation.m_acceleration);

    registerFloat("InitialZoomFarValue", zoom.m_farValue);
    registerFloat("InitialZoomNearValue", zoom.m_nearValue);
    registerFloat("MinZoomValue", zoom.m_min);
    registerFloat("MaxZoomValue", zoom.m_max);
    registerFloat("InitialZoomSpeed", zoom.m_initialSpeed);
    registerFloat("ZoomFriction", zoom.m_friction);
    registerFloat("MaxZoomSpeed", zoom.m_maxSpeed);
    registerFloat("ZoomAcceleration", zoom.m_acceleration);

    registerFloat("InitialHeightFarValue", height.m_farValue);
    registerFloat("InitialHeightNearValue", height.m_nearValue);
    registerFloat("MinHeightValue", height.m_min);
    registerFloat("MaxHeightValue", height.m_max);
    registerFloat("MinHeightValue2", height.m_zoomedMin);
    registerFloat("MaxHeightValue2", height.m_zoomedMax);
    registerFloat("InitialHeightSpeed", height.m_initialSpeed);
    registerFloat("HeightFriction", height.m_friction);
    registerFloat("MaxHeightSpeed", height.m_maxSpeed);
    registerFloat("MaxHeightSpeed2", height.m_zoomedMaxSpeed);
    registerFloat("HeightAcceleration", height.m_acceleration);

    registerFloat("InitialOffsetFarValue", offset.m_farValue);
    registerFloat("InitialOffsetNearValue", offset.m_nearValue);
}

/** charViewData::GetTypeName @ 0x8231F408 */
const char* charViewData::GetTypeName() const {
    return "Settings";
}
