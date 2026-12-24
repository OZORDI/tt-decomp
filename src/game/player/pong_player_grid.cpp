/**
 * pong_player_grid.cpp — 3x3 grid of swing targets on the table
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Positions inside a grid are pairs of fractions, X then Z, of the rectangle
 * between two corners that pongTableDims::GetZoneCorners returns.
 */

#include "pong_player_internal.hpp"

using namespace pongGuest;

extern float g_blendCurveOffset;      // @ 0x825C8078  0.01 once initialised
extern float g_swingSlotGridDefault;  // @ 0x825CAF7C

static constexpr float kCellSize     = 1.0f / 3.0f;  // @ 0x825C806C
static constexpr float kHalfCellSize = 1.0f / 6.0f;  // @ 0x82079D1C

/**
 * pongTableDims::GetZoneCorners @ 0x821EFD20 | size: 0x1A4
 *
 * Two opposite corners of the target area on one half of the table. The area
 * is described by three factors: half its width, and how far it reaches from
 * the middle of that half in each direction. `useZone` selects between the
 * default factors and those of zone A (zone 0) or zone B.
 */
void pongTableDims::GetZoneCorners(uint8_t side, vec3* outCornerA, vec3* outCornerB,
                                   uint8_t zone, uint8_t useZone) const {
    const float* factors = !useZone ? m_defaultZone : zone ? m_zoneB : m_zoneA;
    const float  half    = m_extentZ * 0.5f;                        // @ 0x8202D10C
    const float  middle  = side ? -(m_extentZ * 0.25f) : m_extentZ * 0.25f;  // @ 0x825C8080
    const float  towardB = side ? factors[1] : factors[2];
    const float  towardA = side ? factors[2] : factors[1];

    outCornerB->x = factors[0] * m_extentX;
    outCornerA->x = -(factors[0] * m_extentX);
    outCornerB->y = m_surfaceY;
    outCornerA->y = m_surfaceY;
    outCornerB->z = __builtin_fmaf(towardB, half, middle);
    outCornerA->z = -__builtin_fmaf(towardA, half, -middle);
}

/**
 * InterpolateGridPosition @ 0x8219E590 | size: 0xB0
 *
 * Point between two corners at the given X and Z fractions, just above the
 * table, plus an offset. For the other side of the table the fractions count
 * from corner B.
 */
void InterpolateGridPosition(const float* fractions, uint8_t side, vec3* outPosition,
                             const vec3* cornerA, const vec3* cornerB,
                             const vec3* offset) {
    const vec3* from = side ? cornerB : cornerA;
    const vec3* to   = side ? cornerA : cornerB;

    outPosition->y = TableDims()->m_surfaceY + g_blendCurveOffset;
    outPosition->x = __builtin_fmaf(to->x - from->x, fractions[0], from->x);
    outPosition->z = __builtin_fmaf(to->z - from->z, fractions[1], from->z);

    outPosition->x += offset->x;
    outPosition->y += offset->y;
    outPosition->z += offset->z;
    outPosition->_pad += offset->_pad;
}

/** pongGridCell::Reset @ 0x8219E748 | size: 0x68 */
void pongGridCell::Reset() {
    for (vec3& corner : m_corner)
        corner = {};
    m_center[0] = g_kFloatZero;
    m_center[1] = g_kFloatZero;
    m_target = {};
    g_gridCellOffset = {};
    m_zone = 0;
    m_mode = 0;
}

/**
 * pongGridCell::UpdateTarget @ 0x8219E7B0 | size: 0x7C
 *
 * Computes the position of the cell's center and returns it.
 */
vec3* pongGridCell::UpdateTarget() {
    vec3 cornerA, cornerB;
    TableDims()->GetZoneCorners(m_mode, &cornerA, &cornerB, m_zone, 1);
    InterpolateGridPosition(m_center, m_mode, &m_target, &cornerA, &cornerB, &g_gridCellOffset);
    return &m_target;
}

