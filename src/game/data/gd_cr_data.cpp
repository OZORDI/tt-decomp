/**
 * gd_cr_data.cpp - the model, animations and attachments of a character
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "gd_cr_data.hpp"
#include "gd_blend_targets.hpp"

#include "anim/pong_blend_shape_controller.hpp"
#include "physics/ph_bound_layout.hpp"
#include "rage/animation/anim_frame.hpp"
#include "rage/audio/aud_text_file.hpp"

#include <cstdio>
#include <strings.h>


extern void rage_debugLog(const void* fmt, ...);                   // @ 0x8240E6D0, no-op in the shipped game
extern "C" void rage_free(void* memory);                           // @ 0x820C00C0
extern void* AnimSkeletonData_FindBone(void* skeletonData, const char* boneName,
                                       unsigned int unused1, unsigned int unused2);  // @ 0x8214B8D8
extern void Matrix_FromEulersXYZ(void* matrix, void* eulers);      // @ 0x82118278
extern void Matrix_PostMultiply(void* matrix, void* transform);    // @ 0x820C3AD8
extern void Matrix_RotateLocalX(phMat44* matrix, float angle);     // @ 0x820D05A0
extern void Matrix_RotateLocalY(phMat44* matrix, float angle);     // @ 0x82111EA0
extern void Matrix_RotateLocalZ(phMat44* matrix, float angle);     // @ 0x82175D88

namespace {

enum : uint32_t {
    TYPE_CR_ATTACHMENT_DATA = 0x825C76D0,
    TYPE_CR_DATA            = 0x825C76D4,
};

constexpr int kNameSize = 64;
constexpr int kVariationNames = gdCrData::kLodCount * gdCrData::kMaxVariations;

void SetIdentity(phMat44* matrix) {
    for (int i = 0; i < 4; ++i) {
        matrix->row[i].x = i == 0 ? 1.0f : 0.0f;
        matrix->row[i].y = i == 1 ? 1.0f : 0.0f;
        matrix->row[i].z = i == 2 ? 1.0f : 0.0f;
        matrix->row[i].w = 0.0f;
    }
}

}  // namespace

char g_blendShapeNames[gdCrData::kMaxVariations][kNameSize];  // @ 0x825F2698
char g_hasFaceRigNames[kVariationNames][kNameSize];           // @ 0x825F27D8
char g_modelNameNames[kVariationNames][kNameSize];            // @ 0x825F2A58
char g_modelColorNames[gdCrData::kMaxVariations][kNameSize];  // @ 0x825F2CD8

/** gdCrData_InitFieldNames @ 0x821D16E8 | size: 0xFC (was game_16E8) */
void gdCrData_InitFieldNames() {
    for (int lod = 0; lod < gdCrData::kLodCount; ++lod) {
        for (int i = 0; i < gdCrData::kMaxVariations; ++i) {
            const int index = lod * gdCrData::kMaxVariations + i;
            snprintf(g_modelNameNames[index], kNameSize, "ModelNameLod%dVar%d", lod, i + 1);
            snprintf(g_hasFaceRigNames[index], kNameSize, "HasFaceRigLod%dVar%d", lod, i + 1);
        }
    }
    for (int i = 0; i < gdCrData::kMaxVariations; ++i) {
        snprintf(g_modelColorNames[i], kNameSize, "ModelVar%dColor", i + 1);
        snprintf(g_blendShapeNames[i], kNameSize, "BlendShape%d", i + 1);
    }
}

// ── gdCrAttachmentData ──────────────────────────────────────────────────────

/** Not a function of its own in the original; the fourth lanes are left unset. */
gdCrAttachmentData::gdCrAttachmentData() {
    m_eulers.x = m_eulers.y = m_eulers.z = 0.0f;
    m_offset.x = m_offset.y = m_offset.z = 0.0f;
}

/** gdCrAttachmentData::Create @ 0x821D0648 | size: 0xAC (was xe_0648) */
xmlDataNode* gdCrAttachmentData::Create() {
    return new gdCrAttachmentData();
}

/** gdCrAttachmentData::~gdCrAttachmentData, the code at 0x821D0168 that other nodes with two strings share */
gdCrAttachmentData::~gdCrAttachmentData() {
    rage_free(m_boneName);
    rage_free(m_propName);
}

/** gdCrAttachmentData::IsType @ 0x821D06F8 | size: 0x48 */
bool gdCrAttachmentData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_CR_ATTACHMENT_DATA);
}

/** gdCrAttachmentData::RegisterFields @ 0x821D0740 | size: 0xCC */
void gdCrAttachmentData::RegisterFields() {
    RegisterSerializedField(this, "PropName", &m_propName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "BoneName", &m_boneName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "Eulers", &m_eulers, &g_vectorFieldType, 0);
    RegisterSerializedField(this, "Offset", &m_offset, &g_vectorFieldType, 0);
    RegisterSerializedField(this, "LocalDotBone", &m_isLocalToBone, &g_boolFieldType, 0);
}

