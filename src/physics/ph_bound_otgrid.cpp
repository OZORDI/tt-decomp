/**
 * ph_bound_otgrid.cpp — rage::phBoundOTGrid, a grid of octrees in the xz plane
 * for large static meshes.
 */

#include "ph_archetype_internal.hpp"
#include "ph_bound_layout.hpp"
#include "ph_bound_load.hpp"
#include "ph_heap.hpp"
#include "ph_impact_list.hpp"
#include "ph_physics.hpp"

#include <cmath>
#include <cstring>

extern "C" void rage_free(void* block);                              // @ 0x820C00C0
void phBoundOctree_Constructor(void* self);                          // @ 0x822971A8
void phBoundOctree_ResourceConstructor(void* self, void* resource);  // @ 0x82298F50
void ph_AdvanceSegmentedPtr(void* resource, void* pointer);         // @ 0x820C3870, relocates one pointer

/** @ 0x8229D5D0 | size: 0xD0. The cells become octrees. */
void phBoundOTGrid_ResourceConstructor(void* self, void* resource) {
    phBoundOTGridLayout* grid = phLayout<phBoundOTGridLayout>(self);
    grid->m_pVtable = 0x82058854;
    ph_AdvanceSegmentedPtr(resource, &grid->m_pCells);
    for (int i = 0; i < grid->m_cellCountZ * grid->m_cellCountX; i++) {
        phBoundTreeLayout* cell = phGuestPtr<phBoundTreeLayout>(grid->m_pCells) + i;
        if (cell != nullptr) {
            phBoundOctree_ResourceConstructor(cell, resource);
        }
    }
}

/** @ 0x8229B4E0 | size: 0x70 */
void phBoundOTGrid_Constructor(void* self) {
    phBound_Constructor(self);

    phBoundOTGridLayout* grid = phLayout<phBoundOTGridLayout>(self);
    grid->m_pVtable = 0x82058854;
    grid->m_type = PH_BOUND_OTGRID;
    grid->m_cellSize = 0.0f;
    grid->m_cellsPerUnit = 0.0f;
    grid->m_minCellX = 0;
    grid->m_maxCellX = 0;
    grid->m_cellCountX = 0;
    grid->m_minCellZ = 0;
    grid->m_maxCellZ = 0;
    grid->m_cellCountZ = 0;
    grid->m_pCells = 0;
    grid->m_unk94 = -1;
    grid->m_unk98[0] = 0;
    grid->m_unk98[1] = 0;
}

/** Bound of cell `index`, or null while the grid has no cells. */
static void* GetCell(const void* self, int index) {
    const uint32_t cells = phLayout<phBoundOTGridLayout>(self)->m_pCells;
    return cells != 0 ? phGuestPtr<phBoundTreeLayout>(cells) + index : nullptr;
}

static int CellNumber(const phBoundOTGridLayout* grid, float position) {
    return static_cast<int>(static_cast<float>(floor(position * grid->m_cellsPerUnit)));
}

// ── Cells ───────────────────────────────────────────────────────────────────

/**
 * Slot 39 @ 0x8229B7A0 | size: 0xC0
 *
 * Gives the cells up. With reference counting only drops one reference of each,
 * and does not free the array.
 */
void phBoundOTGrid_FreeCells(void* self) {
    phBoundOTGridLayout* grid = phLayout<phBoundOTGridLayout>(self);
    if (grid->m_pCells == 0) {
        return;
    }
    if (g_phBoundRefCounting != 0) {
        const int count = grid->m_cellCountZ * grid->m_cellCountX;
        for (int i = 0; i < count; i++) {
            phBound_Release(GetCell(self, i), 1);
        }
    } else {
        uint32_t* block = phGuestPtr<uint32_t>(grid->m_pCells) - 4;
        if (*block != 0) {
            phGuestVCall<0>(phGuestPtr(grid->m_pCells), 3);  // delete[]
        } else {
            rage_free(block);
        }
    }
    grid->m_pCells = 0;
}

