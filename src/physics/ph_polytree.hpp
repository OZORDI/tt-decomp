/**
 * ph_polytree.hpp — phPolytree, the tree of cells that sorts the polygons of a
 * mesh by place. Private to src/physics.
 *
 * phBoundOctree divides a cell into eight, phBoundQuadtree only x and z into
 * four. The original has the code twice; here it is one template, and
 * ph_octree.cpp and ph_quadtree.cpp have its two instances.
 */
#pragma once

#include "ph_archetype_internal.hpp"
#include "ph_bound_geometry.hpp"
#include "ph_bound_load.hpp"
#include "ph_heap.hpp"
#include "ph_resource.hpp"
#include "ph_segment_tests.hpp"

#include <cmath>
#include <cstring>

extern "C" void* rage_Alloc(uint32_t size);  // @ 0x820DEC88
extern "C" void rage_free(void* block);      // @ 0x820C00C0
void phMatrix34TransposeMultiply(float* matrix, const float* parent);  // @ 0x821181C8
void FixupResourcePointer(void* node);       // @ 0x82121B00 (was snListNode_Init), relocates one pointer; leaves it alone outside a resource

// ── Layout ──────────────────────────────────────────────────────────────────

/**
 * A cell. Bit 0 of the word tells a leaf from a pointer to the children. The original stores the two numbers of a
 * leaf as halves; here they are parts of the word, so that the bit is the same one in either byte order.
 */
union phPolytreeCell {
    uint32_t m_pChildren;  // phPolytreeCell[]; the word before the array is its length
    uint32_t m_leaf;       // place of the first polygon in phPolytree::m_pIndices << 16 | number of polygons * 2 + 1

    bool IsLeaf() const { return (m_leaf & 1) != 0; }
    int  FirstPolygon() const { return static_cast<int>(m_leaf >> 16); }
    int  PolygonCount() const { return static_cast<int>((m_leaf & 0xFFFF) >> 1); }
    phPolytreeCell* Child(int index) const {
        return phGuestPtr<phPolytreeCell>(m_pChildren + index * static_cast<uint32_t>(sizeof(phPolytreeCell)));
    }
    void SetLeaf(uint32_t firstPolygon, uint32_t polygonCount) {
        m_leaf = (firstPolygon << 16) | ((polygonCount << 1) & 0xFFFF) | 1;
    }
    void SetEmpty() { SetLeaf(0xFFFF, 0); }
};
static_assert(sizeof(phPolytreeCell) == 4, "phPolytreeCell");

struct phPolytree {
    uint32_t m_pRoot;         // +0x00  phPolytreeCell
    uint32_t m_pBound;        // +0x04  phBoundGeomCullable
    int32_t  m_polygonCount;  // +0x08
    int32_t  m_vertexCount;   // +0x0C
    uint32_t m_pIndices;      // +0x10  uint16_t[], the polygons of the leaves
    int32_t  m_indexCount;    // +0x14
    float    m_stepSize;      // +0x18  a segment walk goes half of this into the next cell
    uint8_t  m_paddingAfterStepSize[4];  // +0x1C
    phVec4   m_boxMin;        // +0x20
    phVec4   m_boxMax;        // +0x30
    int32_t  m_maxHeight;     // +0x40  only for the tools, as the next two
    int32_t  m_maxPerCell;    // +0x44  polygons
    float    m_maxDuplication;  // +0x48  how often a polygon may be listed on average
    uint32_t m_reservedAfterMaxDuplication;  // +0x4C  only cleared, purpose unknown
};
PH_CHECK_OFFSET(phPolytree, m_boxMin, 0x20);
static_assert(sizeof(phPolytree) == 0x50, "phPolytree");

/** Whether a point is in a box, borders included. */
bool phBox_ContainsPoint(const float* point, const float* boxMin, const float* boxMax);  // @ 0x82297128

void phPolytree_Configure(phPolytree* tree, int indexCount, int maxHeight, int maxPerCell, float maxDuplication);  // @ 0x82299070

/** World to the space of a matrix. The vector code leaves y in w. */
inline phVec4 phTree_ToLocal(const phMat44& matrix, const phVec4& point) {
    phVec4 local = phUnrotate(matrix, point - matrix.row[3]);
    local.w = local.y;
    return local;
}

// ── Work space ──────────────────────────────────────────────────────────────

/** An array that owns its memory. Each kind of tree has one that nothing uses. */
template <class Tree> struct phPolytreeArray {
    int32_t m_capacity;   // +0x00  0: the items are not owned
    int32_t m_count;      // +0x04
    void*   m_pItems;     // +0x08
    int32_t m_reservedAfterItems;  // +0x0C  only cleared, purpose unknown
    int32_t m_reservedAtEnd;  // +0x10  only cleared, purpose unknown

    phPolytreeArray() { Reset(); }
    ~phPolytreeArray() { Reset(); }

    /**
     * phPolytreeArray<phOctree>::Reset @ 0x8229A088 | size: 0x54
     * phPolytreeArray<phQuadtree>::Reset @ 0x822BB3B0 | size: 0x54
     * The pointer stays.
     */
    void Reset() {
        if (m_capacity > 0) {
            rage_free(m_pItems);
        }
        m_count = 0;
        m_capacity = 0;
        m_reservedAfterItems = 0;
        m_reservedAtEnd = 0;
    }
};

