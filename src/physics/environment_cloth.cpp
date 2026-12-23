/**
 * environment_cloth.cpp — loading of environmentCloth and the work of its controller.
 */

#include "environment_cloth.hpp"

#include "graphics/grc_vertex_buffer.hpp"
#include "ph_resource.hpp"
#include "rage/grmodel/grm_geometry.hpp"
#include "rage/grmodel/grm_model.hpp"
#include "rage/rmcore/rmc_drawable.hpp"

#include <cstring>
#include <math.h>
#include <new>

namespace rage {
void phVerletCloth_Place(phVerletCloth* cloth, const grcResourceMap* map);   // @ 0x8233EDD0
void* phInst_Construct(void* object);                                        // @ 0x822C8F70
void phArchetypePointer_ResourceConstruct(uint32_t* pointer);                // @ 0x823D8498
}
void phBoundRef_Construct(void* reference);                                  // @ 0x823D8108
/** Makes the normals and tangents again after the vertices have moved. */
void grmGeometry_ComputeNormals(grmGeometry* geometry);                      // @ 0x820EC9F0

extern uint32_t g_grmWriteFrame;                                             // @ 0x82606348

using rage::phVerletCloth;

namespace {

constexpr uint32_t kEnvironmentClothVtable = 0x82071C34;
constexpr uint32_t kControllerVtable       = 0x82071C40;
constexpr uint32_t kInstanceVtable         = 0x82071BAC;
constexpr uint32_t kBehaviorVtable         = 0x82079010;

/** Moves a pointer in the resource that is being loaded. Anywhere else it becomes null. */
bool PlacePointer(uint32_t* pointer) {
    if (!phResource_IsLoading(pointer)) {
        *pointer = 0;
        return false;
    }
    phResource_Fixup(pointer, grcResourceMap::GetCurrent());
    return *pointer != 0;
}

} // namespace

// ── Pointers in a resource ──────────────────────────────────────────────────
// Each is the constructor of a pointer in a file, which also places the object that it leads to.

/** @ 0x823D7E98 | size: 0x130 (was ke_7E98) */
void clothDrawablePointer_Place(uint32_t* pointer) {
    if (PlacePointer(pointer)) {
        new (phGuestPtr(*pointer)) rmcDrawable(*grcResourceMap::GetCurrent());
    }
}

/** @ 0x823D7FC8 | size: 0x140 (was ke_7FC8) */
void clothBehaviorPointer_Place(uint32_t* pointer) {
    if (PlacePointer(pointer)) {
        clothBehaviorLayout* const behavior = phGuestPtr<clothBehaviorLayout>(*pointer);
        behavior->m_pInstance = 0;
        behavior->m_pVtable   = kBehaviorVtable;
        snListNode_Init(&behavior->m_pCloth);
        behavior->m_instances = {};
        behavior->m_colliders = {};
    }
}

/** @ 0x823D8BA0 | size: 0x130 (was ke_8BA0) */
void clothPointer_Place(uint32_t* pointer) {
    if (PlacePointer(pointer)) {
        rage::phVerletCloth_Place(phGuestPtr<phVerletCloth>(*pointer), grcResourceMap::GetCurrent());
    }
}

/** @ 0x823D8228 | size: 0x130 (was ke_8228) */
void clothControllerPointer_Place(uint32_t* pointer) {
    if (PlacePointer(pointer)) {
        clothController_PlaceResource(phGuestPtr(*pointer), grcResourceMap::GetCurrent());
    }
}

/** @ 0x823D8358 | size: 0x140 (was ke_8358) */
void clothInstancePointer_Place(uint32_t* pointer) {
    if (PlacePointer(pointer)) {
        uint32_t* const instance = phGuestPtr<uint32_t>(*pointer);
        rage::phInst_Construct(instance);
        instance[0] = kInstanceVtable;
        snListNode_Init(&instance[0x50 / 4]);
    }
}

/** environmentCloth_PlaceResource @ 0x823D7E30 | size: 0x68 (was ke_7E30) */
void* environmentCloth_PlaceResource(void* self) {
    environmentClothLayout* const cloth = phLayout<environmentClothLayout>(self);
    cloth->m_pVtable = kEnvironmentClothVtable;
    clothDrawablePointer_Place(&cloth->m_pDrawable);
    clothBehaviorPointer_Place(&cloth->m_pBehavior);
    phBoundRef_Construct(&cloth->m_pBound);
    clothControllerPointer_Place(&cloth->m_pController);
    clothInstancePointer_Place(&cloth->m_pInstance);
    rage::phArchetypePointer_ResourceConstruct(&cloth->m_pArchetype);
    return self;
}

/** clothController_PlaceResource @ 0x823D87B8 | size: 0x158 (was ke_87B8) */
void clothController_PlaceResource(void* self, const rage::ResourceMap* map) {
    clothControllerLayout* const controller = phLayout<clothControllerLayout>(self);
    controller->m_pVtable = kControllerVtable;
    clothPointer_Place(&controller->m_pCloth);
    snListNode_Init(&controller->m_pDrawable);
    phResource_Fixup(&controller->m_pPointOfVertex, map);
    phResource_Fixup(&controller->m_pVertexOfPoint, map);
    phResource_Fixup(&controller->m_pPullOffsets, map);
    phResource_Fixup(&controller->m_pMaxDistances, map);
    phResource_Fixup(&controller->m_pPullFactors, map);
}

