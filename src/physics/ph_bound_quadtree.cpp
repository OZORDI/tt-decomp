/**
 * ph_bound_quadtree.cpp — rage::phBoundQuadtree, a mesh with its polygons in a quadtree.
 * The code is in ph_bound_tree.hpp.
 */

#include "ph_bound_tree.hpp"
#include "ph_physics.hpp"

void* phBoundGeometryIntermediate_Constructor(void* self, void* resource);  // @ 0x82291310

typedef phBoundTreeCode<phBoundQuadtreeCode> Code;

// ── Construction ────────────────────────────────────────────────────────────

/** @ 0x822AD088 | size: 0x68 */
void phBoundQuadtree_Constructor(void* self) {
    phBoundGeometry_Constructor(self);

    phBoundTreeLayout* bound = phLayout<phBoundTreeLayout>(self);
    bound->m_isCulled = 1;
    bound->m_pVtable = 0x82058C34;
    phQuadtree::ConstructTreePointer(&bound->m_pTree);
    bound->m_type = PH_BOUND_QUADTREE;
    bound->m_pTree = 0;
}

/** The second word of a tree points back to its bound. */
static void SetTreeOwner(phBoundTreeLayout* bound) {
    phGuestPtr<uint32_t>(bound->m_pTree)[1] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(bound));
}

/** @ 0x822AD610 | size: 0x58 */
void phBoundQuadtree_ResourceConstructor(void* self, void* resource) {
    phBoundGeometryIntermediate_Constructor(self, resource);
    phBoundTreeLayout* bound = phLayout<phBoundTreeLayout>(self);
    bound->m_pVtable = 0x82058C34;
    phQuadtree::ConstructTreePointer(&bound->m_pTree);
    SetTreeOwner(bound);
}

/** Frees what is below the root; the compiler put FreeChildren in line. */
void phBoundQuadtreeCode::FreeRoot(phPolytreeCell* root) {
    if (root->IsLeaf() || root->m_pChildren == 0) {
        return;
    }
    uint32_t* block = phGuestPtr<uint32_t>(root->m_pChildren) - 1;
    for (int i = static_cast<int>(*block) - 1; i >= 0; i--) {
        phQuadtree::FreeChildren(root->Child(i));
    }
    rage_free(block);
}

/** @ 0x822AD140 | size: 0xE0 */
void phBoundQuadtree_Destructor(void* self) {
    Code::Destroy(self, 0x82058C34);
}

/** Slot 0 @ 0x822AD0F0 | size: 0x50. Bit 0 of `flags` frees the memory. */
void* phBoundQuadtree_Delete(void* self, uint32_t flags) {
    phBoundQuadtree_Destructor(self);
    if ((flags & 1) != 0) {
        rage_free(self);
    }
    return self;
}

// ── Loading ─────────────────────────────────────────────────────────────────

/** @ 0x822AD220 | size: 0x138. Makes the tree and reads its cells. */
void phBoundQuadtree_LoadTree(void* self, void* tokenizer, int cellCount, int indexCount, int maxHeight,
                              int maxPerCell, float maxDuplication, const phVec4* boxMin, const phVec4* boxMax) {
    phPolytreeCode<phQuadtree>::Load(self, tokenizer, cellCount, indexCount, maxHeight, maxPerCell, maxDuplication,
                                     boxMin, boxMax);
}

/** Skips the name of a field, whether it is the expected one or not. */
static void SkipName(void* tokenizer, const char* expected) {
    if (!fiAsciiTokenizer_CheckToken(tokenizer, expected, true)) {
        char name[64];
        name[0] = '\0';
        phTokenizer_GetToken(tokenizer, name, static_cast<int>(sizeof name));
    }
}

static int NamedInt(void* tokenizer, const char* name) {
    SkipName(tokenizer, name);
    return phTokenizer_GetInt(tokenizer);
}

/** Slot 36 @ 0x822AD358 | size: 0x2B8. A mesh and its tree. */
bool phBoundQuadtree_Load(void* self, void* tokenizer) {
    const bool isLoaded = phBoundGeometry_Load(self, tokenizer);
    const int cellCount = NamedInt(tokenizer, "otNumCells:");
    const int indexCount = NamedInt(tokenizer, "otNumPolys:");
    phVec4 boxMin;
    phVec4 boxMax;
    SkipName(tokenizer, "otBoxMin:");
    phTokenizer_GetVector3(tokenizer, &boxMin.x);
    SkipName(tokenizer, "otBoxMax:");
    phTokenizer_GetVector3(tokenizer, &boxMax.x);
    const int maxHeight = NamedInt(tokenizer, "otMaxHeight:");
    const int maxPerCell = NamedInt(tokenizer, "otMaxPerCell:");
    SkipName(tokenizer, "otMaxDuplication:");
    const float maxDuplication = phTokenizer_GetFloat(tokenizer);
    phBoundQuadtree_LoadTree(self, tokenizer, cellCount, indexCount, maxHeight, maxPerCell, maxDuplication, &boxMin,
                             &boxMax);
    return isLoaded;
}