/** gdCrAttachmentData::GetTypeName @ 0x821D0638 | size: 0xC */
const char* gdCrAttachmentData::GetTypeName() const {
    return "gdCrAttachmentData";
}

/** gdCrAttachmentData::PostLoadCreature @ 0x821D0810 | size: 0x70 */
void gdCrAttachmentData::PostLoadCreature(const AnimSkeleton* skeleton) {
    const auto* bone = static_cast<const AnimBone*>(
        AnimSkeletonData_FindBone(skeleton->m_data, m_boneName, 0, 0));
    if (bone)
        m_boneId = bone->m_id;
    else
        rage_debugLog("gdCrAttachmentData::PostLoadCreature() - bone '%s' does not exist", m_boneName);
}

/** gdCrAttachmentData::GetBoneMatrix @ 0x821D0A30 | size: 0xB0 (was game_0A30). The matrix is left alone if there is no such bone. */
void gdCrAttachmentData::GetBoneMatrix(phMat44* outMatrix, const AnimSkeleton* skeleton) const {
    uint16_t index = 0;
    if (AnimSkeletonData_FindBoneIndex(skeleton->m_data, m_boneId, &index))
        *outMatrix = reinterpret_cast<const phMat44*>(skeleton->m_boneMatrices)[index];
    else
        rage_debugLog("Could not convert BoneID to Index");
}

/**
 * gdCrAttachmentData::GetPropMatrix @ 0x821D0880 | size: 0x1AC (was phBoundCapsule_0880_g)
 *
 * With m_isLocalToBone the rotation and offset are applied before the bone's
 * matrix as one transform. Otherwise the prop turns and moves along the axes
 * of the bone, one after the other.
 */
void gdCrAttachmentData::GetPropMatrix(phMat44* outMatrix, const AnimSkeleton* skeleton) const {
    phMat44 bone;
    SetIdentity(&bone);
    GetBoneMatrix(&bone, skeleton);

    if (m_isLocalToBone) {
        for (int i = 0; i < 3; ++i) {
            outMatrix->row[i].x = i == 0 ? 1.0f : 0.0f;
            outMatrix->row[i].y = i == 1 ? 1.0f : 0.0f;
            outMatrix->row[i].z = i == 2 ? 1.0f : 0.0f;
        }
        outMatrix->row[3] = {};
        Matrix_FromEulersXYZ(outMatrix, const_cast<vec3*>(&m_eulers));
        outMatrix->row[3] = reinterpret_cast<const phVec4&>(m_offset);
        Matrix_PostMultiply(outMatrix, &bone);
        return;
    }

    *outMatrix = bone;
    Matrix_RotateLocalX(outMatrix, m_eulers.x);
    Matrix_RotateLocalY(outMatrix, m_eulers.y);
    Matrix_RotateLocalZ(outMatrix, m_eulers.z);
    const float offsets[3] = { m_offset.x, m_offset.y, m_offset.z };
    for (int i = 0; i < 3; ++i) {
        outMatrix->row[3].x += outMatrix->row[i].x * offsets[i];
        outMatrix->row[3].y += outMatrix->row[i].y * offsets[i];
        outMatrix->row[3].z += outMatrix->row[i].z * offsets[i];
        outMatrix->row[3].w += outMatrix->row[i].w * offsets[i];
    }
}

/** Destructor of an array of five strings. @ 0x821D17E8 | size: 0x6C (was atSingleton_17E8_fw) */
static void FreeStrings(char* (&strings)[5]) {
    for (int i = 4; i >= 0; --i)
        rage_free(strings[i]);
}

// ── gdCrData ────────────────────────────────────────────────────────────────

/** gdCrData::gdCrData @ 0x821D01D0 | size: 0x1EC (was ph_ctor_01D0) */
gdCrData::gdCrData() {
    for (auto& names : m_modelNames) {
        for (char*& name : names)
            name = nullptr;
    }
    m_variationCount = 2;
    m_facialAnimType = 0;
    for (int i = 0; i < kMaxVariations; ++i) {
        m_modelColors[i] = { -1.0f, -1.0f, -1.0f, -1.0f };
        m_blendShapes[i] = nullptr;
    }
    m_paddleAssetName = nullptr;
    m_skelScale = 1.0f;
    m_rootPosY = 0.0f;
    m_characterHeight = 2.0f;
    m_bFacingDownNegZ = 0;
    for (auto& rigs : m_hasFaceRig) {
        for (uint8_t& hasRig : rigs)
            hasRig = 0;
    }
    m_feIdleAnim = nullptr;
    m_feReadyAnim = nullptr;
    m_cvIdleAnim = nullptr;
    m_standingHeadLookAtPoses = nullptr;
    m_standingFaceLookAtPoses = nullptr;
    m_readyHeadLookAtPoses = nullptr;
    m_readyFaceLookAtPoses = nullptr;
    m_referenceStoopPitch = -0.715f;
    m_ceilingVStooping = 1.0f;
    m_floorVStooping = -0.88f;
    m_warpVStooping = -0.08f;
    m_neckTranslateYAdj = -0.005f;
    m_neckTranslateZAdj = -0.005f;
    for (gdCrAttachmentData*& attachment : m_attachments)
        attachment = nullptr;
}