/** pongSwingGrid::Clear @ 0x8219E640 | size: 0x94 */
void pongSwingGrid::Clear() {
    m_targetPosition = {};
    m_unk354 = g_kFloatZero;
    m_unk350 = g_kFloatZero;
    m_offset = {};
    m_stickOffset = {};
    m_lastStickOffset = {};
    m_targetOffset = {};
    m_movementLimit = {};
    m_isServe = 0;
    g_swingSlotGridDefault = 0.001f;  // @ 0x8202D168
    m_kickPitchOffset = 0;
    m_isNearEdge = 0;
}

/**
 * pongSwingGrid::Initialize @ 0x8219DF38 | size: 0xCC
 *
 * Builds all edges and cells for one half of the table and selects the middle
 * cell.
 */
void pongSwingGrid::Initialize(uint8_t mode, uint8_t zone) {
    m_stickStep = g_kFloatZero;
    m_zone = zone;
    m_mode = mode;
    Clear();

    for (pongGridEdge& edge : m_rowEdges)
        edge.m_bValid = 0;
    for (pongGridEdge& edge : m_columnEdges)
        edge.m_bValid = 0;
    InitializeEdges(3, 3, mode, 1);
    InitializeCells(3, 3, mode);

    m_isServe = 0;
    m_kickPitchOffset = 0;
    m_isNearEdge = 0;
    m_isMovingLeft = 0;
    m_column = 1;
    m_row = 1;
    m_isMovingRight = 0;
    m_isMovingUp = 0;
    m_isMovingDown = 0;
}

/**
 * pongSwingGrid::InitializeCells @ 0x8219E008 | size: 0x2BC
 *
 * Sets the center and the four corners of every cell, with and without the
 * grid offset. The grid is always 3x3; the first two arguments are not read.
 */
void pongSwingGrid::InitializeCells(int /*columns*/, int /*rows*/, uint8_t mode) {
    static constexpr float kCornerSign[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
    alignas(16) const vec3 noOffset = {};

    vec3 cornerA, cornerB;
    TableDims()->GetZoneCorners(mode, &cornerA, &cornerB, m_zone, 1);

    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) {
            pongGridCell& cell     = m_cells[i * 3 + j];
            pongGridCell& cellFlat = m_cellsFlat[i * 3 + j];
            const float center[2] = {
                static_cast<float>(j + 1 + j) * kCellSize * 0.5f,
                static_cast<float>(i + 1 + i) * kCellSize * 0.5f,
            };
            for (int axis = 0; axis < 2; ++axis) {
                cell.m_center[axis]     = center[axis];
                cellFlat.m_center[axis] = center[axis];
            }

            alignas(16) vec3 position = {};
            alignas(16) vec3 positionFlat = {};
            for (int corner = 0; corner < 4; ++corner) {
                const float fractions[2] = {
                    center[0] + kCornerSign[corner][0] * kHalfCellSize,
                    center[1] + kCornerSign[corner][1] * kHalfCellSize,
                };
                InterpolateGridPosition(fractions, mode, &position, &cornerA, &cornerB, &m_offset);
                InterpolateGridPosition(fractions, mode, &positionFlat, &cornerA, &cornerB,
                                        &noOffset);
                cell.m_corner[corner]     = position;
                cellFlat.m_corner[corner] = positionFlat;
            }

            cell.m_mode     = mode;
            cell.m_zone     = m_zone;
            cellFlat.m_mode = mode;
            cellFlat.m_zone = m_zone;
            g_gridCellOffset = m_offset;
        }
    }
}

/**
 * pongSwingGrid::InitializeEdges @ 0x8219E2C8 | size: 0x2C8
 *
 * Computes the four lines between the grid's rows and the four between its
 * columns. `includeFlat` also fills the copies without the grid offset. The
 * grid is always 3x3; the first two arguments are not read.
 */
