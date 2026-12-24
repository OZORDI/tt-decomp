/**
 * ph_quadtree.cpp — the tree of rage::phBoundQuadtree, with four children for
 * each divided cell. The code is in ph_polytree.hpp.
 */

#include "ph_polytree.hpp"

typedef phPolytreeCode<phQuadtree> Code;

static phPolytreeArray<phQuadtree> s_unusedArray;    // @ 0x8262F260

// ── Search ──────────────────────────────────────────────────────────────────

/** @ 0x822AEFD0 | size: 0xDC */
void phQuadtree::FindInSphere(const phPolytree* tree, const phVec4* centre, float radius, int32_t* outCount,
                              uint32_t* outPolygons) {
    Code::FindInSphere(tree, centre, radius, outCount, outPolygons);
}

/** @ 0x822AF0B0 | size: 0x12C */
void phQuadtree::FindInBox(const phPolytree* tree, const phVec4* centre, float radius, const phMat44* box,
                           const phVec4* boxCentre, int32_t* outCount, uint32_t* outPolygons) {
    Code::FindInBox(tree, centre, radius, box, boxCentre, outCount, outPolygons);
}

/** @ 0x822AF1E0 | size: 0x15C */
void phQuadtree::FindWithVertices(const phPolytree* tree, const phVec4* centre, float radius, const phMat44* box,
                                  const phVec4* boxCentre, int32_t* outCount, uint32_t* outPolygons,
                                  int32_t* outVertexCount, uint32_t* outVertices, uint8_t withBox) {
    Code::FindWithVertices(tree, centre, radius, box, boxCentre, outCount, outPolygons, outVertexCount, outVertices,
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
void phQuadtree::ListVertices(const phPolytree* tree, int vertexCount) {
    Code::ListVertices(tree, vertexCount);
}

// ── Segments ────────────────────────────────────────────────────────────────

/** @ 0x822AF340 | size: 0x498 */
bool phQuadtree::TestSegment(const phPolytree* tree, const phSegment* segment, phSegmentHit* hit, float maxT) {
    return Code::TestSegment(tree, segment, hit, maxT);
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
