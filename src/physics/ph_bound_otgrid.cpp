/**
 * ph_bound_otgrid.cpp — rage::phBoundOTGrid, a grid of octrees in the xz plane
 * for large static meshes.
 */

#include "ph_archetype_internal.hpp"
#include "ph_bound_load.hpp"
#include "ph_impact_list.hpp"
#include "physics/ph_bound.hpp"
#include "platform/resource_arrays.hpp"

#include <cmath>
#include <cstring>

uint32_t g_phCollisionFlags = 0xFFFFFFFFu;  // @ 0x825C48E8

/** @ 0x8229B4E0 | size: 0x70 */
phBoundOTGrid::phBoundOTGrid()
    : m_cellSize(0.0f), m_cellsPerUnit(0.0f), m_minCellX(0), m_maxCellX(0), m_cellCountX(0), m_minCellZ(0),
      m_maxCellZ(0), m_cellCountZ(0), m_pCells(0), m_reservedIndex(-1), m_reservedAtEnd() {
    m_type = PH_BOUND_OTGRID;
}

/** @ 0x8229D5D0 | size: 0xD0 */
phBoundOTGrid::phBoundOTGrid(const rage::ResourceMap& map) : phBound(map) {
    rage::Relocate(m_pCells, map);
    for (int i = 0; i < m_cellCountZ * m_cellCountX; i++) {
        phBoundOctree* cell = phGuestPtr<phBoundOctree>(m_pCells) + i;
        if (cell != nullptr) {
            new (cell) phBoundOctree(map);
        }
    }
}

static int CellNumber(const phBoundOTGrid* grid, float position) {
    return static_cast<int>(static_cast<float>(floor(position * grid->m_cellsPerUnit)));
}

// ── Cells ───────────────────────────────────────────────────────────────────

/**
 * Slot 39 @ 0x8229B7A0 | size: 0xC0
 *
 * With reference counting only drops one reference of each cell, and does not
 * free the array.
 */
void phBoundOTGrid::FreeCells() {
    if (m_pCells == 0) {
        return;
    }
    if (g_phBoundRefCounting != 0) {
        const int count = m_cellCountZ * m_cellCountX;
        for (int i = 0; i < count; i++) {
            GetCell(i)->Release(true);
        }
    } else {
        hostResource_DeleteArray(phGuestPtr<phBoundOctree>(m_pCells), m_cellCountZ * m_cellCountX);
    }
    m_pCells = 0;
}

/** Slot 38 @ 0x8229B5B8 | size: 0x13C */
void phBoundOTGrid::AllocateCells(float cellSize, int minCellX, int maxCellX, int minCellZ, int maxCellZ) {
    m_cellSize = cellSize;
    m_minCellX = minCellX;
    m_cellsPerUnit = 1.0f / cellSize;
    m_maxCellX = maxCellX;
    m_minCellZ = minCellZ;
    m_maxCellZ = maxCellZ;
    m_cellCountX = maxCellX - minCellX + 1;
    m_cellCountZ = maxCellZ - minCellZ + 1;
    m_pCells = phGuestAddress(new phBoundOctree[m_cellCountZ * m_cellCountX]);
}

/** Slot 0 @ 0x8229B550 | size: 0x68 */
phBoundOTGrid::~phBoundOTGrid() {
    phBoundOTGrid::FreeCells();
}

// ── Loading ─────────────────────────────────────────────────────────────────

/** @ 0x8229BB48 | size: 0x168. The cell size and the range of cells. */
bool phBoundOTGrid::LoadHeader(void* tokenizer) {
    const float cellSize = phBoundLoad_NamedFloat(tokenizer);
    const int minCellX = phBoundLoad_NamedInt(tokenizer);
    const int maxCellX = phBoundLoad_NamedInt(tokenizer);
    const int minCellZ = phBoundLoad_NamedInt(tokenizer);
    const int maxCellZ = phBoundLoad_NamedInt(tokenizer);
    AllocateCells(cellSize, minCellX, maxCellX, minCellZ, maxCellZ);
    return true;
}

