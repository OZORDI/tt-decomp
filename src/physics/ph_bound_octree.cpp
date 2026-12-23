/**
 * ph_bound_octree.cpp — rage::phBoundOctree, a mesh with its polygons in an octree.
 * The code is in ph_bound_tree.hpp.
 */

#include "ph_bound_tree.hpp"
#include "ph_physics.hpp"

void* phBoundGeometryIntermediate_Constructor(void* self, void* resource);  // @ 0x82291310

typedef phBoundTreeCode<phBoundOctreeCode> Code;

// ── Construction ────────────────────────────────────────────────────────────

/** @ 0x822971A8 | size: 0x74 */
void phBoundOctree_Constructor(void* self) {
    phBoundGeometry_Constructor(self);

    phBoundTreeLayout* bound = phLayout<phBoundTreeLayout>(self);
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
static void SetTreeOwner(phBoundTreeLayout* bound) {
    phGuestPtr<uint32_t>(bound->m_pTree)[1] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(bound));
}

/** @ 0x82298F50 | size: 0x58 */
void phBoundOctree_ResourceConstructor(void* self, void* resource) {
    phBoundGeometryIntermediate_Constructor(self, resource);
    phBoundTreeLayout* bound = phLayout<phBoundTreeLayout>(self);
    bound->m_pVtable = 0x8205872C;
    phOctree::ConstructTreePointer(&bound->m_pTree);
    SetTreeOwner(bound);
}

/** Frees what is below the root. */
void phBoundOctreeCode::FreeRoot(phPolytreeCell* root) {
    phOctree::FreeChildren(root);
}

/** @ 0x82297220 | size: 0x78 */
void phBoundOctree_Destructor(void* self) {
    Code::Destroy(self, 0x8205872C);
}

/** Slot 0 @ 0x8229B6F8 | size: 0xA4. Bit 1 of `flags` tells an array with its length in front, bit 0 frees the memory. */
void* phBoundOctree_Delete(void* self, uint32_t flags) {
    if ((flags & 2) != 0) {
        phBoundTreeLayout* bounds = phLayout<phBoundTreeLayout>(self);
        uint32_t* block = reinterpret_cast<uint32_t*>(bounds) - 4;
        for (int i = static_cast<int>(*block) - 1; i >= 0; i--) {
            phBoundOctree_Destructor(&bounds[i]);
        }
        if ((flags & 1) != 0) {
            rage_free(block);
        }
        return block;
    }
    phBoundOctree_Destructor(self);
    if ((flags & 1) != 0) {
        rage_free(self);
    }
    return self;
}

// ── Loading ─────────────────────────────────────────────────────────────────

/** @ 0x82297298 | size: 0x138. Makes the tree and reads its cells. */
void phBoundOctree_LoadTree(void* self, void* tokenizer, int cellCount, int indexCount, int maxHeight, int maxPerCell,
                            float maxDuplication, const phVec4* boxMin, const phVec4* boxMax) {
    phPolytreeCode<phOctree>::Load(self, tokenizer, cellCount, indexCount, maxHeight, maxPerCell, maxDuplication,
                                   boxMin, boxMax);
}

static int NamedInt(void* tokenizer) {
    char name[64];
    name[0] = '\0';
    phTokenizer_GetToken(tokenizer, name, static_cast<int>(sizeof name));
    return phTokenizer_GetInt(tokenizer);
}

static void NamedVector(void* tokenizer, phVec4* out) {
    char name[64];
    name[0] = '\0';
    phTokenizer_GetToken(tokenizer, name, static_cast<int>(sizeof name));
    phTokenizer_GetVector3(tokenizer, &out->x);
}

