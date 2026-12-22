/**
 * rage_grm.cpp — Graphics / rendering class implementations
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage_grm.hpp"

// Forward declarations for external functions
extern "C" void fragDrawable_0AA0_2h(void* geom, void* drawable, uint32_t index, void* param);

// Helpers used by lifted dispatch methods (all raw recomp stubs).
extern "C" void   rage_free(uint32_t ptr);              // @ 0x820C00C0
extern "C" void   rage_1028(uint32_t a, uint32_t b,          // @ 0x820F1028
                            uint32_t c, uint32_t d,
                            uint32_t e);
extern "C" void   grmModelFactory_sm_DeclMap_dtor(uint32_t); // @ 0x820F3CA0
extern "C" void   ke_1ED8(uint32_t chunk);                   // @ 0x820F1ED8
extern "C" void   grcSetup_vfn_2_CFD0_1(uint32_t self);      // @ 0x8215CFD0

// SDA-resident globals (r13+0 chain / factory-singleton pointer).

namespace {

uint32_t GuestAddress(const void* ptr) {
    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(ptr));
}

} // namespace

namespace rage {

// ── rage::spdApical ───────────────────────────────────────────────────────────

void spdApical::SetLodNear(float value) {
    unk_10 = value;
}

void spdApical::SetLodFar(float value) {
    unk_14 = value;
}

void spdApical::SetLodFadeStart(float value) {
    unk_18 = value;
}

void spdApical::SetLodFadeEnd(float value) {
    unk_1C = value;
}

// ── rage::fragDrawable ────────────────────────────────────────────────────────

/**
 * fragDrawable::ProcessGeometry
 * @ 0x820F1C00 | size: 0x17c
 *
 * Original symbol: fragDrawable_1C00_fw
 * Subsystem: RAGE Graphics / Fragment Drawable
 *
 * Iterates through drawable geometry and processes each one based on a filter criterion.
 * Calls virtual method slot 4 on each geometry object that matches the filter type.
 * 
 * Parameters:
 *   geometryContainer - Object containing geometry array at offset +8
 *   param1 - Parameter passed to geometry virtual method
 *   param2 - Parameter passed to geometry virtual method
 *   filterType - Type filter for geometry processing (extracted from flags bits 27-31)
 *   param3 - Additional parameter passed to geometry virtual method
 */
void fragDrawable::ProcessGeometry(void* geometryContainer, void* param1, void* param2,
                                   uint32_t filterType, void* param3) {
    if (m_geometryCount <= 0) {
        return;
    }
    
    // Global state pointers (SDA-relative globals)
    extern uint32_t* g_iccProfilePtr;      // @ 0x825EB1D0 (r25 + -20016)
    extern void* g_currentGeometry;        // @ 0x82606350 (r26 + 25424)
    
    uint32_t* statePtr = g_iccProfilePtr;
    void* currentGeom = g_currentGeometry;
    
    // Get geometry array from container
    void** geometryArray = (void**)((uint8_t*)geometryContainer + 8);
    
    for (uint16_t i = 0; i < m_geometryCount; i++) {
        void* geom = nullptr;
        uint16_t flags = 0;
        
        // Determine geometry object and its flags
        if (currentGeom != nullptr) {
            geom = currentGeom;
            flags = *(uint16_t*)((uint8_t*)geom + 4);
            
            // Check if bit 0 is set (active flag)
            bool isActive = (flags & 0x1) != 0;
            if (!isActive) {
                // Extract type from flags (bits 27-31 after rotation)
                uint32_t geomType = (flags >> 5) & 0x1F;
                
                // Check if type matches filter
                if (geomType != filterType) {
                    continue;
                }
            }
        } else {
            // Load geometry from array using index
            uint16_t geomIndex = m_pIndices[i];
            geom = geometryArray[geomIndex];
            flags = *(uint16_t*)((uint8_t*)geom + 4);
            
            // Extract type from flags
            uint32_t geomType = (flags >> 5) & 0x1F;
            
            // Check if type matches filter
            if (geomType != filterType) {
                continue;
            }
        }
        
        // Fast path: if state pointer is set, call helper function
        if (statePtr != nullptr) {
            fragDrawable_0AA0_2h(geom, this, i, param3);
            continue;
        }
        
        // Determine if this is the last geometry in a sequence
        bool isLast = false;
        
        if (currentGeom == nullptr) {
            // Check if next geometry has same ID
            if (i + 1 < m_geometryCount) {
                uint16_t nextIndex = m_pIndices[i + 1];
                void* nextGeom = geometryArray[nextIndex];
                
                uint16_t currentId = *(uint16_t*)((uint8_t*)geom + 6);
                uint16_t nextId = *(uint16_t*)((uint8_t*)nextGeom + 6);
                
                isLast = (currentId != nextId);
            } else {
                isLast = true;
            }
        } else {
            isLast = true;
        }
        
        // Determine final isLast flag
        bool finalIsLast = (i + 1 == m_geometryCount) || isLast;
        
        // Call virtual method at slot 4 (offset +16 in vtable)
        void** geometryVtable = *(void***)geom;
        typedef void (*GeomProcessFn)(void* geom, void* drawable, uint32_t index,
                                     void* param1, void* param2, void* param3,
                                     bool isLast);
        GeomProcessFn processFn = (GeomProcessFn)geometryVtable[4];
        processFn(geom, this, i, param1, param2, param3, finalIsLast);
        
        // Reload global state after virtual call
        currentGeom = g_currentGeometry;
        statePtr = g_iccProfilePtr;
    }
}