/**
 * Slot 36 @ 0x8229B8D0 | size: 0x278
 *
 * Reads all cells, row by row. The box is that of the range of cells in x and
 * z. A cell may be empty and its polygons are kept as they are, so two flags are
 * off while the cells load.
 */
bool phBoundOTGrid::Load_v110(void* tokenizer) {
    if (!LoadHeader(tokenizer)) {
        return false;
    }
    m_boxMin.y = 3.40282347e+38f;
    m_boxMin.z = static_cast<float>(m_minCellZ) * m_cellSize;
    m_boxMin.x = static_cast<float>(m_minCellX) * m_cellSize;
    m_boxMax.y = -3.40282347e+38f;
    m_boxMax.z = static_cast<float>(m_maxCellZ + 1) * m_cellSize;
    m_boxMax.x = static_cast<float>(m_maxCellX + 1) * m_cellSize;

    const uint32_t kOff = kReportEmptyBounds | kRemoveBadPolygons;
    const uint32_t oldFlags = g_phCollisionFlags & kOff;
    g_phCollisionFlags &= ~kOff;
    bool isLoaded = true;
    for (int z = m_minCellZ; isLoaded && z <= m_maxCellZ; z++) {
        for (int x = m_minCellX; x <= m_maxCellX; x++) {
            const int index = (z - m_minCellZ) * m_cellCountX - m_minCellX + x;
            if (!phGuestPtr<phBoundOctree>(m_pCells)[index].Load_v110(tokenizer)) {
                isLoaded = false;
                break;
            }
            const phBoundOctree* cell = phGuestPtr<phBoundOctree>(m_pCells) + index;
            m_boxMin.y = phSelect(m_boxMin.y - cell->m_boxMin.y, cell->m_boxMin.y, m_boxMin.y);
            m_boxMax.y = phSelect(m_boxMax.y - cell->m_boxMax.y, m_boxMax.y, cell->m_boxMax.y);
        }
    }
    if (isLoaded) {
        CenterOnBox();
    }
    g_phCollisionFlags = (g_phCollisionFlags & ~kOff) | oldFlags;
    return isLoaded;
}

// ── Materials ───────────────────────────────────────────────────────────────

/** Slot 14 @ 0x8229D4B8 | size: 0x4C. The material of a polygon of one cell. */
const rage::phMaterial* phBoundOTGrid::GetMaterialFromPartIndex(int polygonIndex, int cellIndex) const {
    phBoundOctree* cell = GetCell(cellIndex);
    return cell != nullptr ? cell->GetMaterialFromPartIndex(polygonIndex, cellIndex) : phBound_GetDefaultMaterial();
}

/** Slot 16 @ 0x8229D508 | size: 0x3C */
int phBoundOTGrid::GetMaterialIndexFromPartIndex(int polygonIndex, int cellIndex) const {
    phBoundOctree* cell = GetCell(cellIndex);
    return cell != nullptr ? cell->GetMaterialIndexFromPartIndex(polygonIndex, cellIndex) : 0;
}

/**
 * Slot 37 @ 0x8229B860 | size: 0x6C
 *
 * Grows the box in y to cover every cell; x and z are left as they are.
 */
void phBoundOTGrid::CalculateExtents() {
    const phBoundOctree* cells = phGuestPtr<const phBoundOctree>(m_pCells);
    for (int i = m_cellCountZ * m_cellCountX - 1; i >= 0; i--) {
        const phBoundOctree& cell = cells[i];
        m_boxMin.y = phSelect(m_boxMin.y - cell.m_boxMin.y, cell.m_boxMin.y, m_boxMin.y);
        m_boxMax.y = phSelect(m_boxMax.y - cell.m_boxMax.y, m_boxMax.y, cell.m_boxMax.y);
    }
    CenterOnBox();
}

/** Slot 11 @ 0x8229D448 | size: 0x3C */
const rage::phMaterial* phBoundOTGrid::GetMaterial(int /*index*/) const {
    const phBoundOctree* cell = GetCell(0);
    return cell != nullptr ? cell->GetMaterial(0) : phBound_GetDefaultMaterial();
}

