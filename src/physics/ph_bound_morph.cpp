/**
 * ph_bound_morph.cpp — rage::phMorphGeometry (vtable 0x820650F4): a collision mesh whose vertices are a mix of the
 * vertices of other meshes
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "ph_archetype_internal.hpp"
#include "ph_bound_layout.hpp"
#include "ph_heap.hpp"
#include "ph_resource.hpp"
#include "ph_tokenizer.hpp"

extern "C" void rage_free(void* block);                 // @ 0x820C00C0
extern "C" int  _stricmp(const char* a, const char* b);  // @ 0x82433A40
void* rage_DynamicCast(void* object, int offset, void* fromType, void* toType,
                       int isReference);                    // @ 0x82430978  __RTDynamicCast
void* phBound_LoadFile(const char* name);               // @ 0x8228C3C0
void* phBound_LoadFromTokenizer(void* tokenizer);       // @ 0x8228CA78
void* phBoundGeometryIntermediate_Constructor(void* self, void* resource);  // @ 0x82291310
void  phBoundGeometry_Copy(void* self, const void* other);                  // @ 0x822941D0
namespace rage { void phBoundGeometry_Destruct(void* self); }               // @ 0x82291058

extern uint8_t g_type_phBound[];          // @ 0x825D2C78  type descriptors
extern uint8_t g_type_phBoundGeometry[];  // @ 0x825DE1A4

namespace {

const uint32_t kMorphVtable = 0x820650F4;
const uint32_t kTaperedCapsuleVtable = 0x82064FBC;

struct phMorphGeometryLayout : phBoundGeometryLayout {
    uint32_t m_pTargets;             // +0xB0  phBoundGeometryLayout**, all with the same vertices
    uint32_t m_pWeights;             // +0xB4  float[], one for each target
    uint32_t m_pDifferences;         // +0xB8  phVec4[], one for each target; only used when loading
    uint16_t m_targetCount;          // +0xBC
    uint8_t  m_unkBE[2];             // +0xBE
    uint32_t m_pMovingVertices;      // +0xC0  int32_t[], those that differ between the targets
    int32_t  m_movingVertexCount;    // +0xC4
    uint8_t  m_unkC8[8];             // +0xC8
};
static_assert(sizeof(phMorphGeometryLayout) == 0xD0, "phMorphGeometryLayout");

phBoundGeometryLayout* GetTarget(const phMorphGeometryLayout* bound, int index) {
    return phGuestPtr<phBoundGeometryLayout>(phGuestPtr<const uint32_t>(bound->m_pTargets)[index]);
}

const phVec4& TargetVertex(const phMorphGeometryLayout* bound, int target, int vertex) {
    return phGuestPtr<const phVec4>(GetTarget(bound, target)->m_pVertices)[vertex];
}

/** Bytes for `count` 32-bit values; as many as possible if they do not fit. */
uint32_t WordArraySize(uint32_t count) {
    return count > 0x3FFFFFFF ? 0xFFFFFFFF : count * 4;
}

} // namespace

// =============================================================================
// Construction
// =============================================================================

/** Makes a bound from the name of its type in a file, or returns null for other names. @ 0x82345D08 | size: 0x84 */
void* phMorphGeometry_CreateByName(const char* typeName) {
    if (_stricmp(typeName, "MORPHGEOMETRY") != 0) {
        return nullptr;
    }
    void* memory = rage_Alloc(sizeof(phMorphGeometryLayout));
    if (memory == nullptr) {
        return nullptr;
    }
    // The other fields of this class stay as they are.
    phMorphGeometryLayout* bound = static_cast<phMorphGeometryLayout*>(phBoundGeometry_Constructor(memory));
    bound->m_pTargets = 0;
    bound->m_pVtable = kMorphVtable;
    bound->m_centroidOffset = {};
    bound->m_type = PH_BOUND_MORPH_GEOMETRY;
    return bound;
}