// ── Tests ───────────────────────────────────────────────────────────────────

/** Slot 19 @ 0x822AED40 | size: 0x38 */
bool phBoundQuadtree_TestSegment(void* self, const phSegment* segment, phSegmentHit* hit, float maxT) {
    return phQuadtree::TestSegment(Code::GetTree(self), segment, hit, maxT);
}

/** Slot 21 @ 0x822AEDB0 | size: 0x50 */
bool phBoundQuadtree_TestSphere(void* self, const phVec4* centre, float radius, phSegmentHit* hit) {
    return Code::TestSphere(self, centre, radius, hit);
}

/** Slot 22 @ 0x822AEE00 | size: 0x108 */
bool phBoundQuadtree_TestMovingSphere(void* self, const phVec4* start, const phVec4* travel, float radius,
                                    float travelLength, phSegmentHit* hit, uint8_t firstContact) {
    return Code::TestMovingSphere(self, start, travel, radius, travelLength, hit, firstContact);
}

/** Slot 25 @ 0x822AED78 | size: 0x38 */
bool phBoundQuadtree_TestSegments(void* self, phBoundSegmentQuery* query) {
    return phQuadtree::TestSegments(Code::GetTree(self), query);
}

// ── Pairs ───────────────────────────────────────────────────────────────────

/** @ 0x822ADBD8 | size: 0x31C */
void phBoundQuadtreeCode::ListNear(void* self, const phMat44* otherMatrix, const phMat44* otherLastMatrix,
                                  const phBoundLayout* other, const phMat44* matrix, const phVec4* centre,
                                  uint8_t withBox) {
    Code::ListNear(self, otherMatrix, otherLastMatrix, other, matrix, centre, withBox);
}

/** Slot 28 @ 0x822AD668 | size: 0x130 */
bool phBoundQuadtree_FindImpactsToSphere(void* self, phImpactListLayout* impacts) {
    return Code::FindImpactsToSphere(self, impacts);
}

/** Slot 29 @ 0x822AD798 | size: 0x130 */
bool phBoundQuadtree_FindImpactsToCapsule(void* self, phImpactListLayout* impacts) {
    return Code::FindImpactsToCapsule(self, impacts);
}

// As in the octree, the tables of cuts are constants in the original.

/** @ 0x822ADEF8 | size: 0x33C. `centre` is not used. */
static int CutOwnEdges(void* self, void* other, const phMat44* otherMatrix, const phVec4* /*centre*/,
                       const phMat44* matrix, phMeshCut* /*cuts*/, int32_t* outCount) {
    return Code::CutOwnEdges(self, other, otherMatrix, matrix, g_phMeshCutsA, kMaxMeshCuts, outCount);
}

/** @ 0x822AE238 | size: 0xB08 */
static int CutOtherEdges(void* self, void* other, const phMat44* toLocal, const phMat44* lastToLocal,
                         phMeshCut* /*cuts*/, int32_t* outCount, uint8_t withPaths) {
    return Code::CutOtherEdges(self, other, toLocal, lastToLocal, withPaths, g_phMeshCutsB, kMaxMeshCuts, outCount);
}

int phBoundQuadtreeCode::CutOwnEdges(void* self, void* other, const phMat44* otherMatrix, const phVec4* centre,
                                     const phMat44* matrix, phMeshCut* cuts, int /*maxCount*/, int32_t* outCount) {
    return ::CutOwnEdges(self, other, otherMatrix, centre, matrix, cuts, outCount);
}

int phBoundQuadtreeCode::CutOtherEdges(void* self, void* other, const phMat44* toLocal, const phMat44* lastToLocal,
                                       uint8_t withPaths, phMeshCut* cuts, int /*maxCount*/, int32_t* outCount) {
    return ::CutOtherEdges(self, other, toLocal, lastToLocal, cuts, outCount, withPaths);
}

/** @ 0x822AD980 | size: 0x258 */
bool phBoundQuadtree_FindCuts(void* self, phImpactListLayout* impacts, phMeshCut* ownCuts, int32_t* outOwnCount,
                              phMeshCut* otherCuts, int32_t* outOtherCount) {
    return Code::FindCuts(self, impacts, ownCuts, kMaxMeshCuts, outOwnCount, otherCuts, kMaxMeshCuts, outOtherCount);
}

/** Slot 31 @ 0x822AD8D8 | size: 0xA4 */
bool phBoundQuadtree_FindImpactsToGeometry(void* self, phImpactListLayout* impacts) {
    int32_t ownCount = 0;
    int32_t otherCount = 0;
    return phBoundQuadtree_FindCuts(self, impacts, g_phMeshCutsA, &ownCount, g_phMeshCutsB, &otherCount) &&
           Code::FindImpactsFromCuts(self, impacts, &ownCount, &otherCount);
}