/** Slot 12 @ 0x8229D488 | size: 0x2C */
uint32_t phBoundOTGrid::GetMaterialId(int /*index*/) const {
    const phBoundOctree* cell = GetCell(0);
    return cell != nullptr ? cell->GetMaterialId(0) : 0;
}

/** Slot 15 @ 0x8229D548 | size: 0x50 */
const rage::phMaterial* phBoundOTGrid::GetComponentMaterial(int component) const {
    const phBoundOctree* cell = GetCell(component);
    return cell != nullptr ? cell->GetComponentMaterial(0) : phBound_GetDefaultMaterial();
}

/** Slot 17 @ 0x8229D598 | size: 0x38. The index is not checked against the cell count. */
bool phBoundOTGrid::IsPolygonal(int component) const {
    return component >= 0 && GetCell(component) != nullptr;
}

/** @ 0x8229B418 | size: 0xC8 */
int phBoundOTGrid::GetCellIndexAt(const phVec4* position) const {
    const int cellZ = CellNumber(this, position->z) - m_minCellZ;
    const int cellX = CellNumber(this, position->x) - m_minCellX;
    if (cellX < 0 || cellX >= m_cellCountX || cellZ < 0 || cellZ >= m_cellCountZ) {
        return -1;
    }
    return m_cellCountX * cellZ + cellX;
}

// ── Which cells ─────────────────────────────────────────────────────────────

/** Cells that a box touches. Empty if it is outside the grid. */
struct phCellRange {
    int minX, maxX, minZ, maxZ;

    phCellRange(const phBoundOTGrid* grid, float lowX, float highX, float lowZ, float highZ) {
        minX = Larger(grid->m_minCellX, CellNumber(grid, lowX));
        maxX = Smaller(grid->m_maxCellX, CellNumber(grid, highX));
        minZ = Larger(grid->m_minCellZ, CellNumber(grid, lowZ));
        maxZ = Smaller(grid->m_maxCellZ, CellNumber(grid, highZ));
    }

    static int Larger(int a, int b) { return a > b ? a : b; }
    static int Smaller(int a, int b) { return a < b ? a : b; }
};

static int CellIndex(const phBoundOTGrid* grid, int x, int z) {
    return (z - grid->m_minCellZ) * grid->m_cellCountX - grid->m_minCellX + x;
}

/**
 * @ 0x8229C568 | size: 0x14C
 *
 * Index of the cell where a segment starts. If that is outside the grid, looks
 * at points that are one cell size apart along the longer axis and gives the
 * first cell found, or -1. A cell that the segment only cuts at a corner may be
 * missed.
 */
int phBoundOTGrid::FindFirstCell(const phVec4* start, const phVec4* travel) const {
    const float cellSize = m_cellSize;
    int index = GetCellIndexAt(start);
    if (index != -1) {
        return index;
    }
    const float lengthX = fabsf(travel->x);
    const float lengthZ = fabsf(travel->z);
    float stepX;
    float stepZ;
    int stepCount;
    if (lengthX >= lengthZ && lengthX > 1e-6f) {
        stepX = travel->x > 0.0f ? cellSize : -cellSize;
        stepZ = phProduct(travel->z / travel->x, stepX);
        stepCount = static_cast<int>(lengthX / cellSize) + 1;
    } else if (lengthZ > 1e-6f) {
        stepZ = travel->z > 0.0f ? cellSize : -cellSize;
        stepX = phProduct(travel->x / travel->z, stepZ);
        stepCount = static_cast<int>(lengthZ / cellSize) + 1;
    } else {
        return -1;
    }
    phVec4 point = *start;
    for (int i = 0; i < stepCount && index == -1; i++) {
        point.x += stepX;
        point.z += stepZ;
        index = GetCellIndexAt(&point);
    }
    return index;
}

/**
 * @ 0x8229C6B8 | size: 0x1CC
 *
 * The cell that a segment enters when it leaves cell `index`, or -1 if it ends
 * there or leaves the grid.
 */
