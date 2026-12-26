/**
 * grm_model.cpp — Models: geometry and which shader draws which part
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage/debug_log.h"
#include "rage/grmodel/grm_model.hpp"

#include <cfloat>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <new>

#include "game/camera/camera_viewport.hpp"
#include "graphics/grc_texture.hpp"
#include "rage/grmodel/grm_shader.hpp"
#include "rage/grmodel/grm_shader_group.hpp"
#include "rage/memory/alternate_allocator.hpp"
#include "rage/mesh/msh_mesh.hpp"
#include "rage/sys_param.hpp"
#include "platform/resource_arrays.hpp"

extern void* g_pHudOverlay;                               // @ 0x825EBAA0  the current cameraViewport

bool grmModel::s_createsSpheres = false;
grmModelFactory* grmModelFactory::s_pInstance = nullptr;
grmShaderSorter* grmShaderSorter::s_pActive = nullptr;

// What encloses all models that were made from meshes.
float g_grmBoundsMin[3] = {FLT_MAX, FLT_MAX, FLT_MAX};       // @ 0x825CA040
float g_grmBoundsMax[3] = {-FLT_MAX, -FLT_MAX, -FLT_MAX};    // @ 0x825CA050

sysParam PARAM_nomergemtl("nomergemtl");    // @ 0x825CA014  keep materials of a mesh that are the same

/** Called with every mesh after a model was made from it. */
struct grmMeshCallback {
    void* m_pContext;                                                           // +0x00
    /** Returns whether the mesh can be deleted. */
    bool (*m_pFunction)(void* pContext, mshMesh* pMesh, const char* pName);    // +0x04
};
grmMeshCallback g_grmMeshCallback = {};    // @ 0x82607A54

// ── grmModel ─────────────────────────────────────────────────────────────────────────────────────

grmModel::grmModel(const grcResourceMap& map) {
    m_flags |= kIsInResource;
    map.Fixup(m_pShaderIndices);
}

inline grmShader* grmModel::GetShader(const grmShaderGroup& group, int geometry) const {
    return group.GetShader(m_pShaderIndices[geometry]);
}

/** The bucket of what draws a part. Unlike the override shader, a hidden shader of the model is not in the first one. */
static inline uint32_t GetDrawBucket(const grmShader* pShader) {
    return g_pGrmOverrideShader != nullptr ? pShader->GetBucket()
                                           : pShader->m_flags >> grmShader::kBucketShift & grmShader::kBucketMask;
}

inline bool grmModel::RestoresStates(const grmShaderGroup& group, const grmShader* pShader, int geometry,
                                     bool isNextHidden) const {
    const int next = geometry + 1;
    const bool isNextSame =
        g_pGrmOverrideShader != nullptr ||
        (next < m_geometryCount && pShader->m_template == GetShader(group, next)->m_template && !isNextHidden);
    return next == m_geometryCount || !isNextSame;
}

/** grmModel::Draw @ 0x820F19C8 | size: 0x238 */
void grmModel::Draw(const grmShaderGroup& group, uint32_t bucket, int unused) const {
    enum { kOutside = 0, kInside = 2 };

    grmShaderSorter* const pSorter = grmShaderSorter::s_pActive;
    const auto test = [this](int sphere) {
        return static_cast<const cameraViewport*>(g_pHudOverlay)
            ->TestSphere(reinterpret_cast<const float(&)[4]>(m_pSpheres[sphere]));
    };

    int visibility = kInside;
    if (m_pSpheres != nullptr) {
        visibility = test(0);
        if (visibility == kOutside) {
            return;
        }
        if (m_geometryCount == 1) {
            visibility = kInside;
        }
    }

    bool isNextHidden = false;
    if (visibility != kInside) {
        isNextHidden = test(1) == kOutside;
    }
    for (int i = 0; i < m_geometryCount; ++i) {
        const bool isHidden = isNextHidden;
        if (visibility != kInside) {
            if (i + 1 < m_geometryCount) {
                isNextHidden = test(i + 2) == kOutside;
            }
            if (isHidden) {
                continue;
            }
        }
        grmShader* const pShader = g_pGrmOverrideShader != nullptr ? g_pGrmOverrideShader : GetShader(group, i);
        if (GetDrawBucket(pShader) != bucket) {
            continue;
        }
        if (pSorter != nullptr) {
            pSorter->Add(pShader, this, i);
        } else {
            pShader->Draw(*this, i, unused, RestoresStates(group, pShader, i, isNextHidden));
        }
    }
}

