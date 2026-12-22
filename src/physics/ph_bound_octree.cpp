/**
 * ph_bound_octree.cpp — Existing ph physics implementations grouped by owner.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Source-organization pass: bodies and ABI declarations retain their existing
 * behavior. Address annotations are retained; relocation does not verify an
 * unresolved lift or convert a guest-memory contract into a native layout.
 */

#include "ph_physics.hpp"
#include <stddef.h>
#include <math.h>
#include <string.h>

// Dependencies used by this implementation group.

extern void* g_display_obj_ptr;

extern void phBoundOTGrid_F7D0_h(rage::phBoundOTGrid* grid, float value0, float value1);

extern void phBoundOTGrid_0568(rage::phBoundOTGrid* grid, float value0, float value1, float value2);

extern void phBoundOTGrid_2130_h(rage::phBoundOTGrid* grid, float value0, float value1, float value2);

extern void phBoundOTGrid_35F0_h(rage::phBoundOTGrid* grid, float value0, float value1, float value2, float value3);

extern void phBoundOTGrid_4A68(rage::phBoundOTGrid* grid, float value0, float value1, float value2, float value3);

extern void phBoundOTGrid_5E80_h(rage::phBoundOTGrid* grid, float value0, float value1, float value2, float value3,
                                 float value4);

extern void phBoundCapsule_7BD0(rage::phBoundOTGrid* grid, float value0, float value1, float value2, float value3,
                                float value4, float value5, float value6);

void phBound_Constructor(void* thisPtr);

namespace rage {

// External globals

// ─────────────────────────────────────────────────────────────────────────────
// phBoundOTGrid::SetupCollisionGrid @ 0x82508098 | size: 0x1A0
//
// Initializes the octree grid collision detection system with dimension extents
// and grid cell pointers. Validates all parameters and dispatches to appropriate
// collision detection routine based on which dimensions have zero extent.
//
// Parameters:
//   gridMinX, gridMinY, gridMinZ - Grid cell pointers for each axis
//   extentX, extentY, extentZ - Dimensional extents (0.0 = collapsed dimension)
//
// Returns: 0 on success, 7 on parameter validation failure
// ─────────────────────────────────────────────────────────────────────────────
int phBoundOTGrid::SetupCollisionGrid(void* gridMinX, void* gridMinY, void* gridMinZ, float extentX, float extentY,
                                      float extentZ, void* gridMaxX, void* gridMaxY, void* gridMaxZ, float minX,
                                      float minY, float minZ, float maxX, float maxY, float maxZ) {
    (void)maxY;
    (void)maxZ;

    const uintptr_t thisAddress = reinterpret_cast<uintptr_t>(this);
    if (thisAddress == 0 || gridMinX == nullptr || gridMinY == nullptr || gridMinZ == nullptr || gridMaxX == nullptr ||
        gridMaxY == nullptr || gridMaxZ == nullptr) {
        return 7;
    }

    // Preserve the PPC32 object layout consumed by the traversal kernels.
    auto* bytes = reinterpret_cast<uint8_t*>(this);
    *reinterpret_cast<uint32_t*>(bytes + 15292) = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(gridMinX));
    *reinterpret_cast<uint32_t*>(bytes + 15296) = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(gridMinY));
    *reinterpret_cast<uint32_t*>(bytes + 15300) = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(gridMinZ));
    *reinterpret_cast<uint32_t*>(bytes + 15304) = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(gridMaxX));
    *reinterpret_cast<uint32_t*>(bytes + 15308) = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(gridMaxY));
    *reinterpret_cast<uint32_t*>(bytes + 15312) = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(gridMaxZ));

    // Register mapping from phBoundOTGrid_8098:
    // f1..f7 = extentX, extentY, extentZ, minX, minY, minZ, maxX.
    if (extentY == 0.0f && minX == 0.0f) {
        if (extentX == minY) {
            if (extentX == 0.0f) {
                if (maxX == 0.0f) {
                    phBoundOTGrid_F7D0_h(this, extentZ, minZ);
                } else {
                    phBoundOTGrid_0568(this, extentZ, minZ, maxX);
                }
            } else if (maxX == 0.0f) {
                phBoundOTGrid_2130_h(this, extentX, extentZ, minZ);
            } else {
                phBoundOTGrid_35F0_h(this, extentX, extentZ, minZ, maxX);
            }
        } else if (maxX == 0.0f) {
            phBoundOTGrid_4A68(this, extentX, extentZ, minY, minZ);
        } else {
            phBoundOTGrid_5E80_h(this, extentX, extentY, minY, minZ, maxX);
        }
    } else {
        phBoundCapsule_7BD0(this, extentX, extentY, extentZ, minX, minY, minZ, maxX);
    }

    return 0;
}

