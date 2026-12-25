/**
 * ph_quadtree.cpp — the tree of rage::phBoundQuadtree, with four children for
 * each divided cell. The code is in ph_polytree.hpp.
 */

#include "ph_polytree.hpp"

// ── Work space ──────────────────────────────────────────────────────────────

template <> uint32_t phPolytreeWork<phQuadtree>::bound = 0;                         // @ 0x826065BC
template <> uint16_t* phPolytreeWork<phQuadtree>::indices = nullptr;                // @ 0x826065D4
template <> int32_t phPolytreeWork<phQuadtree>::indexCount = 0;                     // @ 0x826065D8
template <> int32_t phPolytreeWork<phQuadtree>::loadPosition = -1;                  // @ 0x825C48B8
template <> uint16_t* phPolytreeWork<phQuadtree>::polygons = nullptr;               // @ 0x826065C4
template <> int32_t phPolytreeWork<phQuadtree>::polygonCount = -1;                  // @ 0x825C48B0
template <> uint8_t* phPolytreeWork<phQuadtree>::polygonIsListed = nullptr;         // @ 0x826065C8
template <> uint16_t* phPolytreeWork<phQuadtree>::vertices = nullptr;               // @ 0x826065CC
template <> int32_t phPolytreeWork<phQuadtree>::vertexCount = -1;                   // @ 0x825C48B4
template <> uint8_t* phPolytreeWork<phQuadtree>::vertexIsListed = nullptr;          // @ 0x826065D0
template <> int32_t phPolytreeWork<phQuadtree>::depth = -1;                         // @ 0x825C48A8
template <> float phPolytreeWork<phQuadtree>::radiusSq = 0.0f;                      // @ 0x825F5BC8
template <> phVec4 phPolytreeWork<phQuadtree>::center = {};                         // @ 0x8262F290
template <> phVec4 phPolytreeWork<phQuadtree>::boxCenter = {};                      // @ 0x8262EFB0
template <> phMat44 phPolytreeWork<phQuadtree>::box = {};                           // @ 0x8262EF70
template <> phVec4 phPolytreeWork<phQuadtree>::cellMax[20] = {};                    // @ 0x8262EFC0
template <> phVec4 phPolytreeWork<phQuadtree>::cellMin[20] = {};                    // @ 0x8262F100
template <> phPolytreeCell* phPolytreeWork<phQuadtree>::walkCell = nullptr;         // @ 0x825F5BCC
template <> float phPolytreeWork<phQuadtree>::walkT = 0.0f;                         // @ 0x825F5BC4
template <> int32_t phPolytreeWork<phQuadtree>::walkBox = 0;                        // @ 0x826065C0
template <> phVec4 phPolytreeWork<phQuadtree>::walkMin[2] = {};                     // @ 0x8262EF40
template <> phVec4 phPolytreeWork<phQuadtree>::walkMax[2] = {};                     // @ 0x8262F240
template <> phVec4 phPolytreeWork<phQuadtree>::walkStart = {};                      // @ 0x8262F280
template <> phVec4 phPolytreeWork<phQuadtree>::walkEnd = {};                        // @ 0x8262EF60
template <> int32_t phPolytreeWork<phQuadtree>::probeCount = 0;                     // @ 0x8271A80C
template <> int32_t phPolytreeWork<phQuadtree>::cellCount = 0;                      // @ 0x8271A810
template <> int32_t phPolytreeWork<phQuadtree>::testCount = 0;                      // @ 0x8271A814
template <> int32_t phPolytreeWork<phQuadtree>::hitCount = 0;                       // @ 0x8271A818

typedef phPolytreeCode<phQuadtree> Code;

static phPolytreeArray<phQuadtree> s_unusedArray;    // @ 0x8262F260

// ── Search ──────────────────────────────────────────────────────────────────

/** @ 0x822AEFD0 | size: 0xDC */
void phQuadtree::FindInSphere(const phPolytree* tree, const phVec4* center, float radius, int32_t* outCount,
                              uint32_t* outPolygons) {
    Code::FindInSphere(tree, center, radius, outCount, outPolygons);
}

/** @ 0x822AF0B0 | size: 0x12C */
void phQuadtree::FindInBox(const phPolytree* tree, const phVec4* center, float radius, const phMat44* box,
                           const phVec4* boxCenter, int32_t* outCount, uint32_t* outPolygons) {
    Code::FindInBox(tree, center, radius, box, boxCenter, outCount, outPolygons);
}

/** @ 0x822AF1E0 | size: 0x15C */
void phQuadtree::FindWithVertices(const phPolytree* tree, const phVec4* center, float radius, const phMat44* box,
                                  const phVec4* boxCenter, int32_t* outCount, uint32_t* outPolygons,
                                  int32_t* outVertexCount, uint32_t* outVertices, uint8_t withBox) {
    Code::FindWithVertices(tree, center, radius, box, boxCenter, outCount, outPolygons, outVertexCount, outVertices,
                           withBox);
}

