/**
 * ph_bound_octree.cpp — rage::phBoundOctree, a mesh with its polygons in an octree.
 * The code is in ph_bound_tree.hpp.
 */

#include "ph_bound_tree.hpp"

typedef phBoundTreeCode<phBoundOctree> Code;

// ── Construction ────────────────────────────────────────────────────────────

/** @ 0x822971A8 | size: 0x74 */
phBoundOctree::phBoundOctree() {
    m_isCulled = true;
    phOctree::ConstructTreePointer(&m_pTree);
    m_type = PH_BOUND_OCTREE;
    m_pTree = 0;
    m_reservedAfterTree[0] = 0;
    m_reservedAfterTree[1] = 0;
    m_reservedAfterTree[2] = 0;
}

/** @ 0x82298F50 | size: 0x58 */
phBoundOctree::phBoundOctree(const rage::ResourceMap& map) : phBoundGeomCullable(map) {
    phOctree::ConstructTreePointer(&m_pTree);
    phGuestPtr<phPolytree>(m_pTree)->m_pBound = phGuestAddress(this);
}

/** Frees what is below the root. */
void phBoundOctree::FreeRoot(phPolytreeCell* root) {
    phOctree::FreeChildren(root);
}

/** phBoundOctree::~phBoundOctree @ 0x82297220, deleting destructor @ 0x8229B6F8 (also for arrays) | size: 0x78 */
phBoundOctree::~phBoundOctree() {
    Code::FreeTree(this);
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
    if (LoadsToBaseHeap()) {
        phHeap_Selection()->EnterBase();
    }
    const bool isLoaded = phBoundGeometry::Load_v110(tokenizer);
    if (LoadsToBaseHeap()) {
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
    return phOctree::TestProbe(Code::GetTree(this), segment, hit, maxT);
}

/** Slot 21 @ 0x82298DC0 | size: 0x50 */
bool phBoundOctree::TestSphere(const phVec4* center, float radius, phSegmentHit* hit) {
    return Code::TestSphere(this, center, radius, hit);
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
void phBoundOctree::ListNear(const phMat44* otherMatrix, const phMat44* otherLastMatrix, const phBound* other,
                             const phMat44* matrix, const phVec4* center, bool withBox) {
    Code::ListNear(this, otherMatrix, otherLastMatrix, other, matrix, center, withBox);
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

/** @ 0x82297F38 | size: 0x348. `center` is not used. */
int phBoundOctree::CutOwnEdges(phBoundPolyhedron* other, const phMat44* otherMatrix, const phVec4* /*center*/,
                               const phMat44* matrix, phMeshCut* /*cuts*/, int /*maxCount*/, int32_t* outCount) {
    return Code::CutOwnEdges(this, other, otherMatrix, matrix, g_phMeshCutsA, kMaxMeshCuts, outCount);
}

/** @ 0x82298280 | size: 0xB34 */
int phBoundOctree::CutOtherEdges(phBoundPolyhedron* other, const phMat44* toLocal, const phMat44* lastToLocal,
                                 bool withPaths, phMeshCut* /*cuts*/, int /*maxCount*/, int32_t* outCount) {
    return Code::CutOtherEdges(this, other, toLocal, lastToLocal, withPaths, g_phMeshCutsB, kMaxMeshCuts, outCount);
}

/** @ 0x822979B0 | size: 0x268 */
bool phBoundOctree::FindTreeCuts(phImpactListLayout* impacts, phMeshCut* ownCuts, int maxOwnCuts,
                                 int32_t* outOwnCount, phMeshCut* otherCuts, int maxOtherCuts,
                                 int32_t* outOtherCount) {
    return Code::FindCuts(this, impacts, ownCuts, maxOwnCuts, outOwnCount, otherCuts, maxOtherCuts, outOtherCount);
}

/** Slot 31 @ 0x822978C0 | size: 0xF0 */
bool phBoundOctree::FindImpactsToPoly(phImpactListLayout* impacts) {
    int32_t ownCount = 0;
    int32_t otherCount = 0;
    if (!FindTreeCuts(impacts, g_phMeshCutsA, kMaxMeshCuts, &ownCount, g_phMeshCutsB, kMaxMeshCuts, &otherCount)) {
        return false;
    }
    if ((g_phCollisionFlags & kReportProblems) != 0 && (ownCount == kMaxMeshCuts || otherCount == kMaxMeshCuts)) {
        rage_DebugLog("phBoundOctree::FindImpactsToPoly() : Completely filled up intersection table.  "
                      "Likely missed intersections.");
    }
    return Code::FindImpactsFromCuts(this, impacts, &ownCount, &otherCount);
}
