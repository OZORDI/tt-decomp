/**
 * ph_octree.cpp — the tree of rage::phBoundOctree, with eight children for each
 * divided cell. The code is in ph_polytree.hpp.
 */

#include "ph_polytree.hpp"

// ── Work space ──────────────────────────────────────────────────────────────

template <> uint32_t phPolytreeWork<phOctree>::bound = 0;                           // @ 0x8260659C
template <> uint16_t* phPolytreeWork<phOctree>::indices = nullptr;                  // @ 0x826065B4
template <> int32_t phPolytreeWork<phOctree>::indexCount = 0;                       // @ 0x826065B8
template <> int32_t phPolytreeWork<phOctree>::loadPosition = -1;                    // @ 0x825C48DC
template <> uint16_t* phPolytreeWork<phOctree>::polygons = nullptr;                 // @ 0x826065A4
template <> int32_t phPolytreeWork<phOctree>::polygonCount = -1;                    // @ 0x825C48D0
template <> uint8_t* phPolytreeWork<phOctree>::polygonIsListed = nullptr;           // @ 0x826065A8
template <> uint16_t* phPolytreeWork<phOctree>::vertices = nullptr;                 // @ 0x826065AC
template <> int32_t phPolytreeWork<phOctree>::vertexCount = -1;                     // @ 0x825C48D4
template <> uint8_t* phPolytreeWork<phOctree>::vertexIsListed = nullptr;            // @ 0x826065B0
template <> int32_t phPolytreeWork<phOctree>::depth = -1;                           // @ 0x825C48C8
template <> float phPolytreeWork<phOctree>::radiusSq = 0.0f;                        // @ 0x825F5AB0
template <> phVec4 phPolytreeWork<phOctree>::center = {};                           // @ 0x8261A740
template <> phVec4 phPolytreeWork<phOctree>::boxCenter = {};                        // @ 0x8261A770
template <> phMat44 phPolytreeWork<phOctree>::box = {};                             // @ 0x8261A910
template <> phVec4 phPolytreeWork<phOctree>::cellMax[20] = {};                      // @ 0x8261A7D0
template <> phVec4 phPolytreeWork<phOctree>::cellMin[20] = {};                      // @ 0x8261A950
template <> phPolytreeCell* phPolytreeWork<phOctree>::walkCell = nullptr;           // @ 0x825F5AAC
template <> float phPolytreeWork<phOctree>::walkT = 0.0f;                           // @ 0x825F5AB4
template <> int32_t phPolytreeWork<phOctree>::walkBox = 0;                          // @ 0x826065A0
template <> phVec4 phPolytreeWork<phOctree>::walkMin[2] = {};                       // @ 0x8261A7B0
template <> phVec4 phPolytreeWork<phOctree>::walkMax[2] = {};                       // @ 0x8261A780
template <> phVec4 phPolytreeWork<phOctree>::walkStart = {};                        // @ 0x8261A730
template <> phVec4 phPolytreeWork<phOctree>::walkEnd = {};                          // @ 0x8261A7A0
template <> int32_t phPolytreeWork<phOctree>::probeCount = 0;                       // @ 0x8271A7FC
template <> int32_t phPolytreeWork<phOctree>::cellCount = 0;                        // @ 0x8271A800
template <> int32_t phPolytreeWork<phOctree>::testCount = 0;                        // @ 0x8271A804
template <> int32_t phPolytreeWork<phOctree>::hitCount = 0;                         // @ 0x8271A808
int32_t phOctree::s_maxPolygons = -1;                                               // @ 0x825C48CC
static int32_t s_maxVertices = -1;                                                  // @ 0x825C48D8  not used

static phPolytreeArray<phOctree> s_unusedArray;    // @ 0x8261A750

/** @ 0x82297128 | size: 0x7C. False if a number is not comparable. */
bool phBox_ContainsPoint(const float* point, const float* boxMin, const float* boxMax) {
    for (int axis = 0; axis < 3; axis++) {
        if (!(point[axis] <= boxMax[axis]) || !(point[axis] >= boxMin[axis])) {
            return false;
        }
    }
    return true;
}

static uint32_t AllocateShorts(uint32_t count) {
    return phGuestAddress(rage_Alloc(count > 0x7FFFFFFF ? 0xFFFFFFFF : count * 2));
}

/** phPolytree::Configure @ 0x82299070 | size: 0xC4, both kinds of tree. A limit that is not positive gets its default. */
void phPolytree_Configure(phPolytree* tree, int indexCount, int maxHeight, int maxPerCell, float maxDuplication) {
    tree->m_indexCount = indexCount;
    if (indexCount < 0) {
        rage_DebugLog("phPolytree:Configure - default max polygons only allowed in tools (__TOOL)");
    } else {
        tree->m_pIndices = AllocateShorts(static_cast<uint32_t>(indexCount));
    }
    tree->m_maxHeight = maxHeight > 0 ? maxHeight : 8;
    tree->m_maxPerCell = maxPerCell > 0 ? maxPerCell : 15;
    tree->m_maxDuplication = maxDuplication > 0.0f ? maxDuplication : 3.0f;
}

typedef phPolytreeCode<phOctree> Code;

// ── Search ──────────────────────────────────────────────────────────────────

/** @ 0x82299138 | size: 0xDC */
void phOctree::FindInSphere(const phPolytree* tree, const phVec4* center, float radius, int32_t* outCount,
                            uint32_t* outPolygons) {
    Code::FindInSphere(tree, center, radius, outCount, outPolygons);
}