/** grmModel::DrawSkinned @ 0x820F1C00 | size: 0x17C */
void grmModel::DrawSkinned(const grmShaderGroup& group, const grmMatrixSet* pMatrices, int matrixCount,
                           uint32_t bucket, int unused) const {
    for (int i = 0; i < m_geometryCount; ++i) {
        grmShader* const pShader = g_pGrmOverrideShader != nullptr ? g_pGrmOverrideShader : GetShader(group, i);
        if (GetDrawBucket(pShader) != bucket) {
            continue;
        }
        if (grmShaderSorter::s_pActive != nullptr) {
            grmShaderSorter::s_pActive->Add(pShader, this, i);
        } else {
            pShader->DrawSkinned(*this, i, pMatrices, matrixCount, unused, RestoresStates(group, pShader, i, false));
        }
    }
}

/** grmModel::DrawMemExport @ 0x820F1D80 | size: 0x158 */
void grmModel::DrawMemExport(int pass, const grmShaderGroup& group, const grmMatrixSet* pMatrices, int matrixCount,
                             uint32_t bucket, int unused) const {
    for (int i = 0; i < m_geometryCount; ++i) {
        grmShader* const pShader = g_pGrmOverrideShader != nullptr ? g_pGrmOverrideShader : GetShader(group, i);
        if (GetDrawBucket(pShader) == bucket) {
            pShader->DrawMemExport(pass, *this, i, pMatrices, matrixCount, unused,
                                   RestoresStates(group, pShader, i, false));
        }
    }
}

// ── grmModelGeom ─────────────────────────────────────────────────────────────────────────────────

/** grmModelGeom::grmModelGeom @ 0x820F1ED8 | size: 0x150 */
grmModelGeom::grmModelGeom(const grcResourceMap& map) : grmModel(map) {
    map.Fixup(m_pGeometries);
    for (int i = 0; i < m_geometryCount; ++i) {
        new (&m_pGeometries[i]) grmGeometry(map);
    }
    map.Fixup(m_pSpheres);
}

/** grmModelGeom::~grmModelGeom @ 0x820F0F38 | size: 0xEC */
grmModelGeom::~grmModelGeom() {
    hostResource_DeleteArray(m_pGeometries, m_geometryCount);
    if (m_pSpheres != nullptr) {
        rage_free(m_pSpheres);
    }
}

namespace {
/** An axis-aligned box that grows. */
struct Box {
    float m_min[3] = {FLT_MAX, FLT_MAX, FLT_MAX};
    float m_max[3] = {-FLT_MAX, -FLT_MAX, -FLT_MAX};

    void Add(const float* pMin, const float* pMax) {
        for (int i = 0; i < 3; ++i) {
            m_min[i] = m_min[i] >= pMin[i] ? pMin[i] : m_min[i];
            m_max[i] = m_max[i] >= pMax[i] ? m_max[i] : pMax[i];
        }
    }
    /** The sphere through the corners. */
    void GetSphere(grcVector4& sphere) const {
        const float x = m_min[0] - m_max[0];
        const float y = m_min[1] - m_max[1];
        const float z = m_min[2] - m_max[2];
        sphere.x = (m_max[0] + m_min[0]) * 0.5f;
        sphere.y = (m_max[1] + m_min[1]) * 0.5f;
        sphere.z = (m_max[2] + m_min[2]) * 0.5f;
        sphere.w = sqrtf(x * x + y * y + z * z) * 0.5f;
    }
};
}  // namespace

