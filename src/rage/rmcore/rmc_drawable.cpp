/**
 * rmc_drawable.cpp — An object that can be drawn
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage/rmcore/rmc_drawable.hpp"

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <new>

#include "graphics/d3d_device.hpp"
#include "graphics/grc_device.hpp"
#include "graphics/grc_effect.hpp"
#include "graphics/grc_matrix.hpp"
#include "graphics/grc_texture.hpp"
#include "rage/animation/anim_frame.hpp"
#include "rage/animation/anim_math.hpp"
#include "rage/grblendshapes/grb_blend_shape.hpp"
#include "rage/grmodel/grm_edge_model.hpp"
#include "rage/grmodel/grm_internal.hpp"
#include "rage/grmodel/grm_model.hpp"
#include "rage/grmodel/grm_shader_group.hpp"

using rage::cmMatrix34;

extern "C" {
void TransformPoint3x4(float* pResult, const float* pPoint, const float* pMatrix);    // @ 0x820E86A8
extern const float g_identityMatrixRef[16];                                           // @ 0x825CB800
void* XePhysicalAlloc_stub(uint32_t size, int32_t physicalAddress, uint32_t alignment, uint32_t protect);  // @ 0x82566AC8
}
extern void* g_pHudOverlay;                                                // @ 0x825EBAA0  the current cameraViewport
void rage_FreePhysicalMemory(void* pMemory);                               // @ 0x82566B58
/** Loads the bones from a *.skel file. */
AnimSkeletonData* crSkeletonData_AllocateAndLoad(const char* pName, fiStreamBuf* pStream);    // @ 0x8214B4E8
void AnimSkeletonData_Place(AnimSkeletonData* pSkeleton, const grcResourceMap& map);          // @ 0x8214B370
int  AnimSkeletonData_Release(AnimSkeletonData* pSkeleton);                                   // @ 0x82126A90

// Matrices of the previous frame for the shaders. Nothing in the game sets any of these.
static bool s_sendsPreviousMatrices = false;               // @ 0x8260633D
static cameraMatrix44 s_previousView = {};                 // @ 0x82619D20
static cameraMatrix44 s_previousViewProjection = {};       // @ 0x82619D60
static FXLHANDLE s_previousWorldViewVar = 0;               // @ 0x825F385C
static FXLHANDLE s_previousWorldViewProjectionVar = 0;     // @ 0x825F3858

// ── Levels of detail ─────────────────────────────────────────────────────────────────────────────

/** Constructor of a pointer to a skeleton in a file @ 0x8225CE48 | size: 0x130 */
static void PlaceSkeleton(AnimSkeletonData*& pSkeleton) {
    if (!grcResourceMap::IsLoading(pSkeleton)) {
        pSkeleton = nullptr;
        return;
    }
    grcResourceMap::GetCurrent()->Fixup(pSkeleton);
    const grcResourceMap& map = *grcResourceMap::GetCurrent();
    if (pSkeleton != nullptr) {
        AnimSkeletonData_Place(pSkeleton, map);
    }
}

/** Constructor of a pointer to a level @ 0x8225DB10 | size: 0x130 */
static void PlaceLod(rmcLod*& pLod) {
    if (!grcResourceMap::IsLoading(pLod)) {
        pLod = nullptr;
        return;
    }
    grcResourceMap::GetCurrent()->Fixup(pLod);
    const grcResourceMap& map = *grcResourceMap::GetCurrent();
    if (pLod != nullptr) {
        // The constructor of the array is at 0x8225DA88 and that of its elements at 0x8225DC40. It makes every model
        // a grmModelGeom, without the factory.
        new (pLod) rmcLod(map);
        for (int i = 0; i < pLod->GetCount(); ++i) {
            grmModel*& pModel = (*pLod)[i];
            grmModelGeom* pGeometryModel = static_cast<grmModelGeom*>(pModel);
            if (grcResourceMap::IsLoading(pModel)) {
                grcResourceMap::GetCurrent()->Fixup(pGeometryModel);
                pModel = pGeometryModel;
                if (pModel != nullptr) {
                    new (pGeometryModel) grmModelGeom(*grcResourceMap::GetCurrent());
                }
            } else {
                pModel = nullptr;
            }
        }
    }
}

