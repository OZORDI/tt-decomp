/**
 * ph_collision.cpp — polygon set-up, collision debug flags and a few helpers of
 * the bound loader.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "ph_bound_layout.hpp"
#include "ph_field_access.hpp"
#include "ph_physics.hpp"

extern uint8_t g_physicsDisabled;     // @ 0x826064E0
extern "C" uint32_t g_phCollisionFlags;   // @ 0x825C48E8


namespace {

phPolygonLayout* AsPolygon(void* polygon) {
    return static_cast<phPolygonLayout*>(polygon);
}

} // namespace

// =============================================================================
// Polygons
// =============================================================================

/**
 * phPolygon_VertexCount @ 0x8221FD58 | size: 0x18
 *
 * Returns the number of vertices of a polygon: 3 when the fourth index is zero.
 */
int phPolygon_VertexCount(const void* polygon) {
    return static_cast<const phPolygonLayout*>(polygon)->m_vertex[3] == 0 ? 3 : 4;
}

/**
 * phPolygon_StoreMaterialIndex @ 0x8221FD70 | size: 0x8
 *
 * Sets the material index, which is stored in the last byte of the area.
 */
void phPolygon_StoreMaterialIndex(void* polygon, uint8_t materialIndex) {
    phPolygon_SetMaterialIndex(AsPolygon(polygon), materialIndex);
}

/**
 * phCollisionPairArrayInit @ 0x8221FD78 | size: 0x58
 *
 * Polygon constructor: zero normal, area and vertices, and no neighbors. Does
 * nothing while the global byte is set (resources loaded in place keep their
 * contents).
 */
void phCollisionPairArrayInit(void* polygon) {
    if (g_physicsDisabled != 0) {
        return;
    }

    phPolygonLayout* self = AsPolygon(polygon);
    for (int i = 0; i < 4; i++) {
        self->m_vertex[i] = 0;
        self->m_neighbor[i] = 0xFFFF;
    }
    self->m_normal[0] = 0.0f;
    self->m_normal[1] = 0.0f;
    self->m_normal[2] = 0.0f;
    self->m_area = 0.0f;
}

namespace rage {

/** ph_SetBoundIndices4 @ 0x8221FDF0 | size: 0x1C — makes a quad and computes its normal */
void ph_SetBoundIndices4(void* polygon, uint16_t v0, uint16_t v1, uint16_t v2, uint16_t v3, const void* vertices) {
    phPolygonLayout* self = AsPolygon(polygon);
    self->m_vertex[0] = v0;
    self->m_vertex[1] = v1;
    self->m_vertex[2] = v2;
    self->m_vertex[3] = v3;
    phPolygon_ComputeNormalAndArea(self, static_cast<const phVec4*>(vertices));
}

/** ph_SetBoundIndices3 @ 0x8221FDD0 | size: 0x20 — makes a triangle and computes its normal */
void ph_SetBoundIndices3(void* polygon, uint16_t v0, uint16_t v1, uint16_t v2, const void* vertices) {
    ph_SetBoundIndices4(polygon, v0, v1, v2, 0, vertices);
}

/** ph_CopyBoundData @ 0x8221FE10 | size: 0x34 — copies a polygon */
void ph_CopyBoundData(void* dest, const void* source) {
    memcpy(dest, source, sizeof(phPolygonLayout));
}

// =============================================================================
// Collision flags
// =============================================================================

/** ph_TestCollisionFlag @ 0x8228C1A0 | size: 0x24 */
bool ph_TestCollisionFlag(uint32_t mask) {
    return (g_phCollisionFlags & mask) != 0;
}

/** ph_WarnsAboutBounds @ 0x8228C1C8 | size: 0x24. Whether loading reports faults of a bound; named by its use. */
bool ph_WarnsAboutBounds() {
    return (g_phCollisionFlags & 0x200) != 0;
}

/** ph_SetCollisionBits @ 0x82290F30 | size: 0x2C */
void ph_SetCollisionBits(uint32_t bits, bool enable) {
    if (enable) {
        g_phCollisionFlags |= bits;
    } else {
        g_phCollisionFlags &= ~bits;
    }
}

// =============================================================================
// Miscellaneous
// =============================================================================

/** ph_GetBoundPointer @ 0x822AFFB8 | size: 0x1C — reads +0x42A0 or +0x42A4 */
void* ph_GetBoundPointer(const void* object, bool useFirst) {
    return PointerAt(object, useFirst ? 0x42A0 : 0x42A4);
}

} // namespace rage
