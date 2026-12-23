/**
 * ph_bound_octree.cpp — rage::phBoundOctree, a mesh with its polygons in an octree.
 * The code is in ph_bound_tree.hpp.
 */

#include "ph_bound_tree.hpp"
#include "ph_physics.hpp"

void* phBoundGeometryIntermediate_Constructor(phBoundGeometry* bound, void* resource);  // @ 0x82291310

typedef phBoundTreeCode<phBoundOctreeCode> Code;

// ── Construction ────────────────────────────────────────────────────────────

/** @ 0x822971A8 | size: 0x74 */
void phBoundOctree_Constructor(phBoundTree* bound) {
    phBoundGeometry_Constructor(bound);

    bound->m_isCulled = 1;
    bound->m_pVtable = 0x8205872C;
    phOctree::ConstructTreePointer(&bound->m_pTree);
    bound->m_type = PH_BOUND_OCTREE;
    bound->m_pTree = 0;
    bound->m_unkB4[0] = 0;
    bound->m_unkB4[1] = 0;
    bound->m_unkB4[2] = 0;
}

/** The second word of a tree points back to its bound. */
static void SetTreeOwner(phBoundTree* bound) {
    phGuestPtr<uint32_t>(bound->m_pTree)[1] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(bound));
}

/** @ 0x82298F50 | size: 0x58 */
void phBoundOctree_ResourceConstructor(phBoundTree* bound, void* resource) {
    phBoundGeometryIntermediate_Constructor(bound, resource);
    bound->m_pVtable = 0x8205872C;
    phOctree::ConstructTreePointer(&bound->m_pTree);
    SetTreeOwner(bound);
}

/** Frees what is below the root. */
void phBoundOctreeCode::FreeRoot(phPolytreeCell* root) {
    phOctree::FreeChildren(root);
}

/** @ 0x82297220 | size: 0x78 */
void phBoundOctree_Destructor(phBoundGeometry* bound) {
    Code::Destroy(bound, 0x8205872C);
}

/** Slot 0 @ 0x8229B6F8 | size: 0xA4. Bit 1 of `flags` tells an array with its length in front, bit 0 frees the memory. */
void* phBoundOctree_Delete(phBoundTree* bounds, uint32_t flags) {
    if ((flags & 2) != 0) {
        uint32_t* block = reinterpret_cast<uint32_t*>(bounds) - 4;
        for (int i = static_cast<int>(*block) - 1; i >= 0; i--) {
            phBoundOctree_Destructor(&bounds[i]);
        }
        if ((flags & 1) != 0) {
            rage_free(block);
        }
        return block;
    }
    phBoundOctree_Destructor(bounds);
    if ((flags & 1) != 0) {
        rage_free(bounds);
    }
    return bounds;
}

// ── Loading ─────────────────────────────────────────────────────────────────

/** @ 0x82297298 | size: 0x138. Makes the tree and reads its cells. */
void phBoundOctree::LoadTree(void* tokenizer, int cellCount, int indexCount, int maxHeight, int maxPerCell,
                             float maxDuplication, const phVec4* boxMin, const phVec4* boxMax) {
    phPolytreeCode<phOctree>::Load(this, tokenizer, cellCount, indexCount, maxHeight, maxPerCell, maxDuplication,
                                   boxMin, boxMax);
}

static void NamedVector(void* tokenizer, phVec4* out) {
    char name[64];
    name[0] = '\0';
    phTokenizer_GetToken(tokenizer, name, static_cast<int>(sizeof name));
    phTokenizer_GetVector3(tokenizer, &out->x);
}

/** Slot 36 @ 0x822973D0 | size: 0x28C. A mesh and its tree. Slot 41 decides whether the mesh goes to the base heap. */
bool phBoundOctree::Load_v110(void* tokenizer) {
    if (phGuestVCall<41, bool>(this)) {
        phHeap_Selection()->EnterBase();
    }
    const bool isLoaded = phBoundGeometry::Load_v110(tokenizer);
    if (phGuestVCall<41, bool>(this)) {
        phHeap_Selection()->LeaveBase();
    }
    const int cellCount = phBoundLoad_NamedInt(tokenizer);
    const int indexCount = phBoundLoad_NamedInt(tokenizer);
    phVec4 boxMin;
    phVec4 boxMax;
    NamedVector(tokenizer, &boxMin);
    NamedVector(tokenizer, &boxMax);
    const int maxHeight = phBoundLoad_NamedInt(tokenizer);
    const int maxPerCell = phBoundLoad_NamedInt(tokenizer);
    const float maxDuplication = phBoundLoad_NamedFloat(tokenizer);
    LoadTree(tokenizer, cellCount, indexCount, maxHeight, maxPerCell, maxDuplication, &boxMin, &boxMax);
    return isLoaded;
}