/**
 * Slot 38 @ 0x8229B5B8 | size: 0x13C
 *
 * Sets the range of cells, whose numbers are their place in the world divided
 * by `cellSize`, and makes an empty octree for each. The length of the array is
 * in the word 16 bytes before it.
 */
void phBoundOTGrid_AllocateCells(void* self, float cellSize, int minCellX, int maxCellX, int minCellZ, int maxCellZ) {
    phBoundOTGridLayout* grid = phLayout<phBoundOTGridLayout>(self);
    grid->m_cellSize = cellSize;
    grid->m_minCellX = minCellX;
    grid->m_cellsPerUnit = 1.0f / cellSize;
    grid->m_maxCellX = maxCellX;
    grid->m_minCellZ = minCellZ;
    grid->m_maxCellZ = maxCellZ;
    grid->m_cellCountX = maxCellX - minCellX + 1;
    grid->m_cellCountZ = maxCellZ - minCellZ + 1;
    const uint32_t count = static_cast<uint32_t>(grid->m_cellCountZ * grid->m_cellCountX);
    const uint32_t size = static_cast<uint32_t>(sizeof(phBoundTreeLayout));
    const bool fits = count <= 0xFFFFFFFFu / size && count * size <= 0xFFFFFFEFu;
    const uint32_t block = phHeap_Allocate(fits ? count * size + 16 : 0xFFFFFFFFu);
    if (block == 0) {
        grid->m_pCells = 0;
        return;
    }
    *phGuestPtr<uint32_t>(block) = count;
    phBoundTreeLayout* cells = phGuestPtr<phBoundTreeLayout>(block + 16);
    for (int i = 0; i < static_cast<int>(count); i++) {
        phBoundOctree_Constructor(&cells[i]);
    }
    grid->m_pCells = phGuestAddress(cells);
}

/** Slot 0 @ 0x8229B550 | size: 0x68. Bit 0 of `flags` frees the memory. */
void* phBoundOTGrid_Delete(void* self, uint32_t flags) {
    phBoundOTGridLayout* grid = phLayout<phBoundOTGridLayout>(self);
    grid->m_pVtable = 0x82058854;
    phBoundOTGrid_FreeCells(self);
    grid->m_pVtable = 0x820276C4;
    if ((flags & 1) != 0) {
        rage_free(self);
    }
    return self;
}

// ── Loading ─────────────────────────────────────────────────────────────────

/** @ 0x8229BB48 | size: 0x168. The cell size and the range of cells. */
bool phBoundOTGrid_LoadHeader(void* self, void* tokenizer) {
    const float cellSize = phBoundLoad_NamedFloat(tokenizer);
    const int minCellX = phBoundLoad_NamedInt(tokenizer);
    const int maxCellX = phBoundLoad_NamedInt(tokenizer);
    const int minCellZ = phBoundLoad_NamedInt(tokenizer);
    const int maxCellZ = phBoundLoad_NamedInt(tokenizer);
    phGuestVCall<38>(self, cellSize, minCellX, maxCellX, minCellZ, maxCellZ);
    return true;
}

/**
 * Slot 36 @ 0x8229B8D0 | size: 0x278
 *
 * Reads all cells, row by row. The box is that of the range of cells in x and
 * z. A cell may be empty and its polygons are kept as they are, so two flags are
 * off while the cells load.
 */
