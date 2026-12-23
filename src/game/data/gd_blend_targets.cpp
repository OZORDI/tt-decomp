/**
 * gd_blend_targets.cpp - how the bones of a face drive its blend shapes
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "gd_blend_targets.hpp"

#include "xml_enum_types.hpp"

#include "anim/pong_blend_shape_controller.hpp"
#include "rage/animation/anim_frame.hpp"

#include <strings.h>
#include <cstdio>
#include <cstring>

extern void rage_debugLog(const void* fmt, ...);  // @ 0x8240E6D0, no-op in the shipped game
extern "C" void rage_free(void* memory);          // @ 0x820C00C0
extern void* AnimSkeletonData_FindBone(void* skeletonData, const char* name, unsigned int, unsigned int);  // @ 0x8214B8D8

namespace {

const char* const kUnknownNodeType = "unknown node type found: %s";
constexpr float kDegreesToRadians = 0.0174532924f;

}  // namespace

// ── gdBTgtBoneName ──────────────────────────────────────────────────────────

/** gdBTgtBoneName::Create @ 0x821D4BB8 | size: 0xDC */
xmlDataNode* gdBTgtBoneName::Create() {
    return new gdBTgtBoneName;
}

/** gdBTgtBoneName::~gdBTgtBoneName @ 0x821D05D8, shared with other nodes that own one string */
gdBTgtBoneName::~gdBTgtBoneName() {
    rage_free(m_name);
}

/** gdBTgtBoneName::PostLoadProperties @ 0x821D4DF8 | size: 0xA8 */
void gdBTgtBoneName::PostLoadProperties() {
    xmlDataNode::PostLoadProperties();
    for (int axis = 0; axis < 3; ++axis) {
        if (m_degrees[axis].m_a != kNoAngleLimit) {
            m_radians[axis].m_a = m_degrees[axis].m_a * kDegreesToRadians;
            m_radians[axis].m_b = m_degrees[axis].m_b * kDegreesToRadians;
        }
    }
}

/** gdBTgtBoneName::IsType @ 0x821D4B60 | size: 0x48 */
bool gdBTgtBoneName::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_BTGT_BONE_NAME);
}

/** gdBTgtBoneName::RegisterFields @ 0x821D4C98 | size: 0x160 */
void gdBTgtBoneName::RegisterFields() {
    RegisterSerializedField(this, "Name", &m_name, &g_stringFieldType, 0);
    RegisterSerializedField(this, "MinMaxAngX", &m_degrees[0], &g_vector2FieldType, 0);
    RegisterSerializedField(this, "MinMaxAngY", &m_degrees[1], &g_vector2FieldType, 0);
    RegisterSerializedField(this, "MinMaxAngZ", &m_degrees[2], &g_vector2FieldType, 0);
    RegisterSerializedField(this, "WeightX", &m_axisWeights[0], &g_xmlType_Int, 0);
    RegisterSerializedField(this, "WeightY", &m_axisWeights[1], &g_xmlType_Int, 0);
    RegisterSerializedField(this, "WeightZ", &m_axisWeights[2], &g_xmlType_Int, 0);
    RegisterSerializedField(this, "Weight", &m_weight, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "InterpFcn", &m_interpFunction, &g_interpFunctionFieldType, 0);
    RegisterSerializedField(this, "AvgFcn", &m_averageFunction, &g_averageFunctionFieldType, 0);
}

/** gdBTgtBoneName::GetTypeName @ 0x821D4BA8 | size: 0xC */
const char* gdBTgtBoneName::GetTypeName() const {
    return "gdBTgtBoneName";
}

// ── gdBlendTargetName ───────────────────────────────────────────────────────

/** gdBlendTargetName::Create @ 0x821D47B8 | size: 0xA4 */
xmlDataNode* gdBlendTargetName::Create() {
    return new gdBlendTargetName;
}

/** gdBlendTargetName::~gdBlendTargetName @ 0x821D05D8, shared with other nodes that own one string */
gdBlendTargetName::~gdBlendTargetName() {
    rage_free(m_name);
}