/** grmModelGeom::Build @ 0x820F1348 | size: 0x668 */
void grmModelGeom::Build(const mshMesh& mesh, mshBounds* pBounds, bool isMemExport, const grcFvf* pExportFormat) {
    const int count = mesh.m_materials.m_count;
    m_geometryCount = static_cast<uint16_t>(count);
    m_pShaderIndices = new uint16_t[count];
    m_pGeometries = new grmGeometry[count];
    m_boneCount = static_cast<uint8_t>(mesh.m_offsets.m_count);
    m_bMemExport = isMemExport;
    m_padding[0] = m_padding[1] = m_padding[2] = 0;
    m_bSkinned = m_boneCount != 0 && !isMemExport;
    m_flags = mesh.m_bSkinned ? kMeshIsSkinned : 0;
    if (!mesh.m_bSkinned && s_createsSpheres) {
        m_pSpheres = new grcVector4[count > 1 ? count + 1 : 1];
    }
    if (pBounds != nullptr) {
        for (int i = 0; i < 4; ++i) {
            pBounds->m_boxMatrix[i] = mesh.m_boxMatrix[i];
        }
        pBounds->m_boxSize = mesh.m_boxSize;
        pBounds->m_sphere = mesh.m_sphere;
    }

    Box box;
    for (int i = 0; i < mesh.m_materials.m_count; ++i) {
        const mshArray<grcMeshVertex>& vertices = mesh.m_materials[i].m_vertices;
        Box part;
        for (int j = 0; j < vertices.m_count; ++j) {
            part.Add(vertices[j].m_position, vertices[j].m_position);
        }
        if (m_pSpheres != nullptr && m_geometryCount > 1) {
            part.GetSphere(m_pSpheres[i + 1]);
        }
        box.Add(part.m_min, part.m_max);
    }
    for (int i = 0; i < 3; ++i) {
        g_grmBoundsMin[i] = g_grmBoundsMin[i] >= box.m_min[i] ? box.m_min[i] : g_grmBoundsMin[i];
        g_grmBoundsMax[i] = g_grmBoundsMax[i] >= box.m_max[i] ? g_grmBoundsMax[i] : box.m_max[i];
    }
    if (m_pSpheres != nullptr) {
        box.GetSphere(m_pSpheres[0]);
    }

    for (int i = 0; i < count; ++i) {
        const mshMaterial& material = mesh.m_materials[i];
        const char* const pName = material.m_name.m_pText;
        m_pShaderIndices[i] = static_cast<uint16_t>(atoi(*pName == '#' ? pName + 1 : pName));
        m_pGeometries[i].Build(material, mesh.m_offsets.m_count, i, 0, isMemExport, pExportFormat);
    }
}

/** grmModelGeom::Load @ 0x820F1028 | size: 0x2B8 */
grmModel* grmModelGeom::Load(const char* pName, uint8_t bone, mshBounds* pBounds, bool isMemExport,
                             const grcFvf* pExportFormat) {
    mshMesh* pMesh;
    bool isLoaded;
    {
        AlternateAllocatorScope alternateAllocator;
        pMesh = new mshMesh;
        isLoaded = mshLoadMesh(pName, *pMesh);
        if (!PARAM_nomergemtl.IsSet() && pMesh->m_materials.m_count > 1) {
            rage_DebugLog("Attempting to merge %d materials in %s", pMesh->m_materials.m_count, pName);
            const int count = pMesh->m_materials.m_count;
            pMesh->MergeSameMaterials();
            if (count != pMesh->m_materials.m_count) {
                rage_DebugLog("[MergeSameMaterials on '%s' reduced count from %d to %d]", pName, count,
                              pMesh->m_materials.m_count);
            }
        }
    }

    grmModel* pModel = nullptr;
    if (isLoaded) {
        pModel = new grmModelGeom;
        pModel->Build(*pMesh, pBounds, isMemExport, pExportFormat);
        pModel->m_bone = bone;
    }

    AlternateAllocatorScope alternateAllocator;
    if (g_grmMeshCallback.m_pFunction == nullptr ||
        g_grmMeshCallback.m_pFunction(g_grmMeshCallback.m_pContext, pMesh, pName)) {
        delete pMesh;
    }
    return pModel;
}

