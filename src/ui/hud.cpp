/**
 * hud.cpp — the front end screen
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The base class is in hud_flash_base.cpp; the other screens have files of their
 * own.
 */

#include "hud_internal.hpp"
#include "rage/resource_memory.hpp"
#include "rage/time_manager.hpp"

// ─────────────────────────────────────────────────────────────────────────────
// hudFrontEnd
// ─────────────────────────────────────────────────────────────────────────────

/** hudFrontEnd::~hudFrontEnd @ 0x823233C8 | size: 0x7C. Does not free the movie info. */
hudFrontEnd::~hudFrontEnd() {
    if (m_array12CCapacity != 0) {
        ::operator delete(m_pArray12C);
    }
    if (m_array124Capacity != 0) {
        ::operator delete(m_pArray124);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Not HUD code: this belongs with rage::mfAnimationController in src/anim.
// ─────────────────────────────────────────────────────────────────────────────

/* ── External dependencies for network cleanup ────────────────────────────── */

/* RAGE cleanup function @ 0x8214C788 */
extern void mfResource_Release(void* pObject);

/* Network cleanup function @ 0x82115B40 */
extern void mfResource_Free(void* pObject, int mode);

/* Vtable for rage::mfAnimationController @ 0x8205A054 */
extern void* g_vtable_mfAnimationController;  /* @ 0x8205A054 */


/* ═══════════════════════════════════════════════════════════════════════════
 * mfAnimationController_DestroyBody @ 0x822DF5D8 | size: 0x5c (92 bytes)
 *
 * Network object cleanup/destructor function.
 *
 * This function performs cleanup operations on a network object, setting its
 * vtable and calling cleanup functions on embedded objects.
 *
 * Network object layout (partial):
 *   +0x00 (0)    m_vtable      - Vtable pointer
 *   +0x04 (4)    m_embedded    - Embedded object requiring cleanup
 *   +0x1C (28)   m_pResource   - Resource pointer (at embedded+24)
 *   +0x22 (34)   m_flags       - Status flags (at embedded+30)
 *
 * Algorithm:
 *   1. Set vtable to mfAnimationController
 *   2. Call mfResource_Release on embedded object at offset +4
 *   3. If flags at embedded+30 are non-zero:
 *      a. Check if resource pointer at embedded+24 is non-null
 *      b. If so, call mfResource_Free with mode 3 to clean up resource
 * ═══════════════════════════════════════════════════════════════════════════ */
void mfAnimationController_DestroyBody(void* pThis)
{
    uint8_t* netObj = (uint8_t*)pThis;

    /* Set vtable pointer */
    *(void**)netObj = &g_vtable_mfAnimationController;

    /* Get pointer to embedded object at offset +4 */
    void* pEmbedded = netObj + 4;

    /* Call RAGE cleanup on embedded object */
    mfResource_Release(pEmbedded);

    /* Check flags at embedded+30 */
    uint16_t flags = *(uint16_t*)((uint8_t*)pEmbedded + 30);

    if (flags != 0) {
        /* Load resource pointer from embedded+24 */
        void* pResource = *(void**)((uint8_t*)pEmbedded + 24);

        if (pResource != nullptr) {
            /* Clean up resource with mode 3 */
            mfResource_Free(pResource, 3);
        }
    }
}
