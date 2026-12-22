/**
 * ph_collision.cpp — polygon set-up, collision debug flags and a few helpers of
 * the bound loader.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "ph_bound_layout.hpp"
#include "ph_field_access.hpp"
#include "ph_physics.hpp"
#include "rage/par_manager.hpp"

extern uint8_t g_physicsDisabled;     // @ 0x826064E0
extern "C" uint32_t g_phCollisionFlags;   // @ 0x825C48E8

extern void ph_1310(void* object, void* loader);    // phBoundGeometry load constructor @ 0x82291310
extern void ph_9BC0(void* pointerField);            // resource pointer fix-up @ 0x82299BC0
extern uint32_t ph_3760(uint32_t tokenizer, uint32_t bound, uint32_t materialIndex, uint32_t unused);  // @ 0x82123760
extern void ph_1EF8(uint32_t tokenizer, uint32_t a, uint32_t b, uint8_t* outA, uint32_t c, uint8_t* outB, uint32_t d,
                    uint32_t e);                     // @ 0x82121EF8
extern bool fiAsciiTokenizer_CheckToken(void* tokenizer, const char* expectedToken, bool consume);  // @ 0x822E5908 (was ph_5908)

namespace {

const float kDefaultDensity = 300.0f;  // @ 0x8202D114

phPolygonLayout* AsPolygon(void* polygon) {
    return static_cast<phPolygonLayout*>(polygon);
}

} // namespace

// =============================================================================
// Polygons
// =============================================================================

/**
 * phGetStateCodeFromFlag22 @ 0x8221FD58 | size: 0x18
 *
 * Returns the number of vertices of a polygon: 3 when the fourth index is zero.
 */
int phGetStateCodeFromFlag22(const void* polygon) {
    return static_cast<const phPolygonLayout*>(polygon)->m_vertex[3] == 0 ? 3 : 4;
}

/**
 * phSetByteFlag15 @ 0x8221FD70 | size: 0x8
 *
 * Sets the material index, which is stored in the last byte of the area.
 */
void phSetByteFlag15(void* polygon, uint8_t materialIndex) {
    phPolygon_SetMaterialIndex(AsPolygon(polygon), materialIndex);
}

/**
 * phCollisionPairArrayInit @ 0x8221FD78 | size: 0x58
 *
 * Polygon constructor: zero normal, area and vertices, and no neighbours. Does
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
        self->m_neighbour[i] = 0xFFFF;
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

/** ph_TestCollisionBit9 @ 0x8228C1C8 | size: 0x24 */
bool ph_TestCollisionBit9() {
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

/**
 * ph_SetBoundVector @ 0x8228D1B8 | size: 0x18
 *
 * Stores the vector at +0x50 and sets the byte at +6.
 */
void ph_SetBoundVector(void* bound, const void* vector) {
    memcpy(SubObject(bound, 0x50), vector, 16);
    FieldAt<uint8_t>(bound, 6) = 1;
}

/**
 * ph_InitPhysicsConfig @ 0x822E5278 | size: 0x34
 *
 * Fills part of a 160-byte structure with the two arguments and constants. The
 * purpose of the fields is not established.
 */
void ph_InitPhysicsConfig(void* config, uint32_t value4, uint32_t valueC) {
    FieldAt<uint32_t>(config, 0x04) = value4;
    FieldAt<uint32_t>(config, 0x08) = 1;
    FieldAt<uint32_t>(config, 0x0C) = valueC;
    FieldAt<uint32_t>(config, 0x10) = 32;
    FieldAt<uint32_t>(config, 0x14) = 2;
    FieldAt<uint32_t>(config, 0x18) = 0;
    FieldAt<uint8_t>(config, 0x1C) = 0;
    FieldAt<uint32_t>(config, 0x9C) = 0;
}

/** ph_GetBoundPointer @ 0x822AFFB8 | size: 0x1C — reads +0x42A0 or +0x42A4 */
void* ph_GetBoundPointer(const void* object, bool useFirst) {
    return PointerAt(object, useFirst ? 0x42A0 : 0x42A4);
}

} // namespace rage

/**
 * phCollisionManager_Constructor @ 0x82298F50 | size: 0x58
 *
 * Load constructor of phBoundOctree: builds the phBoundGeometry part, fixes the
 * pointer at +0xB0 up and stores the bound in the object it refers to.
 */
void* phCollisionManager_Constructor(void* bound, void* loader) {
    ph_1310(bound, loader);
    FieldAt<uint32_t>(bound, 0) = 0x8205872C;

    ph_9BC0(SubObject(bound, 0xB0));
    FieldAt<uint32_t>(PointerAt(bound, 0xB0), 4) = AddressOf(bound);
    return bound;
}

/**
 * phContactManager_AddShape @ 0x82118DB8 | size: 0x44
 *
 * Calls ph_3760 with the word at +4 of `source` and of the object at +0xA4, and
 * stores the result at +0xA8.
 */
void phContactManager_AddShape(void* self, const void* source) {
    const void* target = PointerAt(self, 0xA4);
    FieldAt<uint32_t>(self, 0xA8) = ph_3760(FieldAt<uint32_t>(source, 4), FieldAt<uint32_t>(target, 4), 0xFF, 0);
}

/**
 * phContactManager_RegisterSurface @ 0x82118E00 | size: 0x6C
 *
 * Calls ph_1EF8 with data from the object at +0xA4 and counts the calls in the
 * byte at +0x1AC. The original tests that pointer before reading +8 but reads
 * +4 without a test.
 */
void phContactManager_RegisterSurface(void* self, const void* source) {
    const void* target = PointerAt(self, 0xA4);
    const uint32_t targetField8 = target != nullptr ? FieldAt<uint32_t>(target, 8) : 0;

    ph_1EF8(FieldAt<uint32_t>(source, 4), targetField8, FieldAt<uint32_t>(target, 4), &FieldAt<uint8_t>(self, 0x1AA),
            FieldAt<uint32_t>(self, 0xB0), &FieldAt<uint8_t>(self, 0x1AB), FieldAt<uint32_t>(self, 0xB4), 0xFF);
    FieldAt<uint8_t>(self, 0x1AC)++;
}

/**
 * phPool_ResolveHandleLocked @ 0x82123608 | size: 0x74
 *
 * Reads one block from a tokenizer: checks the opening token, lets the parser create
 * the object for the field at +0xA4 and checks the closing token.
 */
void phPool_ResolveHandleLocked(void* self, const void* source) {
    fiAsciiTokenizer_CheckToken(reinterpret_cast<void*>(static_cast<uintptr_t>(FieldAt<uint32_t>(source, 4))), "{", true);
    void* object;
    g_parManager->LoadObject(static_cast<fiStreamBuf*>(PointerAt(PointerAt(source, 4), 0xC)), &object);
    FieldAt<uint32_t>(self, 0xA4) = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(object));
    fiAsciiTokenizer_CheckToken(reinterpret_cast<void*>(static_cast<uintptr_t>(FieldAt<uint32_t>(source, 4))), "}", true);
}

/**
 * phContact_ComputeImpulse @ 0x82123E78 | size: 0x9C
 *
 * Default mass of a bound part: 300 times the absolute volume of the bound at
 * +0x100 (slot 8), or zero without a bound. The original logs a negative volume
 * ("Bound part has volume %f!") through a function that is empty in this build.
 */
float phContact_ComputeImpulse(void* /*unused*/, const void* part) {
    float volume = 0.0f;
    if (void* bound = PointerAt(part, 0x100)) {
        volume = fabsf(phGuestVCall<8, float>(bound));
    }
    return volume * kDefaultDensity;
}