/* ═══════════════════════════════════════════════════════════════════════════
 * grmModelFactory::~grmModelFactory       [vtable slot 0]
 * @ 0x820F3C50 | size: 0x50 (80 bytes)
 *
 * Runs the static destructor on sm_DeclMap (stored at 0x820F3CA0, the
 * factory's global vertex-declaration registry), then scalar-frees self
 * on (r4 & 1).  Flag is folded into the host-side delete operator; the
 * body here only performs the member teardown.
 * ═══════════════════════════════════════════════════════════════════════════ */
grmModelFactory::~grmModelFactory() {
    grmModelFactory_sm_DeclMap_dtor(GuestAddress(this));
}

/* ═══════════════════════════════════════════════════════════════════════════
 * grmModelFactory::Dispatch5              [vtable slot 1]
 * @ 0x820F3D10 | size: 0x18 (24 bytes)
 *
 * Not actually a destructor — the recomp labelled it that way because it
 * sits in the "scalar dtor" slot, but the body is a pure argument-shuffle
 * thunk:
 *
 *     mr r3,r4; mr r4,r5; mr r5,r6; mr r6,r7; mr r7,r8
 *     b  0x820F1028              (rage_1028)
 *
 * I.e. drop the `this` pointer and tail-call the 5-arg free function
 * rage_1028 with (a,b,c,d,e) forwarded verbatim.
 * ═══════════════════════════════════════════════════════════════════════════ */
void grmModelFactory::Dispatch5(uint32_t a, uint32_t b, uint32_t c,
                                uint32_t d, uint32_t e) {
    rage_1028(a, b, c, d, e);
}

/* ═══════════════════════════════════════════════════════════════════════════
 * grmModelFactory::vfn_2                  [vtable slot 2]
 * @ 0x820F4CF0 | size: 0x48 (72 bytes)
 *
 * Advances a caller-owned cursor cell (r5 = uint32_t*) to the next chunk
 * inside the factory's block-allocated buffer:
 *
 *     chunk  = *cursor
 *     if (chunk == 0) return
 *     base   = *(uint32_t*)(chunkTable + 0x04)
 *     stride = *(uint32_t*)(chunkTable + 0x4C)   (twllei trap if zero)
 *     idx    = (chunk - base) / stride + 2       ( +2 skips 8-byte hdr )
 *     step   = *(uint32_t*)(chunkTable + idx*4)
 *     next   = chunk + step
 *     *cursor = next
 *     if (next != 0) ke_1ED8(next)               (post-advance hook)
 *
 * The +2 offset in the index expression is the RAGE convention for
 * skipping the 8-byte (vtable, base) header at the start of a factory
 * object's chunk-table.
 * ═══════════════════════════════════════════════════════════════════════════ */
void grmModelFactory::vfn_2(const void* chunkTable, uint32_t* cursor) {
    const uint32_t chunk = *cursor;
    if (chunk == 0) {
        return;
    }
    const uint32_t base   = *reinterpret_cast<const uint32_t*>(
        reinterpret_cast<const uint8_t*>(chunkTable) + 0x04);
    const uint32_t stride = *reinterpret_cast<const uint32_t*>(
        reinterpret_cast<const uint8_t*>(chunkTable) + 0x4C);
    if (stride == 0) {
        __builtin_trap();   // matches PPC `twllei r9,0`
    }
    const uint32_t idx_bytes = ((chunk - base) / stride + 2) << 2;
    const uint32_t step = *reinterpret_cast<const uint32_t*>(
        reinterpret_cast<const uint8_t*>(chunkTable) + idx_bytes);
    const uint32_t next = chunk + step;
    *cursor = next;
    if (next != 0) {
        ke_1ED8(next);
    }
}

/* ═══════════════════════════════════════════════════════════════════════════
 * grmSetup::vfn_2                         [vtable slot 2]
 * @ 0x82378448 | size: 0x04 (4 bytes)
 *
 * Minimal pass-through: unconditional `b 0x8215CFD0` (i.e. tail-call the
 * base-class grcSetup slot-2 implementation).  Exists only because the
 * derived vtable layout demands a unique function pointer per slot.
 * ═══════════════════════════════════════════════════════════════════════════ */
void grmSetup::vfn_2() {
    grcSetup_vfn_2_CFD0_1(GuestAddress(this));
}

} // namespace rage

namespace rage {

/* ═══════════════════════════════════════════════════════════════════════════
 * fragDrawable_41B8 @ 0x821241B8 | size: 0x68 (104 bytes)
 *
 * Compares two strings lexicographically.
 *
 * This function performs a signed byte-by-byte comparison of two null-terminated
 * strings, similar to strcmp but returns a boolean result.
 *
 * Parameters:
 *   pString1 - Pointer to first string (stored at offset +0 of first parameter)
 *   pString2 - Pointer to second string (stored at offset +0 of second parameter)
 *
 * Returns:
 *   1 (true) if string1 < string2 lexicographically
 *   0 (false) otherwise
 *
 * Algorithm:
 *   1. Load string pointers from offset +0 of each parameter
 *   2. Compare bytes while both are non-zero and equal
 *   3. When mismatch or null found, compare final bytes as signed chars
 *   4. Return 1 if first string's byte < second string's byte, else 0
 * ═══════════════════════════════════════════════════════════════════════════ */
uint8_t fragDrawable_41B8(void* pParam1, void* pParam2)
{
    /* Load string pointers from parameters */
    const char* str1 = *(const char**)pParam1;
    const char* str2 = *(const char**)pParam2;
    
    /* Compare strings byte-by-byte */
    while (*str1 != '\0' && *str1 == *str2) {
        str1++;
        str2++;
    }
    
    /* Compare final bytes as signed chars */
    int8_t byte1 = (int8_t)*str1;
    int8_t byte2 = (int8_t)*str2;
    
    /* Return 1 if str1 < str2, else 0 */
    return (byte1 < byte2) ? 1 : 0;
}

} // namespace rage