// ─────────────────────────────────────────────────────────────────────────────
// phBoundOTGrid::GetCellAtIndex (vfn_11) @ 0x8229D448 | size: 0x3C
//
// Retrieves the grid cell at the root level (index 0) and calls its vtable
// slot 11 method. Falls back to global display object if grid is not initialized.
// ─────────────────────────────────────────────────────────────────────────────
void phBoundOTGrid::GetCellAtIndex() {
    void* gridData = m_pGridData; // +0x90 (144)

    if (gridData) {
        // Call vtable slot 11 on the root grid cell with parameter 0
        void** cellVTable = *(void***)gridData;
        typedef void (*VTableFunc)(void*, int);
        VTableFunc func = (VTableFunc)cellVTable[11];
        func(gridData, 0);
        return;
    }

    // Fallback: call vtable slot 9 on global display object
    void* displayObj = g_display_obj_ptr;
    void** displayVTable = *(void***)displayObj;
    typedef void (*DisplayFunc)(void*);
    DisplayFunc fallback = (DisplayFunc)displayVTable[9];
    fallback(displayObj);
}

// ─────────────────────────────────────────────────────────────────────────────
// phBoundOTGrid::QueryCellState (vfn_12) @ 0x8229D488 | size: 0x2C
//
// Queries the state of the root grid cell by calling its vtable slot 12 method.
// Returns nullptr if grid is not initialized.
// ─────────────────────────────────────────────────────────────────────────────
void* phBoundOTGrid::QueryCellState() {
    void* gridData = m_pGridData; // +0x90 (144)

    if (gridData) {
        // Call vtable slot 12 on the root grid cell with parameter 0
        void** cellVTable = *(void***)gridData;
        typedef void* (*VTableFunc)(void*, int);
        VTableFunc func = (VTableFunc)cellVTable[12];
        return func(gridData, 0);
    }

    return nullptr;
}

// ─────────────────────────────────────────────────────────────────────────────
// phBoundOTGrid::RenderCell (vfn_14) @ 0x8229D4B8 | size: 0x4C
//
// Renders a specific grid cell by calculating its index and calling the cell's
// vtable slot 14 method. Falls back to global display object if grid is null.
//
// Parameters:
//   cellIndex - Index of the cell to render (used to calculate grid offset)
// ─────────────────────────────────────────────────────────────────────────────
void phBoundOTGrid::RenderCell(int cellIndex) {
    void* gridData = m_pGridData; // +0x90 (144)

    if (gridData) {
        // Calculate cell offset: cellIndex * 192 bytes per cell
        int cellOffset = cellIndex * 192;
        void* cell = (char*)gridData + cellOffset;

        if (cell) {
            // Call vtable slot 14 on the specific grid cell
            void** cellVTable = *(void***)cell;
            typedef void (*VTableFunc)(void*);
            VTableFunc func = (VTableFunc)cellVTable[14];
            func(cell);
            return;
        }
    }

    // Fallback: call vtable slot 9 on global display object
    void* displayObj = g_display_obj_ptr;
    void** displayVTable = *(void***)displayObj;
    typedef void (*DisplayFunc)(void*);
    DisplayFunc fallback = (DisplayFunc)displayVTable[9];
    fallback(displayObj);
}

