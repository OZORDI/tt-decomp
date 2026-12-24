/**
 * ph_bound_morph.cpp — rage::phMorphGeometry: a collision mesh whose vertices are a mix of the vertices of other meshes
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "ph_bound_morph.hpp"

#include "ph_archetype_internal.hpp"
#include "ph_heap.hpp"
#include "ph_tokenizer.hpp"

extern "C" int _stricmp(const char* a, const char* b);  // @ 0x82433A40

/** Bytes for `count` 32-bit values; as many as possible if they do not fit. */
static uint32_t WordArraySize(uint32_t count) {
    return count > 0x3FFFFFFF ? 0xFFFFFFFF : count * 4;
}

static const phVec4& TargetVertex(const phMorphGeometry* bound, int target, int vertex) {
    return phGuestPtr<const phVec4>(bound->GetTarget(target)->m_pVertices)[vertex];
}

// =============================================================================
// Construction
// =============================================================================

phMorphGeometry::phMorphGeometry() : m_pTargets(0) {
    m_centroidOffset = {};
    m_type = PH_BOUND_MORPH_GEOMETRY;
}

/** Makes a bound from the name of its type in a file, or returns null for other names. @ 0x82345D08 | size: 0x84 */
void* phMorphGeometry_CreateByName(const char* typeName) {
    return _stricmp(typeName, "MORPHGEOMETRY") == 0 ? new phMorphGeometry : nullptr;
}

/** @ 0x823462F8 | size: 0x108 */
phMorphGeometry::phMorphGeometry(const rage::ResourceMap& map) : phBoundGeometry(map) {
    rage::Relocate(m_pTargets, map);
    rage::Relocate(m_pMovingVertices, map);
    for (int i = 0; i < m_targetCount; i++) {
        rage::Relocate(phGuestPtr<uint32_t>(m_pTargets)[i], map);
        if (GetTarget(i) != nullptr) {
            new (GetTarget(i)) phBoundGeometry(map);
        }
    }
}

/** Constructs a bound of one of the two optional types in a resource. False for others. @ 0x82345C88 | size: 0x7C */
bool phOptionalBound_ResourceConstruct(void* object, const rage::ResourceMap* map) {
    phBound* bound = static_cast<phBound*>(object);
    if (bound->m_type == PH_BOUND_MORPH_GEOMETRY) {
        new (bound) phMorphGeometry(*map);
        return true;
    }
    if (bound->m_type == PH_BOUND_TAPERED_CAPSULE) {
        new (bound) phBoundTaperedCapsule(*map);
        rage_DebugLog(
            "tapered capsules don't have a full implementation, use only if you know what you are doing");
        return true;
    }
    return false;
}

/** @ 0x82345B80 | size: 0x108. The deleting destructor is @ 0x82345A48 | size: 0x50. */
phMorphGeometry::~phMorphGeometry() {
    if (m_pTargets != 0) {
        for (int i = 0; i < m_targetCount; i++) {
            if (GetTarget(i) != nullptr) {
                GetTarget(i)->Release(true);
            }
            phGuestPtr<uint32_t>(m_pTargets)[i] = 0;
        }
    }
    if (m_pMovingVertices != 0) {
        phHeap_Free(m_pMovingVertices);
    }
    if (m_pTargets != 0) {
        phHeap_Free(m_pTargets);
    }
}

// =============================================================================
// Loading
// =============================================================================

/** @ 0x82345A98 | size: 0xE8 */
void phMorphGeometry::AllocateTargets(int count) {
    m_targetCount = static_cast<uint16_t>(count);
    m_pTargets = phHeap_Allocate(m_targetCount * sizeof(uint32_t));
    m_pWeights = phHeap_Allocate(m_targetCount * sizeof(float));
    m_pDifferences = phHeap_Allocate(m_targetCount * sizeof(phVec4));
    memset(phGuestPtr<void>(m_pTargets), 0, m_targetCount * sizeof(uint32_t));
    memset(phGuestPtr<void>(m_pWeights), 0, m_targetCount * sizeof(float));
}