/** @ 0x822BB338 | size: 0x74 */
void phQuadtree::ChildBox(const phPolytreeCell* /*cell*/, int index, float* outMin, float* outMax, const float* boxMin,
                          const float* boxMax, const float* middle) {
    Code::ChildBox(index, outMin, outMax, boxMin, boxMax, middle);
}

/** @ 0x822BBB30 | size: 0x498 */
void phQuadtree::ListPolygons(const phPolytreeCell* cell, uint8_t withBox) {
    Code::ListPolygons(cell, withBox);
}

/** @ 0x822BBFC8 | size: 0x128 */
void phQuadtree::ListVertices(const phPolytreeCell* root, int vertexCount) {
    Code::ListVertices(root, vertexCount);
}

// ── Segments ────────────────────────────────────────────────────────────────

/** @ 0x822AF340 | size: 0x498 */
bool phQuadtree::TestProbe(const phPolytree* tree, const phSegment* segment, phSegmentHit* hit, float maxT) {
    return Code::TestProbe(tree, segment, hit, maxT);
}

/** @ 0x822AF7D8 | size: 0x280 */
bool phQuadtree::TestSegments(const phPolytree* tree, phBoundSegmentQuery* query) {
    return Code::TestSegments(tree, query);
}

/** @ 0x822AFC00 | size: 0x154 */
phPolytreeCell* phQuadtree::FirstLeaf(const phVec4* start, const phVec4* travel, phPolytreeCell* root) {
    return Code::FirstLeaf(start, travel, root);
}

/** @ 0x822BB788 | size: 0x268 */
phPolytreeCell* phQuadtree::NextLeaf(phPolytreeCell* root, const phVec4* start, const phVec4* travel,
                                     const phVec4* inverse, float stepSize, const phVec4* boxMin,
                                     const phVec4* boxMax) {
    return Code::NextLeaf(root, start, travel, inverse, stepSize, boxMin, boxMax);
}

/** @ 0x822BB9F0 | size: 0x140 */
phPolytreeCell* phQuadtree::FindLeaf(phPolytreeCell* cell, const phVec4* point) {
    return Code::FindLeaf(cell, point);
}

// ── Construction ────────────────────────────────────────────────────────────

/** @ 0x822AEF08 | size: 0xC8 */
void phQuadtree::Construct(phPolytree* tree) {
    Code::Construct(tree);
}

/** @ 0x822BB550 | size: 0x134 */
int phQuadtree::ReadCell(phPolytreeCell* cell, void* tokenizer, int cellsLeft) {
    return Code::ReadCell(cell, tokenizer, cellsLeft);
}

/** @ 0x822BB688 | size: 0xFC */
void phQuadtree::AllocateChildren(phPolytreeCell* cell) {
    Code::AllocateChildren(cell);
}


/**
 * @ 0x822BB448 | size: 0x104. Destructor that the compiler made for a cell.
 * Bit 1 of `flags` tells an array, and bit 0 frees the memory too.
 */
void* phQuadtreeCell_Delete(phPolytreeCell* cell, uint32_t flags) {
    if ((flags & 2) != 0) {
        uint32_t* block = reinterpret_cast<uint32_t*>(cell) - 1;
        for (int i = static_cast<int>(*block) - 1; i >= 0; i--) {
            phQuadtree::FreeChildren(&cell[i]);
        }
        if ((flags & 1) != 0) {
            rage_free(block);
        }
        return block;
    }
    phQuadtree::FreeChildren(cell);
    if ((flags & 1) != 0) {
        rage_free(cell);
    }
    return cell;
}

/** @ 0x822BB408 | size: 0x40 */
void phQuadtree::FreeChildren(phPolytreeCell* cell) {
    if (!cell->IsLeaf() && cell->m_pChildren != 0) {
        phQuadtreeCell_Delete(phGuestPtr<phPolytreeCell>(cell->m_pChildren), 3);
    }
}

// ── Trees in a resource ─────────────────────────────────────────────────────

/** @ 0x822AFA58 | size: 0x1AC */
void phQuadtree::ConstructTreePointer(uint32_t* pointer) {
    Code::ConstructTreePointer(pointer);
}

/** @ 0x822AFD58 | size: 0x130 */
void phQuadtree::ConstructCellPointer(uint32_t* cell) {
    Code::ConstructCellPointer(cell);
}

/** @ 0x822BC0F0 | size: 0xC8 */
void phQuadtree::PlaceCell(phPolytreeCell* cell, const grcResourceMap* map) {
    Code::PlaceCell(cell, map);
}