bool phBoundOTGrid_Load(void* self, void* tokenizer) {
    if (!phBoundOTGrid_LoadHeader(self, tokenizer)) {
        return false;
    }
    phBoundOTGridLayout* grid = phLayout<phBoundOTGridLayout>(self);
    grid->m_boxMin.y = 3.40282347e+38f;
    grid->m_boxMin.z = static_cast<float>(grid->m_minCellZ) * grid->m_cellSize;
    grid->m_boxMin.x = static_cast<float>(grid->m_minCellX) * grid->m_cellSize;
    grid->m_boxMax.y = -3.40282347e+38f;
    grid->m_boxMax.z = static_cast<float>(grid->m_maxCellZ + 1) * grid->m_cellSize;
    grid->m_boxMax.x = static_cast<float>(grid->m_maxCellX + 1) * grid->m_cellSize;

    const uint32_t kOff = kReportEmptyBounds | kRemoveBadPolygons;
    const uint32_t oldFlags = g_phCollisionFlags & kOff;
    g_phCollisionFlags &= ~kOff;
    bool isLoaded = true;
    for (int z = grid->m_minCellZ; isLoaded && z <= grid->m_maxCellZ; z++) {
        for (int x = grid->m_minCellX; x <= grid->m_maxCellX; x++) {
            const int index = (z - grid->m_minCellZ) * grid->m_cellCountX - grid->m_minCellX + x;
            void* cell = phGuestPtr<phBoundTreeLayout>(grid->m_pCells) + index;
            if (!phGuestVCall<36, bool>(cell, tokenizer)) {
                isLoaded = false;
                break;
            }
            const phBoundTreeLayout* loaded = phGuestPtr<phBoundTreeLayout>(grid->m_pCells) + index;
            grid->m_boxMin.y = phSelect(grid->m_boxMin.y - loaded->m_boxMin.y, loaded->m_boxMin.y, grid->m_boxMin.y);
            grid->m_boxMax.y = phSelect(grid->m_boxMax.y - loaded->m_boxMax.y, grid->m_boxMax.y, loaded->m_boxMax.y);
        }
    }
    if (isLoaded) {
        phBound_CentreOnBox(self);
    }
    g_phCollisionFlags = (g_phCollisionFlags & ~kOff) | oldFlags;
    return isLoaded;
}

// ── Materials ───────────────────────────────────────────────────────────────

/** Slot 14 @ 0x8229D4B8 | size: 0x4C. Selects the material of a polygon of one cell. */
void phBoundOTGrid_SelectPolygonMaterial(void* self, int polygonIndex, int cellIndex) {
    void* cell = GetCell(self, cellIndex);
    if (cell != nullptr) {
        phGuestVCall<14>(cell, polygonIndex);
    } else {
        phBound_SelectDefaultMaterial();
    }
}

/** Slot 16 @ 0x8229D508 | size: 0x3C */
int phBoundOTGrid_GetPolygonMaterialIndex(void* self, int polygonIndex, int cellIndex) {
    void* cell = GetCell(self, cellIndex);
    return cell != nullptr ? phGuestVCall<16, int>(cell, polygonIndex) : 0;
}

/**
 * Slot 37 @ 0x8229B860 | size: 0x6C
 *
 * Grows the box in y to cover every cell; x and z are left as they are.
 */
void phBoundOTGrid_CalculateExtents(void* self) {
    phBoundOTGridLayout* grid = phLayout<phBoundOTGridLayout>(self);
    const phBoundTreeLayout* cells = phGuestPtr<const phBoundTreeLayout>(grid->m_pCells);
    for (int i = grid->m_cellCountZ * grid->m_cellCountX - 1; i >= 0; i--) {
        const phBoundTreeLayout& cell = cells[i];
        grid->m_boxMin.y = phSelect(grid->m_boxMin.y - cell.m_boxMin.y, cell.m_boxMin.y, grid->m_boxMin.y);
        grid->m_boxMax.y = phSelect(grid->m_boxMax.y - cell.m_boxMax.y, grid->m_boxMax.y, cell.m_boxMax.y);
    }
    phBound_CentreOnBox(self);
}