/** gdBlendTargetName::PostLoadChildren @ 0x821D48E8 | size: 0xA0 */
void gdBlendTargetName::PostLoadChildren() {
    int boneCount = 0;
    int totalWeight = 0;
    for (const xmlNode* child = m_pFirstChild; child != nullptr; child = child->m_pNextSibling) {
        if (child->IsType(TYPE_BTGT_BONE_NAME)) {
            ++boneCount;
            totalWeight += static_cast<const gdBTgtBoneName*>(child)->m_weight;
        } else {
            rage_debugLog(kUnknownNodeType, child->GetName());
        }
    }
    m_boneCount = boneCount;
    m_totalWeight = totalWeight;
}

/** gdBlendTargetName::IsType @ 0x821D4760 | size: 0x48 */
bool gdBlendTargetName::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_BLEND_TARGET_NAME);
}

/** gdBlendTargetName::RegisterFields @ 0x821D4860 | size: 0x84 */
void gdBlendTargetName::RegisterFields() {
    RegisterSerializedField(this, "Name", &m_name, &g_stringFieldType, 0);
    RegisterSerializedField(this, "BlendFcn", &m_blendFunction, &g_blendFunctionFieldType, 0);
    RegisterSerializedField(this, "Enable", &m_isEnabled, &g_boolFieldType, 0);
}

/** gdBlendTargetName::GetTypeName @ 0x821D47A8 | size: 0xC */
const char* gdBlendTargetName::GetTypeName() const {
    return "gdBlendTargetName";
}

/**
 * gdBlendTargetName::ConnectToModel @ 0x821D4988 | size: 0x1D4 (was mfMotionClipRAGE_4988_w)
 *
 * A bone that the skeleton does not have keeps its old index.
 */
void gdBlendTargetName::ConnectToModel(const BlendShapeDrawable* drawable, const AnimSkeleton* skeleton) {
    char name[0x40];
    std::snprintf(name, sizeof(name), std::strstr(m_name, ".bsd") != nullptr ? "%s" : "%s.bsd", m_name);

    bool isFound = false;
    for (int i = 0; i < drawable->m_modelCount && !isFound; ++i) {
        const BlendShapeModel* const model = drawable->m_models[i];
        if (model == nullptr) {
            continue;
        }
        for (int j = 0; j < model->m_geometryCount && !isFound; ++j) {
            const BlendShapeGeometry* const geometry = model->m_geometries[j];
            if (geometry == nullptr) {
                continue;
            }
            for (int k = 0; k < geometry->m_targetCount && !isFound; ++k) {
                const char* const shape = geometry->m_targetNames[k];
                if (shape != nullptr && strcasecmp(shape, name) == 0) {
                    m_modelIndex    = i;
                    m_geometryIndex = j;
                    m_targetIndex   = k;
                    isFound         = true;
                }
            }
        }
    }

    for (xmlNode* node = m_pFirstChild; node != nullptr; node = node->m_pNextSibling) {
        if (!node->IsType(TYPE_BTGT_BONE_NAME)) {
            rage_debugLog(kUnknownNodeType, node->GetName());
            continue;
        }
        gdBTgtBoneName* const boneName = static_cast<gdBTgtBoneName*>(node);
        const void* const bone = AnimSkeletonData_FindBone(skeleton->m_data, boneName->m_name, 0, 0);
        if (bone != nullptr) {
            boneName->m_boneIndex = static_cast<const AnimBone*>(bone)->m_index;
        }
    }
}

// ── gdBlendTargets ──────────────────────────────────────────────────────────

/** gdBlendTargets::Create @ 0x821D4650 | size: 0x80 */
xmlDataNode* gdBlendTargets::Create() {
    return new gdBlendTargets;
}

/** gdBlendTargets::PostLoadChildren @ 0x821D46D0 | size: 0x90 */
void gdBlendTargets::PostLoadChildren() {
    int targetCount = 0;
    for (const xmlNode* child = m_pFirstChild; child != nullptr; child = child->m_pNextSibling) {
        if (child->IsType(TYPE_BLEND_TARGET_NAME)) {
            ++targetCount;
        } else {
            rage_debugLog(kUnknownNodeType, child->GetName());
        }
    }
    m_targetCount = targetCount;
}

/** gdBlendTargets::IsType @ 0x821D45F8 | size: 0x48 */
bool gdBlendTargets::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_BLEND_TARGETS);
}

/** gdBlendTargets::GetTypeName @ 0x821D4640 | size: 0xC */
const char* gdBlendTargets::GetTypeName() const {
    return "gdBlendTargets";
}