rmcLodGroup::rmcLodGroup() : m_radius(0.0f), m_unk64() {
    // The original does not initialise the last component of the vectors.
    m_center = m_boxMin = m_boxMax = {0.0f, 0.0f, 0.0f, 0.0f};
    for (int lod = 0; lod < kLodCount; ++lod) {
        m_pLods[lod] = nullptr;
        m_distances[lod] = 0.0f;
        m_bucketMasks[lod] = 0xFFFFFFFF;
    }
}

rmcLodGroup::rmcLodGroup(const grcResourceMap&) {
    for (rmcLod*& pLod : m_pLods) {
        PlaceLod(pLod);
    }
}

/** rmcLodGroup::~rmcLodGroup @ 0x8225D240 | size: 0xD8 */
rmcLodGroup::~rmcLodGroup() {
    for (rmcLod* const pLod : m_pLods) {
        if (pLod == nullptr) {
            continue;
        }
        for (int i = 0; i < pLod->GetCount(); ++i) {
            delete (*pLod)[i];
        }
        delete pLod;
    }
}

/** rmcLodGroup::LoadLod @ 0x8225D318 | size: 0x254 */
void rmcLodGroup::LoadLod(rage::fiAsciiTokenizer& tokenizer, const char*, int lod, bool isMemExport,
                          const grcFvf* pExportFormat) {
    char label[64];
    tokenizer.GetToken(label, sizeof(label));    // the name of the level, not checked
    if (!fiAsciiTokenizer_CheckToken(&tokenizer, "none", true)) {
        // Either the name of the only model, or the number of models and for each one its name and bone.
        char name[128];
        tokenizer.GetToken(name, sizeof(name));
        const bool isSingle = atoi(name) == 0;
        const int count = isSingle ? 1 : atoi(name);
        rmcLod* const pLod = new rmcLod;
        pLod->Resize(static_cast<uint16_t>(count));
        for (int i = 0; i < count; ++i) {
            (*pLod)[i] = nullptr;
        }
        m_pLods[lod] = pLod;
        for (int i = 0; i < count; ++i) {
            int bone = 0;
            if (!isSingle) {
                tokenizer.GetToken(name, sizeof(name));
                bone = tokenizer.GetInt();
            }
            (*m_pLods[lod])[i] =
                strcmp(name, "none") != 0
                    ? grmModelFactory::s_pInstance->Create(name, static_cast<uint8_t>(bone), nullptr, isMemExport,
                                                           pExportFormat)
                    : nullptr;
        }
    }
    m_distances[lod] = tokenizer.GetFloat();
}

/** rmcLodGroup::Load @ 0x8225D570 | size: 0x154 */
void rmcLodGroup::Load(rage::fiAsciiTokenizer& tokenizer, bool isMemExport, const grcFvf* pExportFormat) {
    LoadLod(tokenizer, "high", 0, isMemExport, pExportFormat);
    LoadLod(tokenizer, "med", 1, isMemExport, pExportFormat);
    LoadLod(tokenizer, "low", 2, isMemExport, pExportFormat);
    LoadLod(tokenizer, "vlow", 3, isMemExport, pExportFormat);
    if (fiAsciiTokenizer_CheckToken(&tokenizer, "center", true)) {
        tokenizer.GetVector3NoStage(&m_center.x);
    } else {
        m_center = {0.0f, 0.0f, 0.0f, 0.0f};
    }
    m_radius = tokenizer.MatchFloatField("radius");
    if (fiAsciiTokenizer_CheckToken(&tokenizer, "box", true)) {
        tokenizer.GetVector3NoStage(&m_boxMin.x);
        tokenizer.GetVector3NoStage(&m_boxMax.x);
    }
}