// ─────────────────────────────────────────────────────────────────────────────
// phBoundOTGrid::UpdateCell (vfn_15) @ 0x8229D548 | size: 0x50
//
// Updates a specific grid cell by calculating its index and calling the cell's
// vtable slot 15 method. Falls back to global display object if grid is null.
//
// Parameters:
//   cellIndex - Index of the cell to update
// ─────────────────────────────────────────────────────────────────────────────
void phBoundOTGrid::UpdateCell(int cellIndex) {
    void* gridData = m_pGridData; // +0x90 (144)

    if (gridData) {
        // Calculate cell offset: cellIndex * 192 bytes per cell
        int cellOffset = cellIndex * 192;
        void* cell = (char*)gridData + cellOffset;

        if (cell) {
            // Call vtable slot 15 on the specific grid cell with parameter 0
            void** cellVTable = *(void***)cell;
            typedef void (*VTableFunc)(void*, int);
            VTableFunc func = (VTableFunc)cellVTable[15];
            func(cell, 0);
            return;
        }
    }

    // Fallback: call vtable slot 9 on global display object
    void* displayObj = g_display_obj_ptr;
    void** displayVTable = *(void***)displayObj;
    typedef void (*DisplayFunc)(void*);
    DisplayFunc fallback = (DisplayFunc)displayVTable[9];
    fallback(displayObj);
}

// ─────────────────────────────────────────────────────────────────────────────
// phBoundOTGrid::ProcessCell (vfn_16) @ 0x8229D508 | size: 0x3C
//
// Processes a specific grid cell by calculating its index and calling the cell's
// vtable slot 16 method. Returns nullptr if grid or cell is null.
//
// Parameters:
//   cellIndex - Index of the cell to process
// ─────────────────────────────────────────────────────────────────────────────
void* phBoundOTGrid::ProcessCell(int cellIndex) {
    void* gridData = m_pGridData; // +0x90 (144)

    if (gridData) {
        // Calculate cell offset: cellIndex * 192 bytes per cell
        int cellOffset = cellIndex * 192;
        void* cell = (char*)gridData + cellOffset;

        if (cell) {
            // Call vtable slot 16 on the specific grid cell
            void** cellVTable = *(void***)cell;
            typedef void* (*VTableFunc)(void*);
            VTableFunc func = (VTableFunc)cellVTable[16];
            return func(cell);
        }
    }

    return nullptr;
}

// ─────────────────────────────────────────────────────────────────────────────
// phBoundOTGrid::IsCellValid (vfn_17) @ 0x8229D598 | size: 0x38
//
// Checks if a grid cell at the specified index exists and is valid.
//
// Parameters:
//   cellIndex - Index of the cell to check (must be >= 0)
//
// Returns: true if cell exists, false otherwise
// ─────────────────────────────────────────────────────────────────────────────
bool phBoundOTGrid::IsCellValid(int cellIndex) {
    if (cellIndex < 0) {
        return false;
    }

    void* gridData = m_pGridData; // +0x90 (144)

    if (!gridData) {
        return false;
    }

    // Calculate cell offset: cellIndex * 192 bytes per cell
    int cellOffset = cellIndex * 192;
    void* cell = (char*)gridData + cellOffset;

    return (cell != nullptr);
}

} // namespace rage

// namespace rage

// ─────────────────────────────────────────────────────────────────────────────
// rage::phBoundOTGrid::RoundToNearestInt @ 0x82431910 | size: 0x3C
//
// Rounds a double-precision floating point value to the nearest integer,
// handling edge cases and clamping. Uses PowerPC fsel-based rounding logic.
//
// This is a helper function used by grid coordinate conversion routines to
// convert world-space positions to discrete grid cell indices.
//
// Returns: Rounded value as a double
// ─────────────────────────────────────────────────────────────────────────────
double rage::phBoundOTGrid::RoundToNearestInt(double value) {
    // Convert to int64 and back to get truncated value
    int64_t truncated = static_cast<int64_t>(value);
    double truncatedFloat = static_cast<double>(truncated);

    // Calculate the fractional part
    double fraction = value - truncatedFloat;

    // Adjust for rounding: if fraction >= 0.5, round up; otherwise round down
    double rounded = (fraction >= 0.0) ? truncatedFloat : (truncatedFloat - 1.0);

    // Handle edge cases using fsel-style logic
    double absValue = (value >= 0.0) ? value : -value;
    double result = (fraction >= 0.0) ? rounded : truncatedFloat;

    // Clamp to valid range
    const double MAX_SAFE_INT = 9007199254740992.0; // 2^53
    result = (absValue <= MAX_SAFE_INT) ? result : value;

    return result;
}