/** Slot 36 @ 0x822973D0 | size: 0x28C. A mesh and its tree. Slot 41 decides whether the mesh goes to the base heap. */
bool phBoundOctree_Load(void* self, void* tokenizer) {
    if (phGuestVCall<41, bool>(self)) {
        phHeap_Selection()->EnterBase();
    }
    const bool isLoaded = phBoundGeometry_Load(self, tokenizer);
    if (phGuestVCall<41, bool>(self)) {
        phHeap_Selection()->LeaveBase();
    }
    const int cellCount = NamedInt(tokenizer);
    const int indexCount = NamedInt(tokenizer);
    phVec4 boxMin;
    phVec4 boxMax;
    NamedVector(tokenizer, &boxMin);
    NamedVector(tokenizer, &boxMax);
    const int maxHeight = NamedInt(tokenizer);
    const int maxPerCell = NamedInt(tokenizer);
    const float maxDuplication = phBoundLoad_NamedFloat(tokenizer);
    phBoundOctree_LoadTree(self, tokenizer, cellCount, indexCount, maxHeight, maxPerCell, maxDuplication, &boxMin,
                           &boxMax);
    return isLoaded;
}

// ── Tests ───────────────────────────────────────────────────────────────────

/** Slot 19 @ 0x82298DB8 | size: 0x8 */
bool phBoundOctree_TestSegment(void* self, const phSegment* segment, phSegmentHit* hit, float maxT) {
    return phOctree::TestSegment(Code::GetTree(self), segment, hit, maxT);
}

/** Slot 21 @ 0x82298DC0 | size: 0x50 */
bool phBoundOctree_TestSphere(void* self, const phVec4* centre, float radius, phSegmentHit* hit) {
    return Code::TestSphere(self, centre, radius, hit);
}

/** Slot 22 @ 0x82298E10 | size: 0x108 */
bool phBoundOctree_TestMovingSphere(void* self, const phVec4* start, const phVec4* travel, float radius,
                                  float travelLength, phSegmentHit* hit, uint8_t firstContact) {
    return Code::TestMovingSphere(self, start, travel, radius, travelLength, hit, firstContact);
}

/** Slot 25 @ 0x82298F18 | size: 0x38 */
bool phBoundOctree_TestSegments(void* self, phBoundSegmentQuery* query) {
    return phOctree::TestSegments(Code::GetTree(self), query);
}

// ── Pairs ───────────────────────────────────────────────────────────────────

/** @ 0x82297C18 | size: 0x31C */
void phBoundOctreeCode::ListNear(void* self, const phMat44* otherMatrix, const phMat44* otherLastMatrix,
                                const phBoundLayout* other, const phMat44* matrix, const phVec4* centre,
                                uint8_t withBox) {
    Code::ListNear(self, otherMatrix, otherLastMatrix, other, matrix, centre, withBox);
}

/** Slot 28 @ 0x82297660 | size: 0x130 */
bool phBoundOctree_FindImpactsToSphere(void* self, phImpactListLayout* impacts) {
    return Code::FindImpactsToSphere(self, impacts);
}

/** Slot 29 @ 0x82297790 | size: 0x130 */
bool phBoundOctree_FindImpactsToCapsule(void* self, phImpactListLayout* impacts) {
    return Code::FindImpactsToCapsule(self, impacts);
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
bool phBoundOctree_FindCuts(void* self, phImpactListLayout* impacts, phMeshCut* ownCuts, int maxOwnCuts,
                            int32_t* outOwnCount, phMeshCut* otherCuts, int maxOtherCuts, int32_t* outOtherCount) {
    return Code::FindCuts(self, impacts, ownCuts, maxOwnCuts, outOwnCount, otherCuts, maxOtherCuts, outOtherCount);
}

/** Slot 31 @ 0x822978C0 | size: 0xF0 */
bool phBoundOctree_FindImpactsToGeometry(void* self, phImpactListLayout* impacts) {
    int32_t ownCount = 0;
    int32_t otherCount = 0;
    if (!phBoundOctree_FindCuts(self, impacts, g_phMeshCutsA, kMaxMeshCuts, &ownCount, g_phMeshCutsB, kMaxMeshCuts,
                                &otherCount)) {
        return false;
    }
    if ((g_phCollisionFlags & 0x200) != 0 && (ownCount == kMaxMeshCuts || otherCount == kMaxMeshCuts)) {
        nop_8240E6D0("phBoundOctree::FindImpactsToPoly() : Completely filled up intersection table.  "
                     "Likely missed intersections.");
    }
    return Code::FindImpactsFromCuts(self, impacts, &ownCount, &otherCount);
}