/** @ 0x82299218 | size: 0x12C */
void phOctree::FindInBox(const phPolytree* tree, const phVec4* center, float radius, const phMat44* box,
                         const phVec4* boxCenter, int32_t* outCount, uint32_t* outPolygons) {
    Code::FindInBox(tree, center, radius, box, boxCenter, outCount, outPolygons);
}

/** @ 0x82299348 | size: 0x15C */
void phOctree::FindWithVertices(const phPolytree* tree, const phVec4* center, float radius, const phMat44* box,
                                const phVec4* boxCenter, int32_t* outCount, uint32_t* outPolygons,
                                int32_t* outVertexCount, uint32_t* outVertices, uint8_t withBox) {
    Code::FindWithVertices(tree, center, radius, box, boxCenter, outCount, outPolygons, outVertexCount, outVertices,
                           withBox);
}

/** @ 0x82299FF0 | size: 0x94 */
void phOctree::ChildBox(const phPolytreeCell* /*cell*/, int index, float* outMin, float* outMax, const float* boxMin,
                        const float* boxMax, const float* middle) {
    Code::ChildBox(index, outMin, outMax, boxMin, boxMax, middle);
}

/** @ 0x8229AA70 | size: 0x794 */
void phOctree::ListPolygons(const phPolytreeCell* cell, uint8_t withBox) {
    Code::ListPolygons(cell, withBox);
}

/** @ 0x8229B208 | size: 0x128 */
void phOctree::ListVertices(const phPolytreeCell* root, int vertexCount) {
    Code::ListVertices(root, vertexCount);
}

// ── Segments ────────────────────────────────────────────────────────────────

/** @ 0x822994A8 | size: 0x498 */
bool phOctree::TestProbe(const phPolytree* tree, const phSegment* segment, phSegmentHit* hit, float maxT) {
    return Code::TestProbe(tree, segment, hit, maxT);
}

/** @ 0x82299940 | size: 0x280 */
bool phOctree::TestSegments(const phPolytree* tree, phBoundSegmentQuery* query) {
    return Code::TestSegments(tree, query);
}

/** @ 0x82299D68 | size: 0x154 */
phPolytreeCell* phOctree::FirstLeaf(const phVec4* start, const phVec4* travel, phPolytreeCell* root) {
    return Code::FirstLeaf(start, travel, root);
}

/** @ 0x8229A5C0 | size: 0x370 */
phPolytreeCell* phOctree::NextLeaf(phPolytreeCell* root, const phVec4* start, const phVec4* travel,
                                   const phVec4* inverse, float stepSize, const phVec4* boxMin,
                                   const phVec4* boxMax) {
    return Code::NextLeaf(root, start, travel, inverse, stepSize, boxMin, boxMax);
}

/** @ 0x8229A930 | size: 0x13C */
phPolytreeCell* phOctree::FindLeaf(phPolytreeCell* cell, const phVec4* point) {
    return Code::FindLeaf(cell, point);
}

// ── Construction ────────────────────────────────────────────────────────────

/** @ 0x82298FA8 | size: 0xC8 */
void phOctree::Construct(phPolytree* tree) {
    Code::Construct(tree);
}

/** @ 0x8229A278 | size: 0x1C8 */
int phOctree::ReadCell(phPolytreeCell* cell, void* tokenizer, int cellsLeft) {
    return Code::ReadCell(cell, tokenizer, cellsLeft);
}

/** @ 0x8229A440 | size: 0x17C */
void phOctree::AllocateChildren(phPolytreeCell* cell) {
    Code::AllocateChildren(cell);
}


/** @ 0x8229A1F0 | size: 0x84. Also frees the arrays below. */
void phOctree::FreeChildren(phPolytreeCell* cell) {
    if (cell->IsLeaf() || cell->m_pChildren == 0) {
        return;
    }
    uint32_t* block = phGuestPtr<uint32_t>(cell->m_pChildren) - 1;
    for (int i = static_cast<int>(*block) - 1; i >= 0; i--) {
        FreeChildren(cell->Child(i));
    }
    rage_free(block);
}

static bool s_searchIsAllocated = false;  // @ 0x82606599

/** @ 0x8229A0E0 | size: 0x110. Makes the lists for the searches, once for all octrees. */
void phOctree_AllocateSearch() {
    typedef phPolytreeWork<phOctree> Work;
    const int kCapacity = 16000;
    Work::polygons = phGuestPtr<uint16_t>(phHeap_Allocate(kCapacity * 2));
    Work::polygonIsListed = phGuestPtr<uint8_t>(phHeap_Allocate(kCapacity / 8));
    phOctree::s_maxPolygons = kCapacity;
    Work::polygonCount = 0;
    Work::vertices = phGuestPtr<uint16_t>(phHeap_Allocate(kCapacity * 2));
    Work::vertexIsListed = phGuestPtr<uint8_t>(phHeap_Allocate(kCapacity / 8));
    s_maxVertices = kCapacity;
    Work::vertexCount = 0;
    s_searchIsAllocated = true;
}

// ── Trees in a resource ─────────────────────────────────────────────────────

/** @ 0x82299BC0 | size: 0x1AC */
void phOctree::ConstructTreePointer(uint32_t* pointer) {
    Code::ConstructTreePointer(pointer);
}

/** @ 0x82299EC0 | size: 0x130 */
void phOctree::ConstructCellPointer(uint32_t* cell) {
    Code::ConstructCellPointer(cell);
}

/** @ 0x8229B330 | size: 0xE8 */
void phOctree::PlaceCell(phPolytreeCell* cell, const grcResourceMap* map) {
    Code::PlaceCell(cell, map);
}
