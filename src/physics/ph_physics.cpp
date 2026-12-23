/**
 * ph_physics.cpp — small functions whose symbol-map names start with "ph_" and
 * that belong to no physics class: constructors of drawable and scene objects,
 * relocation of loaded pointers, and path and string helpers.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The physics code itself is in ph_math, ph_collision, ph_simulator,
 * ph_archetype, ph_articulated_collider and the ph_bound and
 * ph_joint files.
 */

#include "ph_bound_layout.hpp"
#include "ph_field_access.hpp"
#include "ph_heap.hpp"
#include "ph_physics_internal.hpp"
#include "rage/rmcore/rmc_drawable.hpp"

#include <new>
#include <stdlib.h>

void Matrix_FromAxisAngle(phMat44* matrix, const float* axis, float angle);  // @ 0x820C3DA0, ph_bound_misnamed.cpp

extern uint8_t* g_pShell;        // @ 0x825EAB30
extern void* g_pLevelMgr;        // @ 0x82606564

// =============================================================================
// Strings
// =============================================================================

/** rage_strchr @ 0x824321B0 | size: 0x3C — strchr */
extern "C" const char* rage_strchr(const char* text, int character) {
    const uint8_t wanted = static_cast<uint8_t>(character);
    for (; *text != '\0'; text++) {
        if (static_cast<uint8_t>(*text) == wanted) {
            return text;
        }
    }
    return character == 0 ? text : nullptr;
}

/**
 * phNormalizePath @ 0x820F0908 | size: 0x64
 * Copies a path of at most `size` bytes, in lower case and with forward slashes.
 */
void phNormalizePath(char* out, const char* path, int size) {
    for (int remaining = size - 1; remaining > 0 && *path != '\0'; remaining--) {
        char character = *path++;
        if (character >= 'A' && character <= 'Z') {
            character = static_cast<char>(character + ('a' - 'A'));
        } else if (character == '\\') {
            character = '/';
        }
        *out++ = character;
    }
    *out = '\0';
}

// =============================================================================
// Resource pointers
// =============================================================================

/**
 * ph_AdvanceSegmentedPtr @ 0x820C3870 | size: 0x38
 *
 * Relocates one pointer of an object that was loaded in place. The resource holds
 * the original base address (+0x4), a page size (+0x4C) and, from +0x8, what to
 * add to the pointers into each page. Null stays null.
 */
void ph_AdvanceSegmentedPtr(void* resource, void* pointer) {
    uint32_t& address = *static_cast<uint32_t*>(pointer);
    if (address == 0) {
        return;
    }
    const uint32_t page = (address - FieldAt<uint32_t>(resource, 0x4)) / FieldAt<uint32_t>(resource, 0x4C);
    address += (&FieldAt<uint32_t>(resource, 0x8))[page];
}

/** phAlignUp4 @ 0x820F9598 | size: 0xC */
uint32_t phAlignUp4(uint32_t value) {
    return (value + 3) & ~3u;
}

/** ph_GetSimulationContext @ 0x820F95A8 | size: 0x8 — returns the word at +0x94 */
void* ph_GetSimulationContext(void* object) {
    return PointerAt(object, 0x94);
}

// =============================================================================
// Constructors
// =============================================================================

/**
 * ph_4220 @ 0x82124220 | size: 0xCC — rage::fragDrawable constructor. The class derives from rmcDrawable; its own
 * members are still addressed by the offsets of the original.
 */
void* fragDrawable_Constructor(void* object) {
    new (object) rmcDrawable;

    FieldAt<uint32_t>(object, 0x000) = 0x82033094;
    memset(SubObject(object, 0x100), 0, 0x30);
    FieldAt<uint8_t>(object, 0x112) = 1;

    // Identity matrix at +0xC0. The w lanes of the first three rows are not written.
    for (uint32_t row = 0; row < 3; row++) {
        for (uint32_t column = 0; column < 3; column++) {
            FieldAt<float>(object, 0xC0 + row * 0x10 + column * 4) = row == column ? 1.0f : 0.0f;
        }
    }
    memset(SubObject(object, 0xF0), 0, 0x10);
    return object;
}