void pongSwingGrid::InitializeEdges(int /*columns*/, int /*rows*/, uint8_t mode,
                                    uint8_t includeFlat) {
    alignas(16) const vec3 noOffset = {};
    for (int line = 0; line < 4; ++line) {
        m_rowEdges[line].m_bValid = 0;
        m_columnEdges[line].m_bValid = 0;
        if (includeFlat) {
            m_rowEdgesFlat[line].m_bValid = 0;
            m_columnEdgesFlat[line].m_bValid = 0;
        }
    }

    vec3 cornerA, cornerB;
    TableDims()->GetZoneCorners(mode, &cornerA, &cornerB, m_zone, 1);

    const auto setEdge = [&](pongGridEdge& edge, const float (&start)[2], const float (&end)[2],
                             const vec3& offset) {
        InterpolateGridPosition(start, mode, &edge.m_start, &cornerA, &cornerB, &offset);
        InterpolateGridPosition(end, mode, &edge.m_end, &cornerA, &cornerB, &offset);
        edge.m_bValid = 1;
    };

    // The original visits both borders of each cell and skips finished lines.
    for (int line = 0; line < 4; ++line) {
        const float x = static_cast<float>(line) * kCellSize;
        const float start[2] = {x, 0.0f}, end[2] = {x, 1.0f};
        setEdge(m_columnEdges[line], start, end, m_offset);
        if (includeFlat)
            setEdge(m_columnEdgesFlat[line], start, end, noOffset);
    }
    for (int line = 0; line < 4; ++line) {
        const float z = static_cast<float>(line) * kCellSize;
        const float start[2] = {0.0f, z}, end[2] = {1.0f, z};
        setEdge(m_rowEdges[line], start, end, m_offset);
        if (includeFlat)
            setEdge(m_rowEdgesFlat[line], start, end, noOffset);
    }
}

/**
 * pongSwingGrid::UpdateTargetPosition @ 0x8219E6D8 | size: 0x70
 *
 * Target of the selected cell plus the target offset.
 */
const vec3* pongSwingGrid::UpdateTargetPosition() {
    const vec3* target = m_cells[m_column * 3 + m_row].UpdateTarget();
    m_targetPosition = {
        target->x + m_targetOffset.x,
        target->y + m_targetOffset.y,
        target->z + m_targetOffset.z,
        target->_pad + m_targetOffset._pad,
    };
    return &m_targetPosition;
}

/**
 * pongSwingGrid::ClampMovementToCourtBounds @ 0x8219D558 | size: 0xD8
 *
 * Shortens the X and Z part of a movement by the limits at +0x380, not past
 * zero, and caps what is left at 5.
 */
void pongSwingGrid::ClampMovementToCourtBounds(float* delta) const {
    static constexpr float kMaxStep = 5.0f;  // @ 0x82079CF8, negated @ 0x82079CE8

    const auto shorten = [](float& value, float limit) {
        if (value > 0.0f)
            value = ClampToRange(value - limit, 0.0f, kMaxStep);
        if (value < 0.0f)
            value = ClampToRange(limit + value, -kMaxStep, 0.0f);
    };
    shorten(delta[0], m_movementLimit.x);
    shorten(delta[2], m_movementLimit.z);
}

/** pongSwingGrid::Construct @ 0x8219CF90 | size: 0x160 (was game_CF90) */
pongSwingGrid* pongSwingGrid::Construct() {
    for (pongGridCell& cell : m_cells)
        cell.Reset();
    for (pongGridCell& cell : m_cellsFlat)
        cell.Reset();
    pongGridEdge* const edgeLists[4] = {m_rowEdges, m_columnEdges, m_rowEdgesFlat,
                                        m_columnEdgesFlat};
    for (pongGridEdge* edges : edgeLists) {
        for (int i = 0; i < 4; ++i) {
            edges[i].m_start = {};
            edges[i].m_end = {};
            edges[i].m_bValid = 0;
        }
    }
    for (vec3& value : m_unk300)
        value = {};
    m_mode = 0;
    m_zone = 0;
    m_isNearEdge = 0;
    Initialize(0, 0);
    return this;
}