/** One set for each kind of tree, in ph_octree.cpp and ph_quadtree.cpp. */
template <class Tree> struct phPolytreeWork {
    // Tree that is loaded or searched.
    static uint32_t bound;
    static uint16_t* indices;
    static int32_t indexCount;
    static int32_t loadPosition;

    // Result of a search: polygons, their corners, and a bit for each one that is listed.
    static uint16_t* polygons;
    static int32_t polygonCount;
    static uint8_t* polygonIsListed;
    static uint16_t* vertices;
    static int32_t vertexCount;
    static uint8_t* vertexIsListed;

    // Search with a sphere and a box around the same place.
    static int32_t depth;
    static float radiusSq;
    static phVec4 center;
    static phVec4 boxCenter;
    static phMat44 box;                         // half size in row 3
    static phVec4 cellMax[20];                  // by depth
    static phVec4 cellMin[20];

    // Walk along a segment.
    static phPolytreeCell* walkCell;
    static float walkT;
    static int32_t walkBox;                     // index in the next two
    static phVec4 walkMin[2];
    static phVec4 walkMax[2];
    static phVec4 walkStart;
    static phVec4 walkEnd;

    // Statistics.
    static int32_t probeCount;
    static int32_t cellCount;
    static int32_t testCount;
    static int32_t hitCount;
};

/** Sets the bit of `index` and returns its old value. */
inline bool phBitSet_TestAndSet(uint8_t* bits, int index) {
    const uint8_t mask = static_cast<uint8_t>(1 << (index & 7));
    const bool wasSet = (bits[index >> 3] & mask) != 0;
    bits[index >> 3] |= mask;
    return wasSet;
}

// ── Code ────────────────────────────────────────────────────────────────────

/**
 * `Tree` gives the kind of tree:
 *   kChildCount
 *   kAxisCount, kAxis[]  the axes that a cell is divided along, as numbers of floats in a vector
 *   kAxisBit[]           for these axes: the bit of a child's index that is set in the upper half
 *   kSearchOrder[]       in which order the children are searched, as the bits in which they differ from
 *                        the child that has the center; the one that differs in all bits is not listed
 *   kStopsBehindStart    whether a walk ends when the cell lies behind the start of the segment
 *   kChecksChildren      whether a divided cell may lack children, because there was no memory for them
 * and the functions of the instance, which call each other through it.
 */
