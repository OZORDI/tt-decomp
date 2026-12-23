/**
 * ph_bound_quadtree.cpp — rage::phBoundQuadtree, a mesh with its polygons in a quadtree.
 * The code is in ph_bound_tree.hpp.
 */

#include "ph_bound_tree.hpp"

typedef phBoundTreeCode<phBoundQuadtree> Code;

// ── Construction ────────────────────────────────────────────────────────────

/** @ 0x822AD088 | size: 0x68 */
phBoundQuadtree::phBoundQuadtree() {
    m_isCulled = true;
    phQuadtree::ConstructTreePointer(&m_pTree);
    m_type = PH_BOUND_QUADTREE;
    m_pTree = 0;
}

/** @ 0x822AD610 | size: 0x58 */
phBoundQuadtree::phBoundQuadtree(const rage::ResourceMap& map) : phBoundGeomCullable(map) {
    phQuadtree::ConstructTreePointer(&m_pTree);
    phGuestPtr<phPolytree>(m_pTree)->m_pBound = phGuestAddress(this);
}

/** Frees what is below the root; the compiler put FreeChildren in line. */
void phBoundQuadtree::FreeRoot(phPolytreeCell* root) {
    if (root->IsLeaf() || root->m_pChildren == 0) {
        return;
    }
    uint32_t* block = phGuestPtr<uint32_t>(root->m_pChildren) - 1;
    for (int i = static_cast<int>(*block) - 1; i >= 0; i--) {
        phQuadtree::FreeChildren(root->Child(i));
    }
    rage_free(block);
}

/** @ 0x822AD140 | size: 0xE0. The deleting destructor is @ 0x822AD0F0 | size: 0x50. */
phBoundQuadtree::~phBoundQuadtree() {
    Code::FreeTree(this);
}

// ── Loading ─────────────────────────────────────────────────────────────────

/** @ 0x822AD220 | size: 0x138. Makes the tree and reads its cells. */
void phBoundQuadtree::LoadTree(void* tokenizer, int cellCount, int indexCount, int maxHeight, int maxPerCell,
                               float maxDuplication, const phVec4* boxMin, const phVec4* boxMax) {
    phPolytreeCode<phQuadtree>::Load(this, tokenizer, cellCount, indexCount, maxHeight, maxPerCell, maxDuplication,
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
bool phBoundQuadtree::Load_v110(void* tokenizer) {
    const bool isLoaded = phBoundGeometry::Load_v110(tokenizer);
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
    LoadTree(tokenizer, cellCount, indexCount, maxHeight, maxPerCell, maxDuplication, &boxMin, &boxMax);
    return isLoaded;
}

// ── Tests ───────────────────────────────────────────────────────────────────

/** Slot 19 @ 0x822AED40 | size: 0x38 */
bool phBoundQuadtree::TestSegment(const phSegment* segment, phSegmentHit* hit, float maxT) {
    return phQuadtree::TestSegment(Code::GetTree(this), segment, hit, maxT);
}

/** Slot 21 @ 0x822AEDB0 | size: 0x50 */
bool phBoundQuadtree::TestSphere(const phVec4* centre, float radius, phSegmentHit* hit) {
    return Code::TestSphere(this, centre, radius, hit);
}

/** Slot 22 @ 0x822AEE00 | size: 0x108 */
bool phBoundQuadtree::TestMovingSphere(const phVec4* start, const phVec4* travel, float radius, float travelLength,
                                       phSegmentHit* hit, bool firstContact) {
    return Code::TestMovingSphere(this, start, travel, radius, travelLength, hit, firstContact);
}

/** Slot 25 @ 0x822AED78 | size: 0x38 */
bool phBoundQuadtree::TestSegments(phBoundSegmentQuery* query) {
    return phQuadtree::TestSegments(Code::GetTree(this), query);
}

// ── Pairs ───────────────────────────────────────────────────────────────────

/** @ 0x822ADBD8 | size: 0x31C */
void phBoundQuadtree::ListNear(const phMat44* otherMatrix, const phMat44* otherLastMatrix, const phBound* other,
                               const phMat44* matrix, const phVec4* centre, bool withBox) {
    Code::ListNear(this, otherMatrix, otherLastMatrix, other, matrix, centre, withBox);
}

/** Slot 28 @ 0x822AD668 | size: 0x130 */
bool phBoundQuadtree::FindImpactsToSphere(phImpactListLayout* impacts) {
    return Code::FindImpactsToSphere(this, impacts);
}

/** Slot 29 @ 0x822AD798 | size: 0x130 */
bool phBoundQuadtree::FindImpactsToCapsule(phImpactListLayout* impacts) {
    return Code::FindImpactsToCapsule(this, impacts);
}

// As in the octree, the tables of cuts are constants in the original.

/** @ 0x822ADEF8 | size: 0x33C. `centre` is not used. */
int phBoundQuadtree::CutOwnEdges(phBoundPolyhedron* other, const phMat44* otherMatrix, const phVec4* /*centre*/,
                                 const phMat44* matrix, phMeshCut* /*cuts*/, int32_t* outCount) {
    return Code::CutOwnEdges(this, other, otherMatrix, matrix, g_phMeshCutsA, kMaxMeshCuts, outCount);
}

/** @ 0x822AE238 | size: 0xB08 */
int phBoundQuadtree::CutOtherEdges(phBoundPolyhedron* other, const phMat44* toLocal, const phMat44* lastToLocal,
                                   phMeshCut* /*cuts*/, int32_t* outCount, bool withPaths) {
    return Code::CutOtherEdges(this, other, toLocal, lastToLocal, withPaths, g_phMeshCutsB, kMaxMeshCuts, outCount);
}

/** @ 0x822AD980 | size: 0x258 */
bool phBoundQuadtree::FindTreeCuts(phImpactListLayout* impacts, phMeshCut* ownCuts, int32_t* outOwnCount,
                                   phMeshCut* otherCuts, int32_t* outOtherCount) {
    return Code::FindCuts(this, impacts, ownCuts, kMaxMeshCuts, outOwnCount, otherCuts, kMaxMeshCuts, outOtherCount);
}

/** Slot 31 @ 0x822AD8D8 | size: 0xA4 */
bool phBoundQuadtree::FindImpactsToGeometry(phImpactListLayout* impacts) {
    int32_t ownCount = 0;
    int32_t otherCount = 0;
    return FindTreeCuts(impacts, g_phMeshCutsA, &ownCount, g_phMeshCutsB, &otherCount) &&
           Code::FindImpactsFromCuts(this, impacts, &ownCount, &otherCount);
}