/** rmcLodGroup::ComputeBucketMasks @ 0x8225D6C8 | size: 0xD0 */
void rmcLodGroup::ComputeBucketMasks(const grmShaderGroup& shaders) {
    // The shaders of a file for resources are not loaded.
    const bool knowsShaders = !grmShaderGroup::s_keepsSources;
    for (int lod = 0; lod < kLodCount; ++lod) {
        const rmcLod* const pLod = m_pLods[lod];
        if (pLod == nullptr) {
            continue;
        }
        uint32_t mask = knowsShaders ? 0 : 1;
        for (int i = 0; knowsShaders && i < pLod->GetCount(); ++i) {
            const grmModel* const pModel = (*pLod)[i];
            if (pModel == nullptr) {
                continue;
            }
            for (int geometry = 0; geometry < pModel->m_geometryCount; ++geometry) {
                const uint16_t flags = shaders.GetShader(pModel->m_pShaderIndices[geometry])->m_flags;
                mask |= 1u << (flags >> grmShader::kBucketShift & grmShader::kBucketMask);
            }
        }
        m_bucketMasks[lod] = mask;
    }
}

/** Gives the shaders world matrices for the previous frame. @ 0x8225D798 | size: 0x108 */
static void SetPreviousWorldMatrix(const cmMatrix34& matrix) {
    cameraMatrix44 world;
    for (int row = 0; row < 4; ++row) {
        const rage::cmVec4& source = matrix.m_aRows[row];
        const float values[4] = {source.x, source.y, source.z, row == 3 ? 1.0f : 0.0f};
        memcpy(world.m[row], values, sizeof(values));
    }
    cameraMatrix44 worldView;
    cameraMatrix44 worldViewProjection;
    grcMultiply(worldView, s_previousView, world);
    grcMultiply(worldViewProjection, s_previousViewProjection, world);
    if (s_sendsPreviousMatrices) {
        if (s_previousWorldViewVar != 0) {
            grcEffect::SetGlobalVar(s_previousWorldViewVar, reinterpret_cast<const FXLConstant (&)[4]>(worldView));
        }
        if (s_previousWorldViewProjectionVar != 0) {
            grcEffect::SetGlobalVar(s_previousWorldViewProjectionVar,
                                    reinterpret_cast<const FXLConstant (&)[4]>(worldViewProjection));
        }
    }
}

/** rmcLodGroup::Draw @ 0x8225D8A0 | size: 0x1E8 */
void rmcLodGroup::Draw(const grmShaderGroup& shaders, const cmMatrix34* pMatrices, uint32_t bucket, int lod,
                       const rmcBoneBits* pVisibleBones, bool isMemExport, int pass) const {
    enum { kUnknown = -2, kIdentity = -1 };
    int currentBone = kUnknown;
    const auto setWorldMatrix = [&](int bone) {
        if (currentBone != bone) {
            currentBone = bone;
            const cmMatrix34& matrix =
                bone == kIdentity ? *reinterpret_cast<const cmMatrix34*>(g_identityMatrixRef) : pMatrices[bone];
            static_cast<cameraViewport*>(g_pHudOverlay)->SetWorldMatrix(matrix, matrix);
        }
    };
    const grmMatrixSet* const pMatrixSet = reinterpret_cast<const grmMatrixSet*>(pMatrices);

    const rmcLod& models = *m_pLods[lod];
    for (int i = 0; i < models.GetCount(); ++i) {
        const grmModel* const pModel = models[i];
        if (pModel == nullptr || (pVisibleBones != nullptr && !pVisibleBones->Has(pModel->m_bone))) {
            continue;
        }
        if (pModel->m_bSkinned) {
            setWorldMatrix(kIdentity);
            if (isMemExport) {
                pModel->DrawMemExport(pass, shaders, pMatrixSet, pModel->m_boneCount, bucket, lod);
            } else {
                pModel->DrawSkinned(shaders, pMatrixSet, pModel->m_boneCount, bucket, lod);
            }
        } else {
            setWorldMatrix(pModel->m_bMemExport ? static_cast<int>(kIdentity) : pModel->m_bone);
            if (s_sendsPreviousMatrices) {
                SetPreviousWorldMatrix(pMatrices[pModel->m_bone]);
            }
            pModel->Draw(shaders, bucket, lod);
        }
    }
}