int phBoundOTGrid::FindNextCell(int index, const phVec4* start, const phVec4* travel) const {
    const int row = index / m_cellCountX;
    int x = index - row * m_cellCountX + m_minCellX;
    int z = row + m_minCellZ;
    float leaveX = 2.0f;
    if (travel->x > 0.0f) {
        leaveX = (static_cast<float>(x + 1) * m_cellSize - start->x) / travel->x;
    } else if (travel->x < 0.0f) {
        leaveX = (static_cast<float>(x) * m_cellSize - start->x) / travel->x;
    }
    float leaveZ = 2.0f;
    if (travel->z > 0.0f) {
        leaveZ = (static_cast<float>(z + 1) * m_cellSize - start->z) / travel->z;
    } else if (travel->z < 0.0f) {
        leaveZ = (static_cast<float>(z) * m_cellSize - start->z) / travel->z;
    }
    if (leaveX >= 1.0f && leaveZ >= 1.0f) {
        return -1;
    }
    if (leaveX < leaveZ) {
        if (travel->x > 0.0f ? x >= m_maxCellX : x <= m_minCellX) {
            return -1;
        }
        x += travel->x > 0.0f ? 1 : -1;
    } else {
        if (travel->z > 0.0f ? z >= m_maxCellZ : z <= m_minCellZ) {
            return -1;
        }
        z += travel->z > 0.0f ? 1 : -1;
    }
    return CellIndex(this, x, z);
}

// ── Tests ───────────────────────────────────────────────────────────────────

/**
 * Slot 19 @ 0x8229C888 | size: 0x1EC
 *
 * Follows the segment from cell to cell. A hit outside the cell that gave it
 * is kept, but the next cells may replace it.
 */
bool phBoundOTGrid::TestSegment(const phSegment* segment, phSegmentHit* hit, float maxT) {
    const phVec4 travel = segment->end - segment->start;
    bool isHit = false;
    for (int index = FindFirstCell(&segment->start, &travel); index != -1;
         index = FindNextCell(index, &segment->start, &travel)) {
        phBoundOctree* cell = GetCell(index);
        if (cell == nullptr || !cell->TestSegment(segment, hit, maxT)) {
            continue;
        }
        isHit = true;
        if (hit == nullptr) {
            break;
        }
        hit->m_compositePart = static_cast<uint16_t>(index);
        const int row = index / m_cellCountX;
        const int x = index - row * m_cellCountX + m_minCellX;
        const int z = row + m_minCellZ;
        if (hit->m_position.x >= phProduct(static_cast<float>(x), m_cellSize) - 1e-6f &&
            hit->m_position.x <= phProduct(static_cast<float>(x + 1), m_cellSize) + 1e-6f &&
            hit->m_position.z >= phProduct(static_cast<float>(z), m_cellSize) - 1e-6f &&
            hit->m_position.z <= phProduct(static_cast<float>(z + 1), m_cellSize) + 1e-6f) {
            break;
        }
    }
    return isHit;
}

/** Puts a hit in the record of the caller, with the number of its cell. */
static void KeepHit(phSegmentHit* out, phSegmentHit* hit, int index) {
    hit->m_compositePart = static_cast<uint16_t>(index);
    out->m_position = hit->m_position;
    out->m_normal = hit->m_normal;
    out->m_t = hit->m_t;
    out->m_depth = hit->m_depth;
    out->m_materialId = hit->m_materialId;
    out->m_reservedAfterMaterial = hit->m_reservedAfterMaterial;
    out->m_part = hit->m_part;
    out->m_feature = hit->m_feature;
    out->m_startsOutside = hit->m_startsOutside;
    out->m_compositePart = hit->m_compositePart;
}

/**
 * Slot 21 @ 0x8229CE38 | size: 0x2E4
 *
 * The deepest contact. After each one the sphere is made smaller by its depth,
 * and at the end the depths are put together.
 */