template <class Tree> struct phPolytreeCode {
    typedef phPolytreeWork<Tree> Work;

    // ── Search ──────────────────────────────────────────────────────────────

    /** The box of child `index` of a cell. */
    static void ChildBox(int index, float* outMin, float* outMax, const float* boxMin, const float* boxMax,
                         const float* middle) {
        outMin[1] = boxMin[1];
        outMax[1] = boxMax[1];
        for (int i = 0; i < Tree::kAxisCount; i++) {
            const int axis = Tree::kAxis[i];
            const bool isUpper = (index & Tree::kAxisBit[i]) != 0;
            outMin[axis] = isUpper ? middle[axis] : boxMin[axis];
            outMax[axis] = isUpper ? boxMax[axis] : middle[axis];
        }
    }

    static bool TouchesBox(int polygonIndex) {
        const phBoundPolyhedron* bound = phGuestPtr<const phBoundPolyhedron>(Work::bound);
        const phPolygonLayout* polygon = phGuestPtr<const phPolygonLayout>(bound->m_pPolygons) + polygonIndex;
        const phVec4* vertices = phGuestPtr<const phVec4>(bound->m_pVertices);
        const phVec4* fourth = polygon->m_vertex[3] != 0 ? &vertices[polygon->m_vertex[3]] : nullptr;
        return phPolygon_TouchesBox(&vertices[polygon->m_vertex[0]], &vertices[polygon->m_vertex[1]],
                                    &vertices[polygon->m_vertex[2]], fourth,
                                    reinterpret_cast<const phVec4*>(polygon), &Work::boxCenter, &Work::box,
                                    &Work::box.row[3].x);
    }

    /** Square of the distance to the child that differs from the nearest one in the given bits. */
    static float SumDistances(int difference, const float* toNear, const float* toFar) {
        float sum = 0.0f;
        for (int i = Tree::kAxisCount - 1; i >= 0; i--) {
            sum += (difference & Tree::kAxisBit[i]) != 0 ? toFar[i] : toNear[i];
        }
        return sum;
    }

    /** Lists the polygons of the leaves that the sphere touches, and with `withBox` only those that touch the box. */
    static void ListPolygons(const phPolytreeCell* cell, uint8_t withBox) {
        Work::depth++;
        if (cell->IsLeaf()) {
            int count = Work::polygonCount;
            for (int i = 0; count < Tree::MaxPolygons() && i < cell->PolygonCount(); i++) {
                const int polygon = Work::indices[cell->FirstPolygon() + i];
                if (phBitSet_TestAndSet(Work::polygonIsListed, polygon) || (withBox && !TouchesBox(polygon))) {
                    continue;
                }
                Work::polygons[count] = static_cast<uint16_t>(polygon);
                Work::polygonCount = ++count;
            }
            Work::depth--;
            return;
        }

        // Squares of the distances to the half of the cell that has the center, and to the other half.
        const float* center = &Work::center.x;
        const phVec4 middle = phScale3(Work::cellMax[Work::depth] + Work::cellMin[Work::depth], 0.5f);
        float toNear[3];
        float toFar[3];
        int nearChild = 0;
        for (int i = 0; i < Tree::kAxisCount; i++) {
            const int axis = Tree::kAxis[i];
            const float offset = center[axis] - (&middle.x)[axis];
            const float outside = offset > 0.0f ? center[axis] - (&Work::cellMax[Work::depth].x)[axis]
                                                : (&Work::cellMin[Work::depth].x)[axis] - center[axis];
            nearChild |= offset > 0.0f ? Tree::kAxisBit[i] : 0;
            toNear[i] = outside > 0.0f ? outside * outside : 0.0f;
            toFar[i] = offset * offset;
        }
        int children[Tree::kChildCount];
        int childCount = 0;
        if (SumDistances(Tree::kChildCount - 1, toNear, toFar) < Work::radiusSq) {
            while (childCount < Tree::kChildCount) {
                children[childCount] = childCount;
                childCount++;
            }
        } else {
            for (int difference : Tree::kSearchOrder) {
                if (SumDistances(difference, toNear, toFar) < Work::radiusSq) {
                    children[childCount++] = nearChild ^ difference;
                }
            }
        }
        for (int i = 0; i < childCount; i++) {
            const int index = children[i];
            const phPolytreeCell* child = cell->Child(index);
            if (Tree::kChecksChildren && child == nullptr) {
                continue;
            }
            const int depth = Work::depth;
            Tree::ChildBox(cell, index, &Work::cellMin[depth + 1].x, &Work::cellMax[depth + 1].x,
                           &Work::cellMin[depth].x, &Work::cellMax[depth].x, &middle.x);
            Tree::ListPolygons(child, withBox);
        }
        Work::depth--;
    }

    static void StartSearch(const phPolytree* tree, const phVec4* center, float radius) {
        Work::center = *center;
        Work::radiusSq = radius * radius;
        Work::polygonCount = 0;
        memset(Work::polygonIsListed, 0, (tree->m_polygonCount + 7) >> 3);
        Work::bound = tree->m_pBound;
        Work::depth = -1;
        Work::cellMax[0] = tree->m_boxMax;
        Work::cellMin[0] = tree->m_boxMin;
        Work::indices = phGuestPtr<uint16_t>(tree->m_pIndices);
    }

    static void EndSearch() {
        Work::bound = 0;
        Work::indices = nullptr;
    }

    static void FindInSphere(const phPolytree* tree, const phVec4* center, float radius, int32_t* outCount,
                             uint32_t* outPolygons) {
        StartSearch(tree, center, radius);
        Tree::ListPolygons(phGuestPtr<phPolytreeCell>(tree->m_pRoot), 0);
        *outCount = Work::polygonCount;
        *outPolygons = phGuestAddress(Work::polygons);
        EndSearch();
    }

    static void FindInBox(const phPolytree* tree, const phVec4* center, float radius, const phMat44* box,
                          const phVec4* boxCenter, int32_t* outCount, uint32_t* outPolygons) {
        Work::box = *box;
        Work::boxCenter = *boxCenter;
        StartSearch(tree, center, radius);
        Tree::ListPolygons(phGuestPtr<phPolytreeCell>(tree->m_pRoot), 1);
        *outCount = Work::polygonCount;
        *outPolygons = phGuestAddress(Work::polygons);
        EndSearch();
    }

    /** Also gives the corners of the polygons. `withBox` 0 looks at the sphere alone. */
    static void FindWithVertices(const phPolytree* tree, const phVec4* center, float radius, const phMat44* box,
                                 const phVec4* boxCenter, int32_t* outCount, uint32_t* outPolygons,
                                 int32_t* outVertexCount, uint32_t* outVertices, uint8_t withBox) {
        Work::box = *box;
        Work::boxCenter = *boxCenter;
        StartSearch(tree, center, radius);
        Tree::ListPolygons(phGuestPtr<phPolytreeCell>(tree->m_pRoot), withBox);
        Tree::ListVertices(phGuestPtr<phPolytreeCell>(tree->m_pRoot), tree->m_vertexCount);
        *outCount = Work::polygonCount;
        *outPolygons = phGuestAddress(Work::polygons);
        *outVertexCount = Work::vertexCount;
        *outVertices = phGuestAddress(Work::vertices);
        EndSearch();
    }

    /** Lists the corners of the listed polygons, each once. */
    static void ListVertices(const phPolytreeCell* /*root*/, int vertexCount) {
        memset(Work::vertexIsListed, 0, (vertexCount + 7) >> 3);
        Work::vertexCount = 0;
        if (Work::polygonCount <= 0) {
            return;
        }
        const phBoundPolyhedron* bound = phGuestPtr<const phBoundPolyhedron>(Work::bound);
        const phPolygonLayout* polygons = phGuestPtr<const phPolygonLayout>(bound->m_pPolygons);
        int count = 0;
        for (int i = 0; i < Work::polygonCount; i++) {
            const phPolygonLayout& polygon = polygons[Work::polygons[i]];
            for (int side = phPolygonLayout_VertexCount(polygon) - 1; side >= 0; side--) {
                const uint16_t vertex = polygon.m_vertex[side];
                if (!phBitSet_TestAndSet(Work::vertexIsListed, vertex)) {
                    Work::vertices[count++] = vertex;
                }
            }
        }
        Work::vertexCount = count;
    }

    // ── Walk along a segment ────────────────────────────────────────────────

    /** The leaf at a point inside `root`, whose box is the current one. */
    static phPolytreeCell* FindLeaf(phPolytreeCell* root, const phVec4* point) {
        phPolytreeCell* cell = root;
        while (!cell->IsLeaf()) {
            const phVec4& boxMin = Work::walkMin[Work::walkBox];
            const phVec4& boxMax = Work::walkMax[Work::walkBox];
            float middle[4];
            int index = 0;
            for (int i = 0; i < Tree::kAxisCount; i++) {
                const int axis = Tree::kAxis[i];
                middle[axis] = ((&boxMax.x)[axis] + (&boxMin.x)[axis]) * 0.5f;
                index |= std::signbit(middle[axis] - (&point->x)[axis]) ? Tree::kAxisBit[i] : 0;
            }
            const int next = 1 - Work::walkBox;
            Tree::WalkToChildBox(root, index, &Work::walkMin[next].x, &Work::walkMax[next].x, &boxMin.x, &boxMax.x,
                                 middle);
            Work::walkBox = next;
            cell = cell->Child(index);
        }
        Work::walkCell = cell;
        return cell;
    }

    /** The leaf where a segment starts or enters the tree, or null. */
    static phPolytreeCell* FirstLeaf(const phVec4* start, const phVec4* travel, phPolytreeCell* root) {
        Work::walkT = 0.0f;
        const phVec4& boxMin = Work::walkMin[Work::walkBox];
        const phVec4& boxMax = Work::walkMax[Work::walkBox];
        if (phBox_ContainsPoint(&start->x, &boxMin.x, &boxMax.x)) {
            return Tree::FindLeaf(root, start);
        }
        const phVec4 middle = phScale3(boxMax + boxMin, 0.5f);
        const phVec4 fromMiddle = *start - middle;
        const phVec4 halfSize = boxMax - middle;
        float enter;
        float leave;
        if (phBox_ClipLine(&fromMiddle.x, &travel->x, &halfSize.x, &enter, &leave) && !(enter > 1.0f) &&
            !(leave < 0.0f)) {
            const phVec4 point = phAddScaled(*start, *travel, enter);
            return Tree::FindLeaf(root, &point);
        }
        Work::walkCell = nullptr;
        return nullptr;
    }

    /**
     * The leaf after the current one, or null at the end of the segment or of
     * the tree. `inverse` has 1 / travel. The search starts again at the root,
     * for a point a little behind the side where the segment leaves the cell.
     */
    static phPolytreeCell* NextLeaf(phPolytreeCell* root, const phVec4* start, const phVec4* travel,
                                    const phVec4* inverse, float stepSize, const phVec4* boxMin,
                                    const phVec4* boxMax) {
        float leave[Tree::kAxisCount];
        bool isPastEnd = true;
        bool isBehindStart = true;
        for (int i = 0; i < Tree::kAxisCount; i++) {
            const int axis = Tree::kAxis[i];
            const float along = (&travel->x)[axis];
            if (along == 0.0f) {
                leave[i] = 2.0f;
            } else {
                const phVec4& side = along > 0.0f ? Work::walkMax[Work::walkBox] : Work::walkMin[Work::walkBox];
                leave[i] = ((&side.x)[axis] - (&start->x)[axis]) * (&inverse->x)[axis];
            }
            isPastEnd = isPastEnd && leave[i] >= 1.0f;
            isBehindStart = isBehindStart && leave[i] <= 0.0f;
        }
        if (isPastEnd || (Tree::kStopsBehindStart && isBehindStart)) {
            Work::walkCell = nullptr;
            return nullptr;
        }

        int first = 0;
        while (first < Tree::kAxisCount - 1) {
            bool isFirst = true;
            for (int i = first + 1; i < Tree::kAxisCount; i++) {
                isFirst = isFirst && leave[first] < leave[i];
            }
            if (isFirst) {
                break;
            }
            first++;
        }
        float t = leave[first];
        if (t <= Work::walkT) {
            t += 1e-4f;
        }
        phVec4 point = phAddScaled(*start, *travel, t);
        const int axis = Tree::kAxis[first];
        if ((&travel->x)[axis] >= 0.0f) {
            (&point.x)[axis] = stepSize * 0.5f + (&point.x)[axis];
        } else {
            (&point.x)[axis] = (&point.x)[axis] - stepSize * 0.5f;
        }
        if (t < 0.0f || t > 1.0f || !phBox_ContainsPoint(&point.x, &boxMin->x, &boxMax->x)) {
            Work::walkCell = nullptr;
            return nullptr;
        }
        Work::walkT = t;
        Work::walkMin[0] = *boxMin;
        Work::walkMax[0] = *boxMax;
        Work::walkBox = 0;
        return Tree::FindLeaf(root, &point);
    }

    /**
     * First polygon that a segment enters before `maxT`. A hit counts when it
     * lies in the leaf that is being looked at, because another leaf may have an
     * earlier one. Without `hit` any polygon will do.
     */
    static bool TestProbe(const phPolytree* tree, const phSegment* segment, phSegmentHit* hit, float maxT) {
        phBoundPolyhedron* bound = phGuestPtr<phBoundPolyhedron>(tree->m_pBound);
        const phPolygonLayout* polygons = phGuestPtr<const phPolygonLayout>(bound->m_pPolygons);
        const phVec4* vertices = phGuestPtr<const phVec4>(bound->m_pVertices);
        Work::walkStart = segment->start;
        Work::walkEnd = segment->end;
        Work::indices = phGuestPtr<uint16_t>(tree->m_pIndices);
        const phVec4 travel = segment->end - segment->start;
        phSegmentHit polygonHit;
        phSegmentHit_Reset(&polygonHit);
        memset(Work::polygonIsListed, 0, (tree->m_polygonCount + 7) >> 3);

        phVec4 inverse;
        phVec3_InvertSafe(&inverse.x, &travel.x);
        Work::walkBox = 0;
        Work::probeCount++;
        Work::walkMin[0] = tree->m_boxMin;
        Work::walkMax[0] = tree->m_boxMax;
        const phVec4 boxMin = tree->m_boxMin;
        const phVec4 boxMax = tree->m_boxMax;
        phPolytreeCell* const root = phGuestPtr<phPolytreeCell>(tree->m_pRoot);
        phPolytreeCell* cell = tree->m_polygonCount != 0 ? Tree::FirstLeaf(&segment->start, &travel, root) : nullptr;
        const phPolytreeCell* previous = nullptr;
        const phPolytreeCell* beforePrevious = nullptr;
        bool isFound = false;
        bool hasHit = false;
        while (cell != nullptr) {
            Work::cellCount++;
            if (cell == beforePrevious) {
                rage_DebugLog("phPolytree::TestProbe() precision error");
                return false;
            }
            for (int i = 0; i < cell->PolygonCount(); i++) {
                const int index = Work::indices[cell->FirstPolygon() + i];
                if (phBitSet_TestAndSet(Work::polygonIsListed, index)) {
                    // Tested in an earlier leaf; the hit may be in this one.
                    if (hit != nullptr && hasHit && hit->m_part == index && hit->m_t <= 1.0f) {
                        isFound = true;
                    }
                    continue;
                }
                Work::testCount++;
                if (!phPolygonLayout_TestSegment(&polygons[index], vertices, segment,
                                                 hit != nullptr ? &polygonHit : nullptr, maxT)) {
                    continue;
                }
                isFound = true;
                hasHit = true;
                if (hit == nullptr) {
                    return true;
                }
                hit->m_position = polygonHit.m_position;
                hit->m_normal = polygonHit.m_normal;
                hit->m_t = polygonHit.m_t;
                hit->m_depth = polygonHit.m_depth;
                hit->m_reservedAfterMaterial = polygonHit.m_reservedAfterMaterial;
                hit->m_part = static_cast<uint16_t>(index);
                hit->m_feature = polygonHit.m_feature;
                hit->m_startsOutside = polygonHit.m_startsOutside;
                hit->m_compositePart = polygonHit.m_compositePart;
                hit->m_materialId = polygonHit.m_materialId;
                hit->m_materialId = bound->GetMaterialId(hit->m_materialId);
                Work::hitCount++;
                maxT = hit->m_t;
            }
            if (isFound) {
                const float* position = &hit->m_position.x;
                const float* cellMin = &Work::walkMin[Work::walkBox].x;
                const float* cellMax = &Work::walkMax[Work::walkBox].x;
                bool isInside = true;
                for (int axis = 0; axis < 3; axis++) {
                    isInside = isInside && position[axis] >= cellMin[axis] - 1e-6f &&
                               position[axis] <= cellMax[axis] + 1e-6f;
                }
                if (isInside) {
                    return true;
                }
                isFound = false;
            }
            beforePrevious = previous;
            previous = cell;
            cell = Tree::NextLeaf(root, &segment->start, &travel, &inverse, tree->m_stepSize, &boxMin, &boxMax);
        }
        return isFound;
    }

    /**
     * The same for a batch of segments. A box around them selects the polygons for
     * all. Without a hit record any hit ends the test, and its segment is not listed.
     */
    static bool TestSegments(const phPolytree* tree, phBoundSegmentQuery* query) {
        phMat44 box = query->m_box;
        box.row[3] = query->m_boxCenter;
        phMatrix34TransposeMultiply(&box.row[0].x, &phGuestPtr<phMat44>(query->m_pMatrix)->row[0].x);
        const phVec4 center = box.row[3];
        box.row[3] = query->m_box.row[3];
        int32_t polygonCount;
        uint32_t listed;
        Tree::FindInBox(tree, &center, query->m_boxRadius, &box, &center, &polygonCount, &listed);

        phBoundPolyhedron* bound = phGuestPtr<phBoundPolyhedron>(tree->m_pBound);
        const phPolygonLayout* polygons = phGuestPtr<const phPolygonLayout>(bound->m_pPolygons);
        const phVec4* vertices = phGuestPtr<const phVec4>(bound->m_pVertices);
        query->m_hitCount = 0;
        for (int i = 0; i < query->m_segmentCount; i++) {
            const phSegment* segment = phGuestPtr<phSegment>(phGuestPtr<uint32_t>(query->m_pSegments)[i]);
            const phMat44& matrix = *phGuestPtr<phMat44>(query->m_pMatrix);
            const phSegment local = {phTree_ToLocal(matrix, segment->start), phTree_ToLocal(matrix, segment->end)};
            bool isHit = false;
            for (int k = 0; k < polygonCount; k++) {
                const uint16_t index = phGuestPtr<const uint16_t>(listed)[k];
                const uint32_t record = query->m_pHits != 0 ? phGuestPtr<uint32_t>(query->m_pHits)[i] : 0;
                phSegmentHit* hit = phGuestPtr<phSegmentHit>(record);
                const float maxT = hit != nullptr ? hit->m_t : 2.0f;
                if (!phPolygonLayout_TestSegment(&polygons[index], vertices, &local, hit, maxT)) {
                    continue;
                }
                if (hit == nullptr) {
                    return true;
                }
                hit->m_materialId = bound->GetMaterialId(hit->m_materialId);
                hit->m_part = index;
                isHit = true;
            }
            if (isHit) {
                phGuestPtr<uint16_t>(query->m_pHitIndices)[query->m_hitCount++] = static_cast<uint16_t>(i);
            }
        }
        return query->m_hitCount > 0;
    }

    // ── Construction ────────────────────────────────────────────────────────

    /** An array of empty leaves, with its length in the word before. */
    static void AllocateChildren(phPolytreeCell* cell) {
        const uint32_t block = phHeap_Allocate((Tree::kChildCount + 1) * sizeof(phPolytreeCell));
        if (block == 0) {
            cell->m_pChildren = 0;
            return;
        }
        *phGuestPtr<uint32_t>(block) = Tree::kChildCount;
        phPolytreeCell* children = phGuestPtr<phPolytreeCell>(block) + 1;
        for (int i = 0; i < Tree::kChildCount; i++) {
            children[i].SetEmpty();
        }
        cell->m_pChildren = phGuestAddress(children);
    }

    /** Constructor. The tree stays empty until Configure and ReadCell. */
    static void Construct(phPolytree* tree) {
        Tree::ConstructCellPointer(&tree->m_pRoot);
        FixupResourcePointer(&tree->m_pBound);
        tree->m_pBound = 0;
        tree->m_pIndices = 0;
        tree->m_stepSize = 0.0f;
        const uint32_t root = phHeap_Allocate(sizeof(phPolytreeCell));
        if (root != 0) {
            phGuestPtr<phPolytreeCell>(root)->SetEmpty();
        }
        tree->m_pRoot = root;
        tree->m_maxDuplication = 3.0f;
        tree->m_maxHeight = 8;
        tree->m_maxPerCell = 15;
        tree->m_reservedAfterMaxDuplication = 0;
    }

    /**
     * Reads a cell and those below it: "s" for a divided cell, or "t N" and N polygons.
     * Returns `cellsLeft` less them.
     */
    static int ReadCell(phPolytreeCell* cell, void* tokenizer, int cellsLeft) {
        if (fiAsciiTokenizer_CheckToken(tokenizer, "s", true)) {
            Tree::AllocateChildren(cell);
            cellsLeft--;
            for (int i = 0; i < Tree::kChildCount; i++) {
                phPolytreeCell* child = cell->Child(i);
                if (!Tree::kChecksChildren || child != nullptr) {
                    cellsLeft = Tree::ReadCell(child, tokenizer, cellsLeft);
                } else {  // out of memory: read and forget
                    phPolytreeCell skipped;
                    skipped.SetEmpty();
                    cellsLeft = Tree::ReadCell(&skipped, tokenizer, cellsLeft);
                    Tree::FreeChildren(&skipped);
                }
            }
            return cellsLeft;
        }
        fiAsciiTokenizer_CheckToken(tokenizer, "t", true);
        const uint32_t polygonCount = static_cast<uint32_t>(phTokenizer_GetInt(tokenizer));
        cell->SetLeaf(static_cast<uint32_t>(Work::loadPosition), polygonCount);
        Work::loadPosition += cell->PolygonCount();
        for (int i = 0; i < cell->PolygonCount(); i++) {
            const uint16_t polygon = static_cast<uint16_t>(phTokenizer_GetInt(tokenizer));
            Work::indices[cell->FirstPolygon() + i] = polygon;
        }
        return cellsLeft - 1;
    }

    /** Makes the tree of a bound and reads its cells. The limits are kept for the tools. */
    static void Load(phBoundGeomCullable* bound, void* tokenizer, int cellCount, int indexCount, int maxHeight,
                     int maxPerCell, float maxDuplication, const phVec4* boxMin, const phVec4* boxMax) {
        phPolytree* tree = phGuestPtr<phPolytree>(phHeap_Allocate(sizeof(phPolytree)));
        if (tree != nullptr) {
            Tree::Construct(tree);
        }
        bound->m_pTree = phGuestAddress(tree);
        phPolytree_Configure(tree, indexCount, maxHeight, maxPerCell, maxDuplication);
        tree->m_pBound = phGuestAddress(bound);
        tree->m_polygonCount = static_cast<int32_t>(bound->m_polygonCount);
        tree->m_vertexCount = static_cast<int32_t>(bound->m_vertexCount);
        tree->m_boxMin = *boxMin;
        tree->m_boxMax = *boxMax;
        Work::loadPosition = 0;
        Work::indices = phGuestPtr<uint16_t>(tree->m_pIndices);
        Work::indexCount = tree->m_indexCount;
        tree->m_stepSize = phBoundLoad_NamedFloat(tokenizer);
        Tree::ReadCell(phGuestPtr<phPolytreeCell>(tree->m_pRoot), tokenizer, cellCount);
    }

    // ── Trees in a resource ─────────────────────────────────────────────────

    /** Relocates the pointers of a cell and of those below it. */
    static void PlaceCell(phPolytreeCell* cell, const grcResourceMap* map) {
        if (cell->IsLeaf()) {
            return;
        }
        phResource_Fixup(&cell->m_pChildren, map);
        for (int i = 0; i < Tree::kChildCount; i++) {
            phPolytreeCell* child = cell->Child(i);
            if (child != nullptr) {
                Tree::PlaceCell(child, map);
            }
        }
    }

    /** Relocates the pointer to a cell and what it points to, or clears it outside a resource. */
    static void ConstructCellPointer(uint32_t* cell) {
        if (!phResource_IsLoading(cell)) {
            *cell = 0;
            return;
        }
        phResource_Fixup(cell, grcResourceMap::GetCurrent());
        const grcResourceMap* map = grcResourceMap::GetCurrent();
        if (*cell != 0) {
            Tree::PlaceCell(phGuestPtr<phPolytreeCell>(*cell), map);
        }
    }

    /** The same for the pointer to a tree. */
    static void ConstructTreePointer(uint32_t* pointer) {
        if (!phResource_IsLoading(pointer)) {
            *pointer = 0;
            return;
        }
        phResource_Fixup(pointer, grcResourceMap::GetCurrent());
        const grcResourceMap* map = grcResourceMap::GetCurrent();
        if (*pointer == 0) {
            return;
        }
        phPolytree* tree = phGuestPtr<phPolytree>(*pointer);
        Tree::ConstructCellPointer(&tree->m_pRoot);
        FixupResourcePointer(&tree->m_pBound);
        phResource_Fixup(&tree->m_pIndices, map);
        Work::indices = phGuestPtr<uint16_t>(tree->m_pIndices);
        Work::bound = 0;
        Work::indexCount = tree->m_indexCount;
        Work::depth = -1;
        Work::loadPosition = 0;
    }
};