// ── Base class ───────────────────────────────────────────────────────────────────────────────────

/** Constructor of a pointer to a shader group in a file @ 0x8225CD18 | size: 0x130 */
rmcDrawableBase::rmcDrawableBase(const grcResourceMap&) {
    grcResourceMap::PlaceObject(m_pShaders);
}

rmcDrawableBase::~rmcDrawableBase() {
}

// ── Construction and loading ─────────────────────────────────────────────────────────────────────

/** rmcDrawable::rmcDrawable @ 0x8225B8A0 | size: 0x118 */
rmcDrawable::rmcDrawable()
    : m_pSkeleton(nullptr), m_pEdges(nullptr), m_pExportFormat(nullptr), m_pBoneBuffers(), m_pBoneMemory(),
      m_boneFrame(-1), m_pBoneMatrices(nullptr), m_previousBoneFrame(-1), m_pPreviousBoneMatrices(nullptr),
      m_bMemExport(false), m_unkBD() {
}

/** rmcDrawable::rmcDrawable @ 0x8225CAC0 | size: 0xA4 */
rmcDrawable::rmcDrawable(const grcResourceMap& map)
    : rmcDrawableBase(map), m_lodGroup(map), m_blendShapes(map), m_pBoneBuffers(), m_pBoneMemory() {
    PlaceSkeleton(m_pSkeleton);
    grcResourceMap::PlaceObject(m_pEdges);    // the constructor of the pointer is at 0x8225CF78
    // The constructor of the array is at 0x8225CB68 and that of its elements at 0x8225D0B8.
    for (int i = 0; i < m_blendShapes.GetCount(); ++i) {
        grcResourceMap::PlaceObject(m_blendShapes[i]);
    }
}

/** rmcDrawable::~rmcDrawable @ 0x8225B9B8 | size: 0x50, body @ 0x8225BA08 | size: 0x254 */
rmcDrawable::~rmcDrawable() {
    for (int i = 0; i < m_blendShapes.GetCount(); ++i) {
        delete m_blendShapes[i];
        m_blendShapes[i] = nullptr;
    }
    delete m_pEdges;
    m_pEdges = nullptr;
    if (m_pSkeleton != nullptr) {
        AnimSkeletonData_Release(m_pSkeleton);
        m_pSkeleton = nullptr;
    }
    delete m_pShaders;
    m_pShaders = nullptr;
    for (int i = 0; i < kMaxFrames; ++i) {
        if (m_pBoneBuffers[i] != nullptr) {
            delete m_pBoneBuffers[i];
            m_pBoneBuffers[i] = nullptr;
            rage_FreePhysicalMemory(m_pBoneMemory[i]);
            m_pBoneMemory[i] = nullptr;
        }
    }
}

/** rmcDrawable::CreateBoneBuffers @ 0x8225C9E8 | size: 0xD8 */
void rmcDrawable::CreateBoneBuffers() {
    static constexpr uint32_t kUsageDynamic = 4;
    static constexpr uint32_t kReadWrite = 4;
    if (m_pSkeleton != nullptr && m_pSkeleton->m_boneCount > 1) {
        const uint32_t size = m_pSkeleton->m_boneCount * 2 * sizeof(BoneTransform);
        for (int i = 0; i < g_grmMemExportFrameCount; ++i) {
            m_pBoneBuffers[i] = new D3DBuffer;
            XGSetVertexBufferHeader(size, kUsageDynamic, 0, 0, m_pBoneBuffers[i]);
            m_pBoneMemory[i] = static_cast<BoneTransform*>(XePhysicalAlloc_stub(size, -1, 0, kReadWrite));
            XGOffsetResourceAddress(m_pBoneBuffers[i]->AsResource(), m_pBoneMemory[i]);
        }
    }
    m_boneFrame = -1;
    m_previousBoneFrame = -1;
    m_pBoneMatrices = nullptr;
    m_pPreviousBoneMatrices = nullptr;
}