/** Constructor for a bound in a resource. @ 0x823462F8 | size: 0x108 */
void phMorphGeometry_ResourceConstruct(void* self, const grcResourceMap* map) {
    phMorphGeometryLayout* bound = static_cast<phMorphGeometryLayout*>(self);
    phBoundGeometryIntermediate_Constructor(bound, const_cast<grcResourceMap*>(map));
    bound->m_pVtable = kMorphVtable;
    phResource_Fixup(&bound->m_pTargets, map);
    phResource_Fixup(&bound->m_pMovingVertices, map);
    for (int i = 0; i < bound->m_targetCount; i++) {
        uint32_t* target = phGuestPtr<uint32_t>(bound->m_pTargets) + i;
        phResource_Fixup(target, map);
        if (*target != 0) {
            phBoundGeometryIntermediate_Constructor(phGuestPtr<void>(*target), const_cast<grcResourceMap*>(map));
        }
    }
}

/** Constructs a bound of one of the two optional types in a resource. False for others. @ 0x82345C88 | size: 0x7C */
bool phOptionalBound_ResourceConstruct(void* self, const grcResourceMap* map) {
    phBoundLayout* bound = static_cast<phBoundLayout*>(self);
    if (bound->m_type == PH_BOUND_MORPH_GEOMETRY) {
        phMorphGeometry_ResourceConstruct(bound, map);
        return true;
    }
    if (bound->m_type == PH_BOUND_TAPERED_CAPSULE) {
        bound->m_pVtable = kTaperedCapsuleVtable;
        nop_8240E6D0(
            "tapered capsules don't have a full implementation, use only if you know what you are doing");
        return true;
    }
    return false;
}

/** @ 0x82345B80 | size: 0x108. The weights and the differences are not freed. */
void phMorphGeometry_Destruct(void* self) {
    phMorphGeometryLayout* bound = static_cast<phMorphGeometryLayout*>(self);
    bound->m_pVtable = kMorphVtable;
    if (bound->m_pTargets != 0) {
        for (int i = 0; i < bound->m_targetCount; i++) {
            if (GetTarget(bound, i) != nullptr) {
                phBound_Release(GetTarget(bound, i), 1);
            }
            phGuestPtr<uint32_t>(bound->m_pTargets)[i] = 0;
        }
    }
    if (bound->m_pMovingVertices != 0) {
        phHeap_Free(bound->m_pMovingVertices);
    }
    if (bound->m_pTargets != 0) {
        phHeap_Free(bound->m_pTargets);
    }
    rage::phBoundGeometry_Destruct(bound);
}

/** Slot 0 @ 0x82345A48 | size: 0x50 */
void* phMorphGeometry_Delete(void* self, uint32_t flags) {
    phMorphGeometry_Destruct(self);
    if ((flags & 1) != 0) {
        rage_free(self);
    }
    return self;
}

// =============================================================================
// Loading
// =============================================================================

/** Makes the arrays with one element for each target. @ 0x82345A98 | size: 0xE8 */
void phMorphGeometry_AllocateTargets(void* self, int count) {
    phMorphGeometryLayout* bound = static_cast<phMorphGeometryLayout*>(self);
    bound->m_targetCount = static_cast<uint16_t>(count);
    bound->m_pTargets = phHeap_Allocate(bound->m_targetCount * sizeof(uint32_t));
    bound->m_pWeights = phHeap_Allocate(bound->m_targetCount * sizeof(float));
    bound->m_pDifferences = phHeap_Allocate(bound->m_targetCount * sizeof(phVec4));
    memset(phGuestPtr<void>(bound->m_pTargets), 0, bound->m_targetCount * sizeof(uint32_t));
    memset(phGuestPtr<void>(bound->m_pWeights), 0, bound->m_targetCount * sizeof(float));
}

/** Lists the vertices that move and copies the mesh `shape`. @ 0x82345FD8 | size: 0x218 */
void phMorphGeometry_SetShape(void* self, const void* shape) {
    phMorphGeometryLayout* bound = static_cast<phMorphGeometryLayout*>(self);
    const uint32_t list = phHeap_Allocate(WordArraySize(GetTarget(bound, 0)->m_vertexCount));
    bound->m_movingVertexCount = 0;
    for (int vertex = 0; vertex < static_cast<int>(GetTarget(bound, 0)->m_vertexCount); vertex++) {
        bool moves = false;
        phVec4* differences = phGuestPtr<phVec4>(bound->m_pDifferences);
        for (int i = 0; i < bound->m_targetCount; i++) {
            // The first element is used again for each target.
            differences[0] = TargetVertex(bound, 0, vertex);
            differences[i] = TargetVertex(bound, i, vertex);
            differences[0] = differences[0] - differences[i];
            if (!moves) {
                moves = phDot3(differences[0], differences[0]) > 0.0001f;
            }
        }
        if (moves) {
            phGuestPtr<int32_t>(list)[bound->m_movingVertexCount] = vertex;
            bound->m_movingVertexCount++;
        }
    }

    bound->m_pMovingVertices = phHeap_Allocate(WordArraySize(bound->m_movingVertexCount));
    memcpy(phGuestPtr<void>(bound->m_pMovingVertices), phGuestPtr<void>(list),
           bound->m_movingVertexCount * sizeof(int32_t));
    if (list != 0) {
        phHeap_Free(list);
    }
    phBoundGeometry_Copy(bound, shape);
    bound->m_type = PH_BOUND_MORPH_GEOMETRY;
}