// ── Instances ───────────────────────────────────────────────────────────────

struct phOctree {
    static const int kChildCount = 8;
    static const int kAxisCount = 3;
    static constexpr int kAxis[] = {0, 1, 2};
    static constexpr int kAxisBit[] = {1, 4, 2};
    static constexpr int kSearchOrder[] = {5, 3, 6, 1, 4, 2, 0};
    static const bool kStopsBehindStart = true;
    static const bool kChecksChildren = true;

    static void Construct(phPolytree* tree);                                                 // @ 0x82298FA8
    static void FindInSphere(const phPolytree* tree, const phVec4* center, float radius, int32_t* outCount,
                             uint32_t* outPolygons);                                         // @ 0x82299138
    static void FindInBox(const phPolytree* tree, const phVec4* center, float radius, const phMat44* box,
                          const phVec4* boxCenter, int32_t* outCount, uint32_t* outPolygons);  // @ 0x82299218
    static void FindWithVertices(const phPolytree* tree, const phVec4* center, float radius, const phMat44* box,
                                 const phVec4* boxCenter, int32_t* outCount, uint32_t* outPolygons,
                                 int32_t* outVertexCount, uint32_t* outVertices, uint8_t withBox);  // @ 0x82299348
    static bool TestProbe(const phPolytree* tree, const phSegment* segment, phSegmentHit* hit, float maxT);    // @ 0x822994A8
    static bool TestSegments(const phPolytree* tree, phBoundSegmentQuery* query);            // @ 0x82299940
    static void ConstructTreePointer(uint32_t* pointer);                                     // @ 0x82299BC0
    static phPolytreeCell* FirstLeaf(const phVec4* start, const phVec4* travel, phPolytreeCell* root);  // @ 0x82299D68
    static void ConstructCellPointer(uint32_t* cell);                                        // @ 0x82299EC0
    static void FreeChildren(phPolytreeCell* cell);                                          // @ 0x8229A1F0
    static int  ReadCell(phPolytreeCell* cell, void* tokenizer, int cellsLeft);              // @ 0x8229A278
    static void AllocateChildren(phPolytreeCell* cell);                                      // @ 0x8229A440
    static phPolytreeCell* NextLeaf(phPolytreeCell* root, const phVec4* start, const phVec4* travel,
                                    const phVec4* inverse, float stepSize, const phVec4* boxMin,
                                    const phVec4* boxMax);                                   // @ 0x8229A5C0
    static phPolytreeCell* FindLeaf(phPolytreeCell* cell, const phVec4* point);              // @ 0x8229A930
    static void ChildBox(const phPolytreeCell* cell, int index, float* outMin, float* outMax, const float* boxMin,
                         const float* boxMax, const float* middle);                          // @ 0x82299FF0
    static void ListPolygons(const phPolytreeCell* cell, uint8_t withBox);                   // @ 0x8229AA70
    static void ListVertices(const phPolytreeCell* root, int vertexCount);                      // @ 0x8229B208
    static void PlaceCell(phPolytreeCell* cell, const grcResourceMap* map);                  // @ 0x8229B330