/** rmcDrawable::Load @ 0x8225BC60 | size: 0xC8 */
bool rmcDrawable::Load(const char* pName, rmcTypeFileParser* pParser, bool registersLoaders) {
    fiStreamBuf* const pStream = fiStreamBuf_OpenAll(&g_assetManager, pName, "type", false, true);
    if (pStream == nullptr) {
        return false;
    }
    rage::fiAsciiTokenizer tokenizer;
    grmStartTokenizer(tokenizer, pName, pStream);
    const bool isLoaded = Load(tokenizer, pParser, registersLoaders);
    fiStreamBuf_Close(pStream);
    return isLoaded;
}

/** rmcDrawable::Load @ 0x8225BD28 | size: 0xBC */
bool rmcDrawable::Load(rage::fiAsciiTokenizer& tokenizer, rmcTypeFileParser* pParser, bool registersLoaders) {
    static constexpr int kVersion = 103;
    if (!fiAsciiTokenizer_CheckToken(&tokenizer, "Version:", false)) {
        return false;
    }
    char label[128];
    tokenizer.GetToken(label, sizeof(label));
    const int version = tokenizer.GetInt();
    if (version != kVersion) {
        nop_8240E6D0("Shader (%s) has unsupported version (%i)",
                     reinterpret_cast<const char*>(static_cast<uintptr_t>(tokenizer.m_objectFlags)), version);
        return false;
    }
    return LoadSections(tokenizer, pParser, registersLoaders);
}

/** Lets a parser call a method of a drawable. */
template <void (rmcDrawable::*kMethod)(const rmcTypeFileParser::Arguments&)>
static datCallback MakeLoader(rmcDrawable* pDrawable) {
    datCallback loader;
    loader.m_object = pDrawable;
    loader.m_function = reinterpret_cast<void*>(+[](void* pObject, void* pArguments) {
        (static_cast<rmcDrawable*>(pObject)->*kMethod)(*static_cast<rmcTypeFileParser::Arguments*>(pArguments));
    });
    loader.m_kind = datCallback::kWithEvent;
    return loader;
}

/** rmcDrawable::LoadSections @ 0x8225BDE8 | size: 0x19C */
bool rmcDrawable::LoadSections(rage::fiAsciiTokenizer& tokenizer, rmcTypeFileParser* pParser, bool registersLoaders) {
    rmcTypeFileParser ownParser;
    rmcTypeFileParser& parser = pParser != nullptr ? *pParser : ownParser;
    if (registersLoaders) {
        parser.RegisterLoader("shadinggroup", "shadinggroup", MakeLoader<&rmcDrawable::LoadShaders>(this));
        parser.RegisterLoader("lodgroup", "mesh", MakeLoader<&rmcDrawable::LoadLodGroup>(this));
        parser.RegisterLoader("skel", "skel", MakeLoader<&rmcDrawable::LoadSkeleton>(this));
        parser.RegisterLoader("edge", "edge", MakeLoader<&rmcDrawable::LoadEdges>(this));
        parser.RegisterLoader("blendshapes", "blendshape", MakeLoader<&rmcDrawable::LoadBlendShapes>(this));
    }
    return parser.Parse(tokenizer, false);
}

/** rmcDrawable::LoadShaders @ 0x8225BF88 | size: 0x90 */
void rmcDrawable::LoadShaders(const rmcTypeFileParser::Arguments& arguments) {
    rage::fiAsciiTokenizer& tokenizer = *arguments.m_pTokenizer;
    fiAsciiTokenizer_CheckToken(&tokenizer, "{", true);
    m_pShaders = g_pGrmShaderFactory->LoadGroup(tokenizer);
    char brace[64];
    tokenizer.GetToken(brace, sizeof(brace));
}