/**
 * ph_ctor_B3B0 @ 0x8212B3B0 | size: 0xB8
 * rage::sgNode constructor for a node loaded in place: relocates its three links.
 */
void* sgNode_PlaceConstructor(void* node, void* resource) {
    FieldAt<uint32_t>(node, 0x0) = 0x8203AB8C;  // rage::xmlNode
    ph_AdvanceSegmentedPtr(resource, SubObject(node, 0x4));
    ph_AdvanceSegmentedPtr(resource, SubObject(node, 0x8));
    ph_AdvanceSegmentedPtr(resource, SubObject(node, 0xC));
    FieldAt<uint32_t>(node, 0x0) = 0x8203338C;
    return node;
}

/** sgNode_Create @ 0x8212B2B0 | size: 0x7C. The function that makes a node for its name in an XML file. */
void* sgNode_Create() {
    uint32_t* node = phGuestPtr<uint32_t>(phHeap_Allocate(0x10));
    if (node != nullptr) {
        node[0] = 0x8203338C;
        node[1] = 0;
        node[2] = 0;
        node[3] = 0;
    }
    return node;
}

/** ph_ctor_C650 @ 0x8213C650 | size: 0xAC — rage::crIKSolverIterativeLimb constructor */
void* crIKSolverIterativeLimb_Constructor(void* solver) {
    FieldAt<uint32_t>(solver, 0x04) = 3;
    FieldAt<uint8_t>(solver, 0x08) = 0;
    FieldAt<uint8_t>(solver, 0x09) = 0;
    memcpy(SubObject(solver, 0x10), phGuestPtr<const void>(0x825CB850), 0x20);
    FieldAt<uint32_t>(solver, 0x00) = 0x82033CC4;
    FieldAt<uint32_t>(solver, 0x30) = 10;
    FieldAt<float>(solver, 0x34) = 0.08726647f;  // 5 degrees
    FieldAt<float>(solver, 0x38) = 0.2617994f;   // 15 degrees
    FieldAt<float>(solver, 0x3C) = 0.75f;
    FieldAt<float>(solver, 0x40) = 0.25f;
    return solver;
}

// =============================================================================
// Drawing
// =============================================================================

/**
 * ResetViewBound (phBoundCapsule_C2C8_fw) @ 0x8230C2C8 | size: 0x138
 *
 * Passes a matrix to slot 32 of every object in one of two lists; which list
 * depends on byte +0x240 of the game loop. The matrix is the identity or, with
 * `angle`, a rotation about the y axis with the translation (0, -20, 0).
 */
extern "C" void ResetViewBound(void* /*unused*/, const float* angle) {
    const uint32_t listOffset = g_pShell[0x240] != 0 ? 0x4C : 0x40;
    const void* list = PointerAt(g_pLevelMgr, listOffset);
    const int32_t count = FieldAt<int32_t>(list, 0x10);
    for (int32_t i = 0; i < count; i++) {
        void* object = nullptr;
        if (i < FieldAt<int32_t>(list, 0x10)) {
            object = PointerAt(PointerAt(list, 0x14), i * 4u);
        }

        alignas(16) phMat44 matrix = {};
        matrix.row[0].x = 1.0f;
        matrix.row[1].y = 1.0f;
        matrix.row[2].z = 1.0f;
        if (angle != nullptr) {
            const float yAxis[3] = { 0.0f, 1.0f, 0.0f };
            Matrix_FromAxisAngle(&matrix, yAxis, *angle);
            matrix.row[3].x = 0.0f;
            matrix.row[3].y = -20.0f;
            matrix.row[3].z = 0.0f;
        }
        phGuestVCall<32>(object, static_cast<const phMat44*>(&matrix));
    }
}