    static int32_t s_maxPolygons;  // set with the lists
    static int32_t MaxPolygons() { return s_maxPolygons; }
    /** ChildBox for FindLeaf. */
    static void WalkToChildBox(const phPolytreeCell* root, int index, float* outMin, float* outMax, const float* boxMin,
                               const float* boxMax, const float* middle) {
        ChildBox(root, index, outMin, outMax, boxMin, boxMax, middle);
    }
};

/** Nothing makes the lists for quadtrees in this game, and maxPolygons stays -1: every search comes back empty. */
struct phQuadtree {
    static const int kChildCount = 4;
    static const int kAxisCount = 2;
    static constexpr int kAxis[] = {0, 2};
    static constexpr int kAxisBit[] = {1, 2};
    static constexpr int kSearchOrder[] = {1, 2, 0};
    static const bool kStopsBehindStart = false;
    static const bool kChecksChildren = false;

    static void Construct(phPolytree* tree);                                                 // @ 0x822AEF08
    static void FindInSphere(const phPolytree* tree, const phVec4* center, float radius, int32_t* outCount,
                             uint32_t* outPolygons);                                         // @ 0x822AEFD0
    static void FindInBox(const phPolytree* tree, const phVec4* center, float radius, const phMat44* box,
                          const phVec4* boxCenter, int32_t* outCount, uint32_t* outPolygons);  // @ 0x822AF0B0
    static void FindWithVertices(const phPolytree* tree, const phVec4* center, float radius, const phMat44* box,
                                 const phVec4* boxCenter, int32_t* outCount, uint32_t* outPolygons,
                                 int32_t* outVertexCount, uint32_t* outVertices, uint8_t withBox);  // @ 0x822AF1E0
    static bool TestProbe(const phPolytree* tree, const phSegment* segment, phSegmentHit* hit, float maxT);    // @ 0x822AF340
    static bool TestSegments(const phPolytree* tree, phBoundSegmentQuery* query);            // @ 0x822AF7D8
    static void ConstructTreePointer(uint32_t* pointer);                                     // @ 0x822AFA58
    static phPolytreeCell* FirstLeaf(const phVec4* start, const phVec4* travel, phPolytreeCell* root);  // @ 0x822AFC00
    static void ConstructCellPointer(uint32_t* cell);                                        // @ 0x822AFD58
    static void FreeChildren(phPolytreeCell* cell);                                          // @ 0x822BB408
    static int  ReadCell(phPolytreeCell* cell, void* tokenizer, int cellsLeft);              // @ 0x822BB550
    static void AllocateChildren(phPolytreeCell* cell);                                      // @ 0x822BB688
    static phPolytreeCell* NextLeaf(phPolytreeCell* root, const phVec4* start, const phVec4* travel,
                                    const phVec4* inverse, float stepSize, const phVec4* boxMin,
                                    const phVec4* boxMax);                                   // @ 0x822BB788
    static phPolytreeCell* FindLeaf(phPolytreeCell* cell, const phVec4* point);              // @ 0x822BB9F0
    static void ChildBox(const phPolytreeCell* cell, int index, float* outMin, float* outMax, const float* boxMin,
                         const float* boxMax, const float* middle);                          // @ 0x822BB338
    static void ListPolygons(const phPolytreeCell* cell, uint8_t withBox);                   // @ 0x822BBB30
    static void ListVertices(const phPolytreeCell* root, int vertexCount);                      // @ 0x822BBFC8
    static void PlaceCell(phPolytreeCell* cell, const grcResourceMap* map);                  // @ 0x822BC0F0

    static int32_t MaxPolygons() { return -1; }  // so a search of the quadtree lists nothing
    /** ChildBox for FindLeaf, as part of it. */
    static void WalkToChildBox(const phPolytreeCell* /*root*/, int index, float* outMin, float* outMax,
                               const float* boxMin, const float* boxMax, const float* middle) {
        phPolytreeCode<phQuadtree>::ChildBox(index, outMin, outMax, boxMin, boxMax, middle);
    }
};