/** rmcDrawable::LoadLodGroup @ 0x8225C018 | size: 0x84 */
void rmcDrawable::LoadLodGroup(const rmcTypeFileParser::Arguments& arguments) {
    rage::fiAsciiTokenizer& tokenizer = *arguments.m_pTokenizer;
    char brace[64];
    tokenizer.GetToken(brace, sizeof(brace));
    m_lodGroup.Load(tokenizer, m_bMemExport, m_pExportFormat);
    m_lodGroup.ComputeBucketMasks(*m_pShaders);
    tokenizer.GetToken(brace, sizeof(brace));
}

/** rmcDrawable::LoadSkeleton @ 0x8225C0A0 | size: 0xB4 */
void rmcDrawable::LoadSkeleton(const rmcTypeFileParser::Arguments& arguments) {
    m_pSkeleton = nullptr;
    char name[128];
    arguments.m_pTokenizer->GetToken(name, sizeof(name));
    if (_stricmp(name, "none") == 0) {
        return;
    }
    fiStreamBuf* const pStream = fiStreamBuf_OpenAll(&g_assetManager, name, "skel", false, true);
    if (pStream != nullptr) {
        m_pSkeleton = crSkeletonData_AllocateAndLoad(name, pStream);
        fiStreamBuf_Close(pStream);
    }
}

/** rmcDrawable::LoadEdges @ 0x8225C158 | size: 0xE0 */
void rmcDrawable::LoadEdges(const rmcTypeFileParser::Arguments& arguments) {
    rage::fiAsciiTokenizer& tokenizer = *arguments.m_pTokenizer;
    const bool isInBraces = fiAsciiTokenizer_CheckToken(&tokenizer, "{", true);
    char name[128];
    tokenizer.GetToken(name, sizeof(name));
    m_pEdges = nullptr;
    if (_stricmp(name, "none") != 0) {
        fiStreamBuf* const pStream = fiStreamBuf_OpenAll(&g_assetManager, name, "em", false, true);
        if (pStream != nullptr) {
            m_pEdges = grmEdgeModel::Create(pStream, name);
            fiStreamBuf_Close(pStream);
        }
    }
    if (isInBraces) {
        char brace[64];
        tokenizer.GetToken(brace, sizeof(brace));
    }
}

/** rmcDrawable::LoadBlendShapes @ 0x8225C238 | size: 0x130 */
void rmcDrawable::LoadBlendShapes(const rmcTypeFileParser::Arguments& arguments) {
    rage::fiAsciiTokenizer& tokenizer = *arguments.m_pTokenizer;
    char brace[64];
    tokenizer.GetToken(brace, sizeof(brace));
    grbBlendShape* const pShape = new grbBlendShape(tokenizer);
    const grmModel* const* const ppModel = &(*m_lodGroup.m_pLods[pShape->m_lod])[pShape->m_model];
    for (int i = 0; i < pShape->m_morphables.GetCount(); ++i) {
        grbMorphable* const pMorphable = pShape->m_morphables[i];
        if (pMorphable != nullptr) {
            pMorphable->CreateBuffers((*ppModel)->m_pGeometries[pMorphable->m_geometry].m_format);
        }
    }
    m_blendShapes.Append(16) = pShape;
    tokenizer.GetToken(brace, sizeof(brace));
}

// ── Visibility ───────────────────────────────────────────────────────────────────────────────────

/** rmcDrawable::GetBucketMask @ 0x82124168 | size: 0x50 */
uint32_t rmcDrawable::GetBucketMask(int lod) const {
    for (; lod < rmcLodGroup::kLodCount; ++lod) {
        if (m_lodGroup.m_bucketMasks[lod] != 0xFFFFFFFF) {
            return m_lodGroup.m_bucketMasks[lod];
        }
    }
    return 0xFFFFFFFF;
}