namespace rage {

/** Slot 11 @ 0x8229D448 | size: 0x3C. Selects material 0 of the first cell. */
void phBoundOTGrid::GetCellAtIndex() {
    void* cell = GetCell(this, 0);
    if (cell != nullptr) {
        phGuestVCall<11>(cell, 0);
    } else {
        phBound_SelectDefaultMaterial();
    }
}

/** Slot 12 @ 0x8229D488 | size: 0x2C. Material 0 of the first cell. */
void* phBoundOTGrid::QueryCellState() {
    void* cell = GetCell(this, 0);
    return cell != nullptr ? phGuestPtr(phGuestVCall<12, uint32_t>(cell, 0)) : nullptr;
}

/** Slot 15 @ 0x8229D548 | size: 0x50. Selects the material of one cell. */
void phBoundOTGrid::UpdateCell(int cellIndex) {
    void* cell = GetCell(this, cellIndex);
    if (cell != nullptr) {
        phGuestVCall<15>(cell, 0);
    } else {
        phBound_SelectDefaultMaterial();
    }
}

/** Slot 17 @ 0x8229D598 | size: 0x38. The index is not checked against the cell count. */
bool phBoundOTGrid::IsCellValid(int cellIndex) {
    return cellIndex >= 0 && GetCell(this, cellIndex) != nullptr;
}

/** @ 0x8229B418 | size: 0xC8. Index of the cell containing `position`, or -1 outside the grid. */
int phBoundOTGrid::WorldPositionToGridIndex(const float* position) {
    const phBoundOTGridLayout* grid = phLayout<phBoundOTGridLayout>(this);
    const int cellZ = CellNumber(grid, position[2]) - grid->m_minCellZ;
    const int cellX = CellNumber(grid, position[0]) - grid->m_minCellX;
    if (cellX < 0 || cellX >= grid->m_cellCountX || cellZ < 0 || cellZ >= grid->m_cellCountZ) {
        return -1;
    }
    return grid->m_cellCountX * cellZ + cellX;
}

} // namespace rage

// ── Which cells ─────────────────────────────────────────────────────────────

/** Cells that a box touches. Empty if it is outside the grid. */
struct phCellRange {
    int minX, maxX, minZ, maxZ;

    phCellRange(const phBoundOTGridLayout* grid, float lowX, float highX, float lowZ, float highZ) {
        minX = Larger(grid->m_minCellX, CellNumber(grid, lowX));
        maxX = Smaller(grid->m_maxCellX, CellNumber(grid, highX));
        minZ = Larger(grid->m_minCellZ, CellNumber(grid, lowZ));
        maxZ = Smaller(grid->m_maxCellZ, CellNumber(grid, highZ));
    }

    static int Larger(int a, int b) { return a > b ? a : b; }
    static int Smaller(int a, int b) { return a < b ? a : b; }
};

static int CellIndex(const phBoundOTGridLayout* grid, int x, int z) {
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
int phBoundOTGrid_FindFirstCell(void* self, const phVec4* start, const phVec4* travel) {
    rage::phBoundOTGrid* grid = static_cast<rage::phBoundOTGrid*>(self);
    const float cellSize = phLayout<phBoundOTGridLayout>(self)->m_cellSize;
    int index = grid->WorldPositionToGridIndex(&start->x);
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
        stepZ = travel->z / travel->x * stepX;
        stepCount = static_cast<int>(lengthX / cellSize) + 1;
    } else if (lengthZ > 1e-6f) {
        stepZ = travel->z > 0.0f ? cellSize : -cellSize;
        stepX = travel->x / travel->z * stepZ;
        stepCount = static_cast<int>(lengthZ / cellSize) + 1;
    } else {
        return -1;
    }
    phVec4 point = *start;
    for (int i = 0; i < stepCount && index == -1; i++) {
        point.x += stepX;
        point.z += stepZ;
        index = grid->WorldPositionToGridIndex(&point.x);
    }
    return index;
}

/**
 * @ 0x8229C6B8 | size: 0x1CC
 *
 * The cell that a segment enters when it leaves cell `index`, or -1 if it ends
 * there or leaves the grid.
 */
