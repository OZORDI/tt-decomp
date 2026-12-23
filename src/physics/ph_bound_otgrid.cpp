/**
 * ph_bound_otgrid.cpp — rage::phBoundOTGrid, a grid of octrees in the xz plane
 * for large static meshes.
 */

#include "ph_bound_layout.hpp"
#include "ph_physics.hpp"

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
    grid->m_unk70 = 0.0f;
    grid->m_cellsPerUnit = 0.0f;
    grid->m_minCellX = 0;
    grid->m_unk7C = 0;
    grid->m_cellCountX = 0;
    grid->m_minCellZ = 0;
    grid->m_unk88 = 0;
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
    const int cellZ = static_cast<int>(static_cast<float>(floor(position[2] * grid->m_cellsPerUnit))) - grid->m_minCellZ;
    const int cellX = static_cast<int>(static_cast<float>(floor(position[0] * grid->m_cellsPerUnit))) - grid->m_minCellX;
    if (cellX < 0 || cellX >= grid->m_cellCountX || cellZ < 0 || cellZ >= grid->m_cellCountZ) {
        return -1;
    }
    return grid->m_cellCountX * cellZ + cellX;
}

} // namespace rage