/** The second half of the two functions below. */
static int FindLod(const rmcLodGroup& group, const float* pCenter, const cameraViewport& viewport, uint8_t& lod,
                   float* pDistance) {
    float depth = 0.0f;
    const int visibility = viewport.IsSphereVisible(pCenter[0], pCenter[1], pCenter[2], group.m_radius, &depth);
    const float distance = depth - group.m_radius;
    lod = static_cast<uint8_t>(visibility != 0 ? group.GetLod(distance) : rmcLodGroup::kLodCount - 1);
    if (pDistance != nullptr) {
        *pDistance = -distance >= 0.0f ? 0.0f : distance;
    }
    return visibility;
}

/** rmcDrawable::IsVisible @ 0x8225C430 | size: 0xE0 */
int rmcDrawable::IsVisible(const cameraMatrix44& matrix, const cameraViewport& viewport, uint8_t& lod,
                           float* pDistance) const {
    const float center[4] = {m_lodGroup.m_center.x, m_lodGroup.m_center.y, m_lodGroup.m_center.z, 1.0f};
    float transformed[4];
    grcTransform(transformed, center, matrix);
    return FindLod(m_lodGroup, transformed, viewport, lod, pDistance);
}

/** rmcDrawable::IsVisible @ 0x8225C368 | size: 0xC8 */
int rmcDrawable::IsVisible(const cmMatrix34& matrix, const cameraViewport& viewport, uint8_t& lod,
                           float* pDistance) const {
    float transformed[3];
    TransformPoint3x4(transformed, &m_lodGroup.m_center.x, &matrix.m_aRows[0].x);
    return FindLod(m_lodGroup, transformed, viewport, lod, pDistance);
}

// ── Bone matrices ────────────────────────────────────────────────────────────────────────────────

/** Converts matrices for the vertex shaders. @ 0x8225C510 | size: 0x158 */
static void WriteBoneTransforms(rmcDrawable::BoneTransform* pTransforms, const cmMatrix34* pMatrices, int count) {
    for (int i = 0; i < count; ++i) {
        const cmMatrix34& matrix = pMatrices[i];
        float rotation[4] = {0.0f, 0.0f, 0.0f, 1.0f};
        if (std::isfinite(matrix.m_aRows[0].x)) {
            Quat_FromMatrix(rotation, &matrix.m_aRows[0].x);
        }
        const float lengthSquared = rotation[0] * rotation[0] + rotation[1] * rotation[1] +
                                    rotation[2] * rotation[2] + rotation[3] * rotation[3];
        const float scale = lengthSquared == 0.0f ? 0.0f : 1.0f / sqrtf(lengthSquared);
        for (int j = 0; j < 4; ++j) {
            pTransforms[i].m_rotation[j] = rotation[j] * scale;
        }
        pTransforms[i].m_translation[0] = matrix.m_aRows[3].x;
        pTransforms[i].m_translation[1] = matrix.m_aRows[3].y;
        pTransforms[i].m_translation[2] = matrix.m_aRows[3].z;
    }
    // Here the original writes the cache back, so that the GPU sees the data.
}

/** The data of a vertex buffer. */
static rmcDrawable::BoneTransform* GetBufferData(const D3DBuffer& buffer) {
    return reinterpret_cast<rmcDrawable::BoneTransform*>(static_cast<uintptr_t>(buffer.m_address & ~3u));
}