/** gdCrData::~gdCrData @ 0x821D0410 | size: 0xE0 (was rage_0410). Slot 0 is the deleting form at 0x821D03C0. The
    trees of m_blendTargets are destroyed after this body. */
gdCrData::~gdCrData() {
    rage_free(m_readyFaceLookAtPoses);
    rage_free(m_readyHeadLookAtPoses);
    rage_free(m_standingFaceLookAtPoses);
    rage_free(m_standingHeadLookAtPoses);
    rage_free(m_cvIdleAnim);
    rage_free(m_feReadyAnim);
    rage_free(m_feIdleAnim);
    rage_free(m_paddleAssetName);
    FreeStrings(m_blendShapes);
    for (int lod = kLodCount - 1; lod >= 0; --lod) {
        for (int i = kMaxVariations - 1; i >= 0; --i)
            rage_free(m_modelNames[lod][i]);
    }
}

/** gdCrData::IsType @ 0x821D0B58 | size: 0x48 */
bool gdCrData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_CR_DATA);
}

/** gdCrData::GetTypeName @ 0x821D0AE0 | size: 0xC */
const char* gdCrData::GetTypeName() const {
    return "gdCrData";
}

/** gdCrData::RegisterFields @ 0x821D1038 | size: 0x360 */
void gdCrData::RegisterFields() {
    for (int i = 0; i < kVariationNames; ++i)
        RegisterSerializedField(this, g_modelNameNames[i], &m_modelNames[0][0] + i, &g_stringFieldType, 0);
    for (int i = 0; i < kMaxVariations; ++i)
        RegisterSerializedField(this, g_modelColorNames[i], &m_modelColors[i], &g_vectorFieldType, 0);
    for (int i = 0; i < kMaxVariations; ++i)
        RegisterSerializedField(this, g_blendShapeNames[i], &m_blendShapes[i], &g_stringFieldType, 0);
    RegisterSerializedField(this, "PaddleAssetName", &m_paddleAssetName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "SkelScale", &m_skelScale, &g_floatFieldType, 0);
    RegisterSerializedField(this, "RootPosY", &m_rootPosY, &g_floatFieldType, 0);
    RegisterSerializedField(this, "CharacterHeight", &m_characterHeight, &g_floatFieldType, 0);
    RegisterSerializedField(this, "FacingDownNegZ", &m_bFacingDownNegZ, &g_boolFieldType, 0);
    RegisterSerializedField(this, "FEIdleAnim", &m_feIdleAnim, &g_stringFieldType, 0);
    RegisterSerializedField(this, "FEReadyAnim", &m_feReadyAnim, &g_stringFieldType, 0);
    RegisterSerializedField(this, "CVIdleAnim", &m_cvIdleAnim, &g_stringFieldType, 0);
    RegisterSerializedField(this, "StandingHeadLookAtPoseArrayName", &m_standingHeadLookAtPoses,
                            &g_stringFieldType, 0);
    RegisterSerializedField(this, "StandingFaceLookAtPoseArrayName", &m_standingFaceLookAtPoses,
                            &g_stringFieldType, 0);
    RegisterSerializedField(this, "ReadyHeadLookAtPoseArrayName", &m_readyHeadLookAtPoses,
                            &g_stringFieldType, 0);
    RegisterSerializedField(this, "ReadyFaceLookAtPoseArrayName", &m_readyFaceLookAtPoses,
                            &g_stringFieldType, 0);
    RegisterSerializedField(this, "FacialAnimType", &m_facialAnimType, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "ReferenceStoopPitch", &m_referenceStoopPitch, &g_floatFieldType, 0);
    RegisterSerializedField(this, "CeilingVStooping", &m_ceilingVStooping, &g_floatFieldType, 0);
    RegisterSerializedField(this, "FloorVStooping", &m_floorVStooping, &g_floatFieldType, 0);
    RegisterSerializedField(this, "WarpVStooping", &m_warpVStooping, &g_floatFieldType, 0);
    RegisterSerializedField(this, "NeckTranslateYAdj", &m_neckTranslateYAdj, &g_floatFieldType, 0);
    RegisterSerializedField(this, "NeckTranslateZAdj", &m_neckTranslateZAdj, &g_floatFieldType, 0);
    for (int i = 0; i < kVariationNames; ++i)
        RegisterSerializedField(this, g_hasFaceRigNames[i], &m_hasFaceRig[0][0] + i, &g_boolFieldType, 0);
}

