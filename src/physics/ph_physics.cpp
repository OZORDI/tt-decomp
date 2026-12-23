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
#include "game/level/lvl_level.hpp"
#include "game/level/lvl_level_mgr.hpp"

#include <new>
#include <stdlib.h>

void Matrix_FromAxisAngle(phMat44* matrix, const float* axis, float angle);  // @ 0x820C3DA0, ph_bound_misnamed.cpp

extern uint8_t* g_pShell;        // @ 0x825EAB30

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
 * ResetViewBound @ 0x8230C2C8 | size: 0x138 (was phBoundCapsule_C2C8_fw)
 *
 * Places all pieces of the level that is shown at the origin or, with `angle`,
 * turned about the y axis and 20 below it.
 */
extern "C" void ResetViewBound(void* /*unused*/, const float* angle) {
    const lvlLevelMgr& levels = *static_cast<const lvlLevelMgr*>(g_pLevelMgr);
    const lvlLevel& level = g_pShell[0x240] != 0 ? *levels.m_pFrontEndLevel : *levels.m_pLevel;
    for (int32_t i = 0; i < level.m_pieceCount; i++) {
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
        level.m_pPieces[i]->SetMatrix(matrix);
    }
}
