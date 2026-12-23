/**
 * rage_engine_dtors.cpp — RAGE Engine Destructor and Cleanup Collection
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Cross-subsystem destructor implementations that span multiple RAGE modules:
 *
 *   grmShaderGroup (Graphics):
 *     - grmShaderGroup_ArrayDtor68    — array dtor for 68-byte shader elements
 *     - grmModelGeom_Destroy          — graphics model geometry destructor
 */
#include <cstdint>

// ─────────────────────────────────────────────────────────────────────────────
// External functions
// ─────────────────────────────────────────────────────────────────────────────

// RAGE heap free.
// @ 0x820C00C0
extern "C" void rage_free(void* ptr);

// grmShaderGroup element destructor — destroys a single 68-byte shader element.
// @ 0x820E39C0 | size: 0x90
extern "C" void grmShaderGroup_DestroyElement68(void* element);


// ═══════════════════════════════════════════════════════════════════════════════
//  grmShaderGroup — Graphics Array Destructors
// ═══════════════════════════════════════════════════════════════════════════════

/**
 * grmShaderGroup_ArrayDtor68  @ 0x820E7520 | size: 0x68
 *
 * Array destructor for 68-byte shader elements.  Checks flags at +6,
 * reads array pointer from +0, reads count from (array - 4),
 * iterates backwards calling grmShaderGroup_DestroyElement68.
 */
extern "C" void grmShaderGroup_ArrayDtor68(void* self)
{
    uint8_t* obj = static_cast<uint8_t*>(self);
    uint16_t flags = *reinterpret_cast<uint16_t*>(obj + 6);

    if (flags != 0) {
        void* arrayPtr = *reinterpret_cast<void**>(obj + 0);
        if (arrayPtr == nullptr)
            return;

        uint8_t* base = static_cast<uint8_t*>(arrayPtr);
        uint32_t* countPtr = reinterpret_cast<uint32_t*>(base - 4);
        uint32_t count = *countPtr;

        // Iterate backwards through 68-byte elements
        uint8_t* ptr = base + count * 68;
        for (int32_t i = static_cast<int32_t>(count) - 1; i >= 0; i--) {
            ptr -= 68;
            grmShaderGroup_DestroyElement68(ptr);
        }

        rage_free(countPtr);
    }
}