/**
 * gdCrData::PostLoadChildren @ 0x821D1398 | size: 0x350
 *
 * Sorts the attachments by the name of their prop, counts the variations by
 * the models of the first level of detail and logs what is missing.
 */
void gdCrData::PostLoadChildren() {
    static const char* const kPropNames[ATTACHMENT_COUNT] = {
        "paddle", "ball", "head", "neck", "ankle_l", "ankle_r", "toe_l", "toe_r",
    };
    for (xmlNode* child = m_pFirstChild; child; child = child->m_pNextSibling) {
        if (!child->IsType(TYPE_CR_ATTACHMENT_DATA))
            continue;
        gdCrAttachmentData* const attachment = static_cast<gdCrAttachmentData*>(child);
        for (int i = 0; i < ATTACHMENT_COUNT; ++i) {
            if (strcasecmp(attachment->m_propName, kPropNames[i]) == 0) {
                m_attachments[i] = attachment;
                break;
            }
        }
    }

    for (int lod = 0; lod < kLodCount; ++lod) {
        for (int i = 0; i < kRequiredVariations; ++i) {
            if (!m_modelNames[lod][i])
                rage_debugLog("gdCrData::PostLoadChildren() - character '%s' missing required model LOD '%d' variation '%d'",
                              m_modelNames[0][0], lod, i + 1);
        }
    }
    for (int i = kRequiredVariations; i < kMaxVariations; ++i) {
        if (m_modelNames[0][i] && m_modelNames[0][i][0])
            ++m_variationCount;
    }
    for (int lod = 0; lod < kLodCount; ++lod) {
        for (int i = kRequiredVariations; i < m_variationCount; ++i) {
            if (!m_modelNames[lod][i])
                rage_debugLog("gdCrData::PostLoadChildren() - character '%s' missing model LOD '%d' variation '%d'",
                              m_modelNames[0][0], lod, i + 1);
        }
    }
    for (int i = 0; i < m_variationCount; ++i) {
        if (m_modelColors[i].x == -1.0f)
            rage_debugLog("gdCrData::PostLoadChildren() - character '%s' variation '%d' missing model color",
                          m_modelNames[0][0], i + 1);
    }
    for (int i = 0; i < m_variationCount; ++i) {
        if (!m_blendShapes[i])
            rage_debugLog("gdCrData::PostLoadChildren() - character '%s' variation '%d' missing blend shape tuning file name",
                          m_modelNames[0][0], i + 1);
    }
}

/**
 * gdCrData::LoadBlendTargets @ 0x821D0BA0 | size: 0x2D8 (was atSingleton_0BA0_g)
 *
 * Reads the file of each variation that has one.
 */
void gdCrData::LoadBlendTargets() {
    fiAssetManager_PushFolder(&g_assetManager, "$/tune/character");
    for (int i = 0; i < kMaxVariations; ++i) {
        if (!m_blendShapes[i])
            continue;
        XmlTree& tree = m_blendTargets[i];
        tree.AddNodeType<gdBlendTargets>("gdBlendTargets");        // creator @ 0x821D4650
        tree.AddNodeType<gdBlendTargetName>("gdBlendTargetName");  // creator @ 0x821D47B8
        tree.AddNodeType<gdBTgtBoneName>("gdBTgtBoneName");        // creator @ 0x821D4BB8
        tree.Load(m_blendShapes[i], 1, 1);
    }
    --g_assetManager.m_folderDepth;
}

/** gdCrData::ConnectToModel @ 0x821D0F48 | size: 0xEC (was game_0F48) */
void gdCrData::ConnectToModel(const BlendShapeDrawable* drawable, const AnimSkeleton* skeleton, int variation) {
    const xmlNode* const targets = m_blendTargets[variation].m_pRoot;
    if (targets && targets->IsType(TYPE_BLEND_TARGETS) && drawable->m_modelCount != 0) {
        for (xmlNode* node = targets->m_pFirstChild; node; node = node->m_pNextSibling) {
            if (node->IsType(TYPE_BLEND_TARGET_NAME))
                static_cast<gdBlendTargetName*>(node)->ConnectToModel(drawable, skeleton);
            else
                rage_debugLog("unknown node type found: %s", node->GetName());
        }
    }
    PostLoadAttachments(skeleton);
}

/** gdCrData::PostLoadAttachments @ 0x821D0E78 | size: 0xD0 (was gdCrAttachmentData_0E78) */
void gdCrData::PostLoadAttachments(const AnimSkeleton* skeleton) {
    for (gdCrAttachmentData* attachment : m_attachments) {
        if (attachment)
            attachment->PostLoadCreature(skeleton);
    }
}