/** @ 0x82345FD8 | size: 0x218 */
void phMorphGeometry::SetShape(const phBoundGeometry* shape) {
    const uint32_t list = phHeap_Allocate(WordArraySize(GetTarget(0)->m_vertexCount));
    m_movingVertexCount = 0;
    for (int vertex = 0; vertex < static_cast<int>(GetTarget(0)->m_vertexCount); vertex++) {
        bool moves = false;
        phVec4* differences = phGuestPtr<phVec4>(m_pDifferences);
        for (int i = 0; i < m_targetCount; i++) {
            // The first element is used again for each target.
            differences[0] = TargetVertex(this, 0, vertex);
            differences[i] = TargetVertex(this, i, vertex);
            differences[0] = differences[0] - differences[i];
            if (!moves) {
                moves = phDot3(differences[0], differences[0]) > 0.0001f;
            }
        }
        if (moves) {
            phGuestPtr<int32_t>(list)[m_movingVertexCount] = vertex;
            m_movingVertexCount++;
        }
    }

    m_pMovingVertices = phHeap_Allocate(WordArraySize(m_movingVertexCount));
    memcpy(phGuestPtr<void>(m_pMovingVertices), phGuestPtr<void>(list),
           m_movingVertexCount * sizeof(int32_t));
    if (list != 0) {
        phHeap_Free(list);
    }
    Copy(shape);
    m_type = PH_BOUND_MORPH_GEOMETRY;
}

/**
 * Slot 36 @ 0x82345D90 | size: 0x248
 * The file has the number of targets, optional vectors, and for each target its index and a file name or the bound.
 */
bool phMorphGeometry::Load_v110(void* tokenizer) {
    char token[0x40];
    char fileName[0x80];
    phVec4 vector;

    token[0] = '\0';
    phTokenizer_GetToken(tokenizer, token, sizeof(token));
    AllocateTargets(phTokenizer_GetInt(tokenizer));
    if (fiAsciiTokenizer_CheckToken(tokenizer, "centroid:", true)) {
        phTokenizer_GetVector3(tokenizer, &vector.x);
        SetCentroidOffset(&vector);
    }
    if (fiAsciiTokenizer_CheckToken(tokenizer, "cg:", true)) {
        phTokenizer_GetVector3(tokenizer, &vector.x);
        m_cgOffset = vector;
        m_hasCGOffset = true;
    }

    phBoundGeometry* target = nullptr;
    for (int i = 0; i < m_targetCount; i++) {
        token[0] = '\0';
        phTokenizer_GetToken(tokenizer, token, sizeof(token));
        const int index = phTokenizer_GetInt(tokenizer);
        if (fiAsciiTokenizer_CheckToken(tokenizer, "name:", true)) {
            phTokenizer_GetToken(tokenizer, fileName, sizeof(fileName));
            target = dynamic_cast<phBoundGeometry*>(phBound::LoadFile(fileName));
        } else {
            target = dynamic_cast<phBoundGeometry*>(phBound::LoadFromTokenizer(tokenizer));
        }
        if (target != nullptr) {
            target->AddRef();
        }
        if (GetTarget(index) != nullptr) {
            GetTarget(index)->Release(true);
        }
        phGuestPtr<uint32_t>(m_pTargets)[index] = phGuestAddress(target);
    }

    // The mesh starts as the target that came last in the file.
    SetShape(target);
    CalculateExtents();
    return true;
}

// =============================================================================
// Use
// =============================================================================

/** @ 0x823461F0 | size: 0x108 */
void phMorphGeometry::Update() {
    const float* weights = phGuestPtr<const float>(m_pWeights);
    for (int i = 0; i < m_movingVertexCount; i++) {
        const int vertex = phGuestPtr<const int32_t>(m_pMovingVertices)[i];
        phVec4 position = {};
        for (int target = 0; target < m_targetCount; target++) {
            position = position + TargetVertex(this, target, vertex) * weights[target];
        }
        phGuestPtr<phVec4>(m_pVertices)[vertex] = position;
    }
    for (int i = 0; i < static_cast<int>(m_polygonCount); i++) {
        phPolygon_ComputeNormalAndArea(phGuestPtr<phPolygonLayout>(m_pPolygons) + i,
                                       phGuestPtr<const phVec4>(m_pVertices));
    }
}