bool phBoundOTGrid::TestSphere(const phVec4* center, float radius, phSegmentHit* hit) {
    const phCellRange cells(this, center->x - radius, center->x + radius, center->z - radius, center->z + radius);
    phSegmentHit cellHit;
    phSegmentHit_Reset(&cellHit);
    if (hit != nullptr) {
        hit->m_depth = -1.0f;
    }
    float radiusLeft = radius;
    bool isHit = false;
    for (int x = cells.minX; x <= cells.maxX; x++) {
        for (int z = cells.minZ; z <= cells.maxZ; z++) {
            const int index = CellIndex(this, x, z);
            phBoundOctree* cell = GetCell(index);
            if (cell == nullptr ||
                !cell->TestSphere(center, radiusLeft, hit != nullptr ? &cellHit : nullptr)) {
                continue;
            }
            if (hit == nullptr) {
                return true;
            }
            if (cellHit.m_depth > hit->m_depth) {
                KeepHit(hit, &cellHit, index);
                radiusLeft -= cellHit.m_depth;
                isHit = true;
            }
        }
    }
    if (isHit) {
        hit->m_depth = radius - radiusLeft;
    }
    return isHit;
}

/** Slot 22 @ 0x8229D120 | size: 0x328. The deepest contact of a moving sphere. */
bool phBoundOTGrid::TestMovingSphere(const phVec4* start, const phVec4* travel, float radius, float travelLength,
                                     phSegmentHit* hit, bool firstContact) {
    const float endX = start->x + travel->x;
    const float endZ = start->z + travel->z;
    const phCellRange cells(this, phSelect(start->x - endX, endX, start->x) - radius,
                            phSelect(start->x - endX, start->x, endX) + radius,
                            phSelect(start->z - endZ, endZ, start->z) - radius,
                            phSelect(start->z - endZ, start->z, endZ) + radius);
    phSegmentHit cellHit;
    phSegmentHit_Reset(&cellHit);
    if (hit != nullptr) {
        hit->m_depth = -1.0f;
    }
    bool isHit = false;
    for (int x = cells.minX; x <= cells.maxX; x++) {
        for (int z = cells.minZ; z <= cells.maxZ; z++) {
            const int index = CellIndex(this, x, z);
            phBoundOctree* cell = GetCell(index);
            if (cell == nullptr ||
                !cell->TestMovingSphere(start, travel, radius, travelLength, hit != nullptr ? &cellHit : nullptr,
                                        firstContact)) {
                continue;
            }
            if (hit == nullptr) {
                return true;
            }
            if (cellHit.m_depth > hit->m_depth) {
                KeepHit(hit, &cellHit, index);
                isHit = true;
            }
        }
    }
    return isHit;
}

/**
 * Slot 25 @ 0x8229CA78 | size: 0x3C0
 *
 * Each cell lists the segments that hit it. With more than one cell the lists
 * are put together at the end, in the order of the segments.
 */