// ── clothController ─────────────────────────────────────────────────────────

static grmGeometry& GetGeometry(const clothControllerLayout* controller) {
    const rmcDrawable* const drawable = phGuestPtr<const rmcDrawable>(controller->m_pDrawable);
    return (*drawable->m_lodGroup.m_pLods[controller->m_lod])[controller->m_model]->m_pGeometries[controller->m_geometry];
}

static int GetFrame(const grmGeometry& geometry) {
    return geometry.m_bUsesFrames ? g_grmWriteFrame : 0;
}

static phVec4 ReadPosition(grcVertexBuffer& vertices, int index) {
    phVec4 position = {};
    if (vertices.m_bHas[grcFvf::kPosition]) {
        if (!vertices.m_bLocked) {
            vertices.Lock();
        }
        std::memcpy(&position, vertices.m_pLocked + vertices.m_stride * index, sizeof(position));
    }
    return position;
}

/**
 * clothController_PullBack @ 0x823D85B8 | size: 0x104 (was lvlTable_85B8_2hr)
 *
 * Moves the point of a vertex towards the edge of a sphere if it has left it. The further away it is, the smaller the
 * part of the way that it goes.
 */
void clothController_PullBack(const void* self, int vertex, phVec4* positions, const phVec4& center) {
    const clothControllerLayout* const controller = phLayout<clothControllerLayout>(self);
    phVec4& position        = positions[phGuestPtr<const int32_t>(controller->m_pPointOfVertex)[vertex]];
    const phVec4 offset     = position - center;
    const float maxDistance = phGuestPtr<const phVec4>(controller->m_pMaxDistances)[vertex].x;
    if (phDot3(offset, offset) - maxDistance * maxDistance < 0.0f) {
        return;
    }
    const phVec4 excess = position - (center + phNormalize3(offset) * maxDistance);
    const float pull    = phGuestPtr<const phVec4>(controller->m_pPullFactors)[vertex].x / sqrtf(phDot3(excess, excess)) +
                       phGuestPtr<const phVec4>(controller->m_pPullOffsets)[vertex].x;
    position = position - excess * (pull < 1.0f ? pull : 1.0f);
}

/** clothController_MoveFixedPoints @ 0x823D8A20 | size: 0x180 (was lvlTable_8A20_h) */
void clothController_MoveFixedPoints(void* self) {
    const clothControllerLayout* const controller = phLayout<clothControllerLayout>(self);
    const grmGeometry& geometry = GetGeometry(controller);
    grcVertexBuffer& vertices   = *geometry.m_pBuffers->m_pVertices[GetFrame(geometry)];
    const phVerletCloth* cloth  = phGuestPtr<const phVerletCloth>(controller->m_pCloth);
    const int32_t* const vertexOfPoint = phGuestPtr<const int32_t>(controller->m_pVertexOfPoint);

    for (int i = 0; i < controller->m_fixedVertexCount; ++i) {
        const phVec4 position = ReadPosition(vertices, vertexOfPoint[i]);
        phGuestPtr<phVec4>(cloth->m_pLastPositions)[i] = position;
        phGuestPtr<phVec4>(cloth->m_pPositions)[i]     = position;
    }

    if (controller->m_limitsDistance) {
        const int32_t* const pointOfVertex = phGuestPtr<const int32_t>(controller->m_pPointOfVertex);
        const phVec4* const startPositions = phGuestPtr<const phVec4>(cloth->m_pStartPositions);
        for (int i = controller->m_fixedVertexCount; i < vertices.m_count; ++i) {
            clothController_PullBack(self, i, phGuestPtr<phVec4>(cloth->m_pPositions), startPositions[pointOfVertex[i]]);
        }
    }
    vertices.Unlock();
}

/** clothController_UpdateVertices @ 0x823D8910 | size: 0x110 (was grc_8910) */
void clothController_UpdateVertices(void* self) {
    const clothControllerLayout* const controller = phLayout<clothControllerLayout>(self);
    grmGeometry& geometry       = GetGeometry(controller);
    grcVertexBuffer& vertices   = *geometry.m_pBuffers->m_pVertices[GetFrame(geometry)];
    const phVerletCloth* cloth  = phGuestPtr<const phVerletCloth>(controller->m_pCloth);
    const int32_t* const pointOfVertex = phGuestPtr<const int32_t>(controller->m_pPointOfVertex);

    for (int i = 0; i < vertices.m_count; ++i) {
        if (pointOfVertex[i] != -1) {
            alignas(16) const phVec4 position = phGuestPtr<const phVec4>(cloth->m_pPositions)[pointOfVertex[i]];
            vertices.SetPosition(i, &position.x);
        }
    }
    grmGeometry_ComputeNormals(&geometry);
    vertices.Unlock();
    geometry.m_pBuffers->m_pIndices[GetFrame(geometry)]->Unlock();
}