/**
 * Slot 36 @ 0x82345D90 | size: 0x248
 * The file has the number of targets, optional vectors, and for each target its index and a file name or the bound.
 */
bool phMorphGeometry_Load(void* self, void* tokenizer) {
    phMorphGeometryLayout* bound = static_cast<phMorphGeometryLayout*>(self);
    char token[0x40];
    char fileName[0x80];
    phVec4 vector;

    token[0] = '\0';
    phTokenizer_GetToken(tokenizer, token, sizeof(token));
    phMorphGeometry_AllocateTargets(bound, phTokenizer_GetInt(tokenizer));
    if (fiAsciiTokenizer_CheckToken(tokenizer, "centroid:", true)) {
        phTokenizer_GetVector3(tokenizer, &vector.x);
        phGuestVCall<6>(bound, &vector);
    }
    if (fiAsciiTokenizer_CheckToken(tokenizer, "cg:", true)) {
        phTokenizer_GetVector3(tokenizer, &vector.x);
        bound->m_cgOffset = vector;
        bound->m_hasCGOffset = 1;
    }

    void* target = nullptr;
    for (int i = 0; i < bound->m_targetCount; i++) {
        token[0] = '\0';
        phTokenizer_GetToken(tokenizer, token, sizeof(token));
        const int index = phTokenizer_GetInt(tokenizer);
        if (fiAsciiTokenizer_CheckToken(tokenizer, "name:", true)) {
            phTokenizer_GetToken(tokenizer, fileName, sizeof(fileName));
            target = phBound_LoadFile(fileName);
        } else {
            target = phBound_LoadFromTokenizer(tokenizer);
        }
        target = rage_DynamicCast(target, 0, g_type_phBound, g_type_phBoundGeometry, 0);
        if (target != nullptr && g_phBoundRefCounting != 0) {
            phLayout<phBoundLayout>(target)->m_refCount++;
        }
        uint32_t* place = phGuestPtr<uint32_t>(bound->m_pTargets) + index;
        if (*place != 0) {
            phBound_Release(phGuestPtr<void>(*place), 1);
        }
        phGuestPtr<uint32_t>(bound->m_pTargets)[index] = phGuestAddress(target);
    }

    // The mesh starts as the target that came last in the file.
    phMorphGeometry_SetShape(bound, target);
    phGuestVCall<37>(bound);
    return true;
}

// =============================================================================
// Use
// =============================================================================

/** Mixes the targets by their weights and updates the polygons. @ 0x823461F0 | size: 0x108 */
void phMorphGeometry_Update(void* self) {
    phMorphGeometryLayout* bound = static_cast<phMorphGeometryLayout*>(self);
    const float* weights = phGuestPtr<const float>(bound->m_pWeights);
    for (int i = 0; i < bound->m_movingVertexCount; i++) {
        const int vertex = phGuestPtr<const int32_t>(bound->m_pMovingVertices)[i];
        phVec4 position = {};
        for (int target = 0; target < bound->m_targetCount; target++) {
            position = position + TargetVertex(bound, target, vertex) * weights[target];
        }
        phGuestPtr<phVec4>(bound->m_pVertices)[vertex] = position;
    }
    for (int i = 0; i < static_cast<int>(bound->m_polygonCount); i++) {
        phPolygon_ComputeNormalAndArea(phGuestPtr<phPolygonLayout>(bound->m_pPolygons) + i,
                                       phGuestPtr<const phVec4>(bound->m_pVertices));
    }
}