// ── Tests ───────────────────────────────────────────────────────────────────

/** Slot 19 @ 0x82298DB8 | size: 0x8 */
bool phBoundOctree::TestSegment(const phSegment* segment, phSegmentHit* hit, float maxT) {
    return phOctree::TestSegment(Code::GetTree(this), segment, hit, maxT);
}

/** Slot 21 @ 0x82298DC0 | size: 0x50 */
bool phBoundOctree::TestSphere(const phVec4* centre, float radius, phSegmentHit* hit) {
    return Code::TestSphere(this, centre, radius, hit);
}

/** Slot 22 @ 0x82298E10 | size: 0x108 */
bool phBoundOctree::TestMovingSphere(const phVec4* start, const phVec4* travel, float radius, float travelLength,
                                     phSegmentHit* hit, bool firstContact) {
    return Code::TestMovingSphere(this, start, travel, radius, travelLength, hit, firstContact);
}

/** Slot 25 @ 0x82298F18 | size: 0x38 */
bool phBoundOctree::TestSegments(phBoundSegmentQuery* query) {
    return phOctree::TestSegments(Code::GetTree(this), query);
}

// ── Pairs ───────────────────────────────────────────────────────────────────

/** @ 0x82297C18 | size: 0x31C */
void phBoundOctreeCode::ListNear(void* self, const phMat44* otherMatrix, const phMat44* otherLastMatrix,
                                const phBound* other, const phMat44* matrix, const phVec4* centre,
                                uint8_t withBox) {
    Code::ListNear(self, otherMatrix, otherLastMatrix, other, matrix, centre, withBox);
}

/** Slot 28 @ 0x82297660 | size: 0x130 */
bool phBoundOctree::FindImpactsToSphere(phImpactListLayout* impacts) {
    return Code::FindImpactsToSphere(this, impacts);
}

/** Slot 29 @ 0x82297790 | size: 0x130 */
bool phBoundOctree::FindImpactsToCapsule(phImpactListLayout* impacts) {
    return Code::FindImpactsToCapsule(this, impacts);
}

// The compiler knew that the tables of cuts are always the same two and used them
// and their size in place of the parameters.

/** @ 0x82297F38 | size: 0x348. `centre` is not used. */
int phBoundOctreeCode::CutOwnEdges(void* self, void* other, const phMat44* otherMatrix, const phVec4* /*centre*/,
                                   const phMat44* matrix, phMeshCut* /*cuts*/, int /*maxCount*/, int32_t* outCount) {
    return Code::CutOwnEdges(self, other, otherMatrix, matrix, g_phMeshCutsA, kMaxMeshCuts, outCount);
}

/** @ 0x82298280 | size: 0xB34 */
int phBoundOctreeCode::CutOtherEdges(void* self, void* other, const phMat44* toLocal, const phMat44* lastToLocal,
                                     uint8_t withPaths, phMeshCut* /*cuts*/, int /*maxCount*/, int32_t* outCount) {
    return Code::CutOtherEdges(self, other, toLocal, lastToLocal, withPaths, g_phMeshCutsB, kMaxMeshCuts, outCount);
}

/** @ 0x822979B0 | size: 0x268 */
bool phBoundOctree::FindTreeCuts(phImpactListLayout* impacts, phMeshCut* ownCuts, int maxOwnCuts,
                                 int32_t* outOwnCount, phMeshCut* otherCuts, int maxOtherCuts,
                                 int32_t* outOtherCount) {
    return Code::FindCuts(this, impacts, ownCuts, maxOwnCuts, outOwnCount, otherCuts, maxOtherCuts, outOtherCount);
}

/** Slot 31 @ 0x822978C0 | size: 0xF0 */
bool phBoundOctree::FindImpactsToGeometry(phImpactListLayout* impacts) {
    int32_t ownCount = 0;
    int32_t otherCount = 0;
    if (!FindTreeCuts(impacts, g_phMeshCutsA, kMaxMeshCuts, &ownCount, g_phMeshCutsB, kMaxMeshCuts, &otherCount)) {
        return false;
    }
    if ((g_phCollisionFlags & 0x200) != 0 && (ownCount == kMaxMeshCuts || otherCount == kMaxMeshCuts)) {
        nop_8240E6D0("phBoundOctree::FindImpactsToPoly() : Completely filled up intersection table.  "
                     "Likely missed intersections.");
    }
    return Code::FindImpactsFromCuts(this, impacts, &ownCount, &otherCount);
}