// ─────────────────────────────────────────────────────────────────────────────
// rage::phBoundOTGrid::WorldPositionToGridIndex @ 0x8229B418 | size: 0xC8
//
// Converts a 3D world-space position to a linear grid cell index within the
// octree grid's spatial partitioning structure.
//
// The function:
// 1. Scales the input position by the grid's scale factor
// 2. Rounds to integer grid coordinates
// 3. Subtracts grid offsets to get cell indices
// 4. Validates that the cell is within grid bounds
// 5. Computes linear index: index = dim_y * cell_z + cell_x
//
// Parameters:
//   position - Pointer to 3-component float vector [x, y, z]
//
// Returns: Grid cell index (>= 0) if position is within bounds, -1 otherwise
// ─────────────────────────────────────────────────────────────────────────────
int rage::phBoundOTGrid::WorldPositionToGridIndex(const float* position) {
    // Load grid parameters
    float scaleFactor = m_gridScaleFactor; // +116 (0x74)
    int32_t offsetY = m_gridOffsetY;       // +120 (0x78)
    int32_t dimensionY = m_gridDimensionY; // +128 (0x80)
    int32_t offsetX = m_gridOffsetX;       // +132 (0x84)
    int32_t dimensionX = m_gridDimensionX; // +140 (0x8C)

    // Scale and round Z coordinate
    float scaledZ = position[2] * scaleFactor;
    double roundedZ = RoundToNearestInt(static_cast<double>(scaledZ));
    int32_t cellZ = static_cast<int32_t>(roundedZ) - offsetX;

    // Scale and round X coordinate
    float scaledX = position[0] * scaleFactor;
    double roundedX = RoundToNearestInt(static_cast<double>(scaledX));
    int32_t cellX = static_cast<int32_t>(roundedX) - offsetY;

    // Validate bounds
    if (cellX < 0 || cellX >= dimensionY) {
        return -1; // Out of bounds in X dimension
    }

    if (cellZ < 0 || cellZ >= dimensionX) {
        return -1; // Out of bounds in Z dimension
    }

    // Compute linear grid index
    int32_t gridIndex = dimensionY * cellZ + cellX;
    return gridIndex;
}

/**
 * rage::phBoundOTGrid::phBoundOTGrid @ 0x8229B4E0 | size: 0x70 (112 bytes)
 *
 * Constructor for phBoundOTGrid, the octree-grid collision bound used for
 * large static world geometry.
 */
void phBoundOTGrid_Constructor(void* thisPtr) {
    uint8_t* obj = (uint8_t*)thisPtr;

    phBound_Constructor(thisPtr);

    *(uint32_t*)(obj + 0) = 0x82058854; // vtable -> rage::phBoundOTGrid
    *(uint8_t*)(obj + 4) = 6;           // bound type = OTGrid
    *(float*)(obj + 112) = 0.0f;
    *(float*)(obj + 116) = 0.0f;
    *(uint32_t*)(obj + 120) = 0;
    *(uint32_t*)(obj + 124) = 0;
    *(uint32_t*)(obj + 128) = 0;
    *(uint32_t*)(obj + 132) = 0;
    *(uint32_t*)(obj + 136) = 0;
    *(uint32_t*)(obj + 140) = 0;
    *(uint32_t*)(obj + 148) = 0xFFFFFFFF;
    *(uint32_t*)(obj + 144) = 0;
    *(uint32_t*)(obj + 152) = 0;
    *(uint32_t*)(obj + 156) = 0;
}