// ── grmModelFactory ──────────────────────────────────────────────────────────────────────────────

/** grmModelFactory::~grmModelFactory @ 0x820F3CA0 | size: 0x70 */
grmModelFactory::~grmModelFactory() {
    if (s_pInstance == this) {
        s_pInstance = nullptr;
        if (grmHasDeclarations()) {
            rage_DebugLog("grmModelFactory::sm_DeclMap not properly cleaned out?");
        }
        grmClearDeclarations();
    }
}

/** grmModelFactory::Create @ 0x820F3D10 | size: 0x18 */
grmModel* grmModelFactory::Create(const char* pName, uint8_t bone, mshBounds* pBounds, bool isMemExport,
                                  const grcFvf* pExportFormat) {
    return grmModelGeom::Load(pName, bone, pBounds, isMemExport, pExportFormat);
}

/** grmModelFactory::Place @ 0x820F4CF0 | size: 0x48 */
void grmModelFactory::Place(const grcResourceMap& map, grmModel*& pModel) {
    if (pModel != nullptr) {
        map.Fixup(pModel);
        if (pModel != nullptr) {
            new (pModel) grmModelGeom(map);
        }
    }
}

// ── grmShaderSorter ──────────────────────────────────────────────────────────────────────────────

/** grmShaderSorter::Add @ 0x820F0AA0 | size: 0xB0 */
void grmShaderSorter::Add(grmShader* pShader, const grmModel* pModel, int geometry) {
    if (pShader->m_sorterIndex == 0) {
        pShader->m_sorterIndex = m_shaders.GetCount();
        m_shaders.Append() = {pShader, 0, 0};
    }
    Shader& shader = m_shaders[pShader->m_sorterIndex];
    const uint16_t part = static_cast<uint16_t>(m_parts.GetCount());
    if (shader.m_last != 0) {
        m_parts[shader.m_last].m_next = part;
    }
    shader.m_last = part;
    if (shader.m_first == 0) {
        shader.m_first = part;
    }
    m_parts.Append() = {pModel, static_cast<uint16_t>(geometry), 0};
}

/** grmShaderSorter::Draw @ 0x820F0B50 | size: 0x250 */
void grmShaderSorter::Draw() {
    const int count = m_shaders.GetCount();
    for (int i = 1; i < count; ++i) {
        const grmShader* const pFirst = m_shaders[i].m_pShader;
        if (pFirst->m_sorterIndex == 0) {
            continue;
        }
        // This one, and all others with the same effect.
        for (int j = i; j < count; ++j) {
            grmShader* const pShader = m_shaders[j].m_pShader;
            if (strcmp(pShader->m_effect.m_pName, pFirst->m_effect.m_pName) != 0) {
                continue;
            }
            pShader->m_sorterIndex = 0;
            const bool isSkinned = m_parts[m_shaders[j].m_first].m_pModel->m_bSkinned;
            const int passCount = pShader->BeginDraw(isSkinned ? grmdtDrawSkinned : grmdtDraw, true, 0);
            for (int pass = 0; pass < passCount; ++pass) {
                pShader->Bind(pass);
                for (int part = m_shaders[j].m_first; part != 0; part = m_parts[part].m_next) {
                    m_parts[part].m_pModel->Draw(m_parts[part].m_geometry);
                }
                pShader->UnBind();
            }
            pShader->EndDraw();
        }
    }
    m_shaders.Resize(1);
    m_parts.Resize(1);
}