/** rmcDrawable::SetBoneMatrices @ 0x8225C668 | size: 0xB8 */
void rmcDrawable::SetBoneMatrices(const cmMatrix34* pMatrices, int count) {
    D3DBuffer* const pBuffer = m_pBoneBuffers[g_grcFrameCounter % static_cast<uint32_t>(g_grmMemExportFrameCount)];
    if (pBuffer == nullptr) {
        return;
    }
    if (count == -1) {
        count = m_pSkeleton->m_boneCount;
    }
    D3DDevice_SetStreamSource(g_pD3DDevice, kBoneStream, pBuffer, 0, sizeof(BoneTransform));
    if (m_boneFrame == g_grcFrameCounter && m_pBoneMatrices == pMatrices) {
        return;
    }
    m_boneFrame = g_grcFrameCounter;
    m_pBoneMatrices = pMatrices;
    WriteBoneTransforms(GetBufferData(*pBuffer), pMatrices, count);
}

/** rmcDrawable::SetPreviousBoneMatrices @ 0x8225C720 | size: 0xC0 */
void rmcDrawable::SetPreviousBoneMatrices(const cmMatrix34* pMatrices, int) {
    D3DBuffer* const pBuffer = m_pBoneBuffers[g_grcFrameCounter % static_cast<uint32_t>(g_grmMemExportFrameCount)];
    if (pBuffer == nullptr) {
        return;
    }
    const int count = m_pSkeleton->m_boneCount;
    D3DDevice_SetStreamSource(g_pD3DDevice, kBoneStream, pBuffer, 0, sizeof(BoneTransform));
    if (m_previousBoneFrame == g_grcFrameCounter && m_pPreviousBoneMatrices == pMatrices) {
        return;
    }
    m_previousBoneFrame = g_grcFrameCounter;
    m_pPreviousBoneMatrices = pMatrices;
    WriteBoneTransforms(GetBufferData(*pBuffer) + count, pMatrices, count);
}

// ── Drawing ──────────────────────────────────────────────────────────────────────────────────────

/** rmcDrawable::Draw @ 0x8225C7E0 | size: 0x54 */
void rmcDrawable::Draw(const cmMatrix34& matrix, uint32_t bucket, int lod, const rmcBoneBits* pVisibleBones) {
    SetBoneMatrices(&matrix, -1);
    m_lodGroup.Draw(*m_pShaders, &matrix, bucket, lod, pVisibleBones, false, 0);
}

/** The matrices for the models of a level: those of the pose or, for skinned meshes, those relative to the rest
 *  position. A macro because of the memory on the stack. */
#define GET_SKIN_MATRICES(skeleton, lod)                                                                       \
    (((*m_lodGroup.m_pLods[lod])[0]->m_flags & grmModel::kMeshIsSkinned) != 0                                  \
         ? CalcSkinMatrices(skeleton, __builtin_alloca(m_pSkeleton->m_boneCount * sizeof(cmMatrix34)))         \
         : reinterpret_cast<const cmMatrix34*>((skeleton).m_poseSlots[(skeleton).m_currentPose].m_matrices))

static const cmMatrix34* CalcSkinMatrices(const AnimSkeleton& skeleton, void* pBuffer) {
    AnimSkeleton_GetSkinMatrices(&skeleton, static_cast<float (*)[16]>(pBuffer));
    return static_cast<const cmMatrix34*>(pBuffer);
}

/** rmcDrawable::DrawSkinned @ 0x8225C838 | size: 0xD4 */
void rmcDrawable::DrawSkinned(const AnimSkeleton& skeleton, uint32_t bucket, int lod) {
    const cmMatrix34* const pMatrices = GET_SKIN_MATRICES(skeleton, lod);
    SetBoneMatrices(pMatrices, -1);
    m_lodGroup.Draw(*m_pShaders, pMatrices, bucket, lod, nullptr, false, 0);
}

/** rmcDrawable::DrawMemExport @ 0x8225C910 | size: 0xD8 */
void rmcDrawable::DrawMemExport(int pass, const AnimSkeleton& skeleton, uint32_t bucket, int lod) {
    const cmMatrix34* const pMatrices = GET_SKIN_MATRICES(skeleton, lod);
    SetBoneMatrices(pMatrices, -1);
    m_lodGroup.Draw(*m_pShaders, pMatrices, bucket, lod, nullptr, true, pass);
}