bool phBoundOTGrid::TestSegments(phBoundSegmentQuery* query) {
    const int byteCount = (query->m_segmentCount + 7) >> 3;
    uint8_t* segmentIsHit = static_cast<uint8_t*>(__builtin_alloca(static_cast<uint32_t>(byteCount)));
    memset(segmentIsHit, 0, static_cast<uint32_t>(byteCount));

    const phMat44* matrix = phGuestPtr<phMat44>(query->m_pMatrix);
    const phVec4 center = phUnrotate(*matrix, query->m_boxCenter - matrix->row[3]);
    const float radius = query->m_boxRadius;
    const phCellRange cells(this, center.x - radius, radius + center.x, center.z - radius, radius + center.z);
    const phVec4 boundCenter = query->m_boundCenter;
    bool isHit = false;
    for (int x = cells.minX; x <= cells.maxX; x++) {
        for (int z = cells.minZ; z <= cells.maxZ; z++) {
            const int index = CellIndex(this, x, z);
            phBoundOctree* cell = GetCell(index);
            if (cell == nullptr) {
                continue;
            }
            query->m_boundCenter = phTransformPoint(*phGuestPtr<phMat44>(query->m_pMatrix),
                                                    cell->m_centroidOffset);
            if (!cell->TestSegments(query)) {
                continue;
            }
            isHit = true;
            for (int i = 0; i < query->m_hitCount; i++) {
                const uint16_t segment = phGuestPtr<uint16_t>(query->m_pHitIndices)[i];
                segmentIsHit[segment >> 3] |= static_cast<uint8_t>(1 << (segment & 7));
                const uint32_t hit = query->m_pHits != 0 ? phGuestPtr<uint32_t>(query->m_pHits)[segment] : 0;
                if (hit != 0) {
                    phGuestPtr<phSegmentHit>(hit)->m_compositePart = static_cast<uint16_t>(index);
                }
            }
        }
    }
    if (isHit && !(cells.minX == cells.maxX && cells.minZ == cells.maxZ)) {
        query->m_hitCount = 0;
        for (int i = 0; i < query->m_segmentCount; i++) {
            if ((segmentIsHit[i >> 3] & (1 << (i & 7))) != 0) {
                phGuestPtr<uint16_t>(query->m_pHitIndices)[query->m_hitCount++] = static_cast<uint16_t>(i);
            }
        }
    }
    query->m_boundCenter = boundCenter;
    return isHit;
}

// ── Pairs ───────────────────────────────────────────────────────────────────

/** Impacts of the other bound with every cell that its sphere touches. */
template <class FindImpacts>
static bool FindImpactsWithCells(const phBoundOTGrid* grid, phImpactListLayout* list, FindImpacts findImpacts) {
    const phBound* other = phGuestPtr<phBound>(list->m_pBound[1]);
    const phMat44* matrix = phGuestPtr<phMat44>(list->m_pMatrix[0]);
    const phMat44* otherMatrix = phGuestPtr<phMat44>(list->m_pMatrix[1]);
    const phVec4 center =
        phUnrotate(*matrix, phTransformPoint(*otherMatrix, other->m_centroidOffset) - matrix->row[3]);
    const float radius = other->m_radiusAboutCentroid;
    const phCellRange cells(grid, center.x - radius, center.x + radius, center.z - radius, center.z + radius);
    const int32_t firstOfPair = list->m_firstOfPair;
    bool found = false;
    bool isFull = false;
    for (int x = cells.minX; !isFull && x <= cells.maxX; x++) {
        for (int z = cells.minZ; z <= cells.maxZ; z++) {
            const int index = CellIndex(grid, x, z);
            phBoundOctree* cell = grid->GetCell(index);
            if (cell == nullptr) {
                continue;
            }
            list->m_pBound[0] = phGuestAddress(cell);
            if (!findImpacts(cell)) {
                continue;
            }
            for (int i = list->m_firstOfPair; i < list->m_count; i++) {
                list->m_impacts[i].m_part[0] = index;
            }
            list->m_firstOfPair = list->m_count;
            found = true;
            isFull = phImpactList_IsFull(list);
            if (isFull) {
                break;
            }
        }
    }
    list->m_pBound[0] = phGuestAddress(grid);
    list->m_firstOfPair = firstOfPair;
    return found;
}

/** Slot 28 @ 0x8229BCB0 | size: 0x2E8 */
bool phBoundOTGrid::FindImpactsToSphere(phImpactListLayout* list) {
    return FindImpactsWithCells(this, list, [list](phBoundOctree* cell) { return cell->FindImpactsToSphere(list); });
}

/** Slot 29 @ 0x8229BF98 | size: 0x2E8 */
bool phBoundOTGrid::FindImpactsToCapsule(phImpactListLayout* list) {
    return FindImpactsWithCells(this, list, [list](phBoundOctree* cell) { return cell->FindImpactsToCapsule(list); });
}

/** Slot 31 @ 0x8229C280 | size: 0x2E8 */
bool phBoundOTGrid::FindImpactsToPoly(phImpactListLayout* list) {
    return FindImpactsWithCells(this, list, [list](phBoundOctree* cell) { return cell->FindImpactsToPoly(list); });
}