int phBoundOTGrid_FindNextCell(void* self, int index, const phVec4* start, const phVec4* travel) {
    const phBoundOTGridLayout* grid = phLayout<phBoundOTGridLayout>(self);
    const int row = index / grid->m_cellCountX;
    int x = index - row * grid->m_cellCountX + grid->m_minCellX;
    int z = row + grid->m_minCellZ;
    float leaveX = 2.0f;
    if (travel->x > 0.0f) {
        leaveX = (static_cast<float>(x + 1) * grid->m_cellSize - start->x) / travel->x;
    } else if (travel->x < 0.0f) {
        leaveX = (static_cast<float>(x) * grid->m_cellSize - start->x) / travel->x;
    }
    float leaveZ = 2.0f;
    if (travel->z > 0.0f) {
        leaveZ = (static_cast<float>(z + 1) * grid->m_cellSize - start->z) / travel->z;
    } else if (travel->z < 0.0f) {
        leaveZ = (static_cast<float>(z) * grid->m_cellSize - start->z) / travel->z;
    }
    if (leaveX >= 1.0f && leaveZ >= 1.0f) {
        return -1;
    }
    if (leaveX < leaveZ) {
        if (travel->x > 0.0f ? x >= grid->m_maxCellX : x <= grid->m_minCellX) {
            return -1;
        }
        x += travel->x > 0.0f ? 1 : -1;
    } else {
        if (travel->z > 0.0f ? z >= grid->m_maxCellZ : z <= grid->m_minCellZ) {
            return -1;
        }
        z += travel->z > 0.0f ? 1 : -1;
    }
    return CellIndex(grid, x, z);
}

// ── Tests ───────────────────────────────────────────────────────────────────

/**
 * Slot 19 @ 0x8229C888 | size: 0x1EC
 *
 * Follows the segment from cell to cell. A hit outside the cell that gave it
 * is kept, but the next cells may replace it.
 */
bool phBoundOTGrid_TestSegment(void* self, const phSegment* segment, phSegmentHit* hit, float maxT) {
    const phBoundOTGridLayout* grid = phLayout<phBoundOTGridLayout>(self);
    const phVec4 travel = segment->end - segment->start;
    bool isHit = false;
    for (int index = phBoundOTGrid_FindFirstCell(self, &segment->start, &travel); index != -1;
         index = phBoundOTGrid_FindNextCell(self, index, &segment->start, &travel)) {
        void* cell = GetCell(self, index);
        if (cell == nullptr || !phGuestVCall<19, bool>(cell, segment, hit, maxT)) {
            continue;
        }
        isHit = true;
        if (hit == nullptr) {
            break;
        }
        hit->m_compositePart = static_cast<uint16_t>(index);
        const int row = index / grid->m_cellCountX;
        const int x = index - row * grid->m_cellCountX + grid->m_minCellX;
        const int z = row + grid->m_minCellZ;
        if (hit->m_position.x >= static_cast<float>(x) * grid->m_cellSize - 1e-6f &&
            hit->m_position.x <= static_cast<float>(x + 1) * grid->m_cellSize + 1e-6f &&
            hit->m_position.z >= static_cast<float>(z) * grid->m_cellSize - 1e-6f &&
            hit->m_position.z <= static_cast<float>(z + 1) * grid->m_cellSize + 1e-6f) {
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
    out->m_unk3C = hit->m_unk3C;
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
bool phBoundOTGrid_TestSphere(void* self, const phVec4* centre, float radius, phSegmentHit* hit) {
    const phBoundOTGridLayout* grid = phLayout<phBoundOTGridLayout>(self);
    const phCellRange cells(grid, centre->x - radius, centre->x + radius, centre->z - radius, centre->z + radius);
    phSegmentHit cellHit;
    phSegmentHit_Reset(&cellHit);
    if (hit != nullptr) {
        hit->m_depth = -1.0f;
    }
    float radiusLeft = radius;
    bool isHit = false;
    for (int x = cells.minX; x <= cells.maxX; x++) {
        for (int z = cells.minZ; z <= cells.maxZ; z++) {
            const int index = CellIndex(grid, x, z);
            void* cell = GetCell(self, index);
            if (cell == nullptr ||
                !phGuestVCall<21, bool>(cell, centre, radiusLeft, hit != nullptr ? &cellHit : nullptr)) {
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
bool phBoundOTGrid_TestMovingSphere(void* self, const phVec4* start, const phVec4* travel, float radius,
                                    float travelLength, phSegmentHit* hit, uint8_t firstContact) {
    const phBoundOTGridLayout* grid = phLayout<phBoundOTGridLayout>(self);
    const float endX = start->x + travel->x;
    const float endZ = start->z + travel->z;
    const phCellRange cells(grid, phSelect(start->x - endX, endX, start->x) - radius,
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
            const int index = CellIndex(grid, x, z);
            void* cell = GetCell(self, index);
            if (cell == nullptr ||
                !phGuestVCall<22, bool>(cell, start, travel, radius, travelLength,
                                        hit != nullptr ? &cellHit : nullptr, firstContact)) {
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
bool phBoundOTGrid_TestSegments(void* self, phBoundSegmentQuery* query) {
    const phBoundOTGridLayout* grid = phLayout<phBoundOTGridLayout>(self);
    const int byteCount = (query->m_segmentCount + 7) >> 3;
    uint8_t* segmentIsHit = static_cast<uint8_t*>(__builtin_alloca(static_cast<uint32_t>(byteCount)));
    memset(segmentIsHit, 0, static_cast<uint32_t>(byteCount));

    const phMat44* matrix = phGuestPtr<phMat44>(query->m_pMatrix);
    const phVec4 centre = phUnrotate(*matrix, query->m_boxCentre - matrix->row[3]);
    const float radius = query->m_boxRadius;
    const phCellRange cells(grid, centre.x - radius, radius + centre.x, centre.z - radius, radius + centre.z);
    const phVec4 boundCentre = query->m_boundCentre;
    bool isHit = false;
    for (int x = cells.minX; x <= cells.maxX; x++) {
        for (int z = cells.minZ; z <= cells.maxZ; z++) {
            const int index = CellIndex(grid, x, z);
            void* cell = GetCell(self, index);
            if (cell == nullptr) {
                continue;
            }
            query->m_boundCentre = phTransformPoint(*phGuestPtr<phMat44>(query->m_pMatrix),
                                                    phLayout<phBoundLayout>(cell)->m_centroidOffset);
            if (!phGuestVCall<25, bool>(cell, query)) {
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
    query->m_boundCentre = boundCentre;
    return isHit;
}

// ── Pairs ───────────────────────────────────────────────────────────────────

/** Impacts of the other bound with every cell that its sphere touches, by slot `Slot` of the cells. */
template <int Slot> static bool FindImpacts(void* self, phImpactListLayout* list) {
    const phBoundOTGridLayout* grid = phLayout<phBoundOTGridLayout>(self);
    const phBoundLayout* other = phGuestPtr<phBoundLayout>(list->m_pBound[1]);
    const phMat44* matrix = phGuestPtr<phMat44>(list->m_pMatrix[0]);
    const phMat44* otherMatrix = phGuestPtr<phMat44>(list->m_pMatrix[1]);
    const phVec4 centre =
        phUnrotate(*matrix, phTransformPoint(*otherMatrix, other->m_centroidOffset) - matrix->row[3]);
    const float radius = other->m_radiusAboutCentroid;
    const phCellRange cells(grid, centre.x - radius, centre.x + radius, centre.z - radius, centre.z + radius);
    const int32_t firstOfPair = list->m_firstOfPair;
    bool found = false;
    bool isFull = false;
    for (int x = cells.minX; !isFull && x <= cells.maxX; x++) {
        for (int z = cells.minZ; z <= cells.maxZ; z++) {
            const int index = CellIndex(grid, x, z);
            void* cell = GetCell(self, index);
            if (cell == nullptr) {
                continue;
            }
            list->m_pBound[0] = phGuestAddress(cell);
            if (!phGuestVCall<Slot, bool>(cell, list)) {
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
    list->m_pBound[0] = phGuestAddress(self);
    list->m_firstOfPair = firstOfPair;
    return found;
}

/** Slot 28 @ 0x8229BCB0 | size: 0x2E8 */
bool phBoundOTGrid_FindImpactsToSphere(void* self, phImpactListLayout* list) {
    return FindImpacts<28>(self, list);
}

/** Slot 29 @ 0x8229BF98 | size: 0x2E8 */
bool phBoundOTGrid_FindImpactsToCapsule(void* self, phImpactListLayout* list) {
    return FindImpacts<29>(self, list);
}

/** Slot 31 @ 0x8229C280 | size: 0x2E8 */
bool phBoundOTGrid_FindImpactsToGeometry(void* self, phImpactListLayout* list) {
    return FindImpacts<31>(self, list);
}
