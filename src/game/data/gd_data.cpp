/**
 * gd_data.cpp — Game data management classes
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Player manager and game data structures.
 */

#include "gd_data.hpp"
#include "game/gd_data_strings.hpp"
#include "rage/resource_memory.hpp"
#include <cstddef>
#include <cstdint>

// External function declarations
extern "C" void rage_free(void* ptr);
extern "C" void XMemFreeDefault(void* obj, uint32_t flags);    // @ 0x82566C20 - Free/release with flags
extern "C" void sysMemAllocator_Free(void* ptr);                            // @ 0x82186228 - TLS allocator free

namespace rage {
    void  ReleaseSingleton(void* obj);               // @ 0x821A9420
}

// Global state
extern uint32_t g_plrPlayerMgr_state;  // @ 0x82066430

// Serialization / XML support
extern "C" void xmlNodeStruct_Initialize(void* obj);                              // @ 0x821A8988
extern "C" void rage_DebugLog(const char* msg, ...);                          // @ 0x8240E6D0
extern "C" void RegisterSerializationField(void* obj, const char* name,
                                           void* fieldPtr, const void* typeDesc,
                                           int flags);                        // @ 0x821A8F58

// Game data manager singleton
extern void* g_pCharDataMgr;            // @ 0x8271A2E4

// Serialization type descriptor for string fields

/**
 * plrPlayerMgr_ReleaseResourcePairs @ 0x8218B2E0 | size: 0x90
 *
 * Destroys sub-object array containing 2 sub-objects (24 bytes each).
 * Each sub-object has 2 pointers: primary object and singleton-managed object.
 * Processes in reverse order (sub-object 1, then sub-object 0).
 *
 * Sub-object structure (24 bytes):
 *   +0x00: Primary object pointer
 *   +0x10: Singleton-managed object pointer
 *
 * Algorithm:
 *   1. Start at base + 48 (end of array)
 *   2. Loop 2 times, moving back 24 bytes each iteration
 *   3. For each sub-object:
 *      - If primary object exists: call rage_UntrackMemory, then XMemFreeDefault with flags 0xE0010000
 *      - If singleton object exists and not in registry: free via allocator vtable slot 2
 */
void plrPlayerMgr_ReleaseResourcePairs(void* subObjectArrayBase) {
    struct SubObject {
        void* m_pObject1;       // +0x00
        uint32_t m_padding[3];  // +0x04
        void* m_pObject2;       // +0x10
        uint32_t m_padding2;    // +0x14
    };

    SubObject* subObjects = (SubObject*)subObjectArrayBase;

    // Process 2 sub-objects in reverse order
    for (int i = 1; i >= 0; i--) {
        SubObject* subObj = &subObjects[i];

        // Handle primary object
        if (subObj->m_pObject1) {
            rage_UntrackMemory(subObj->m_pObject1);
            XMemFreeDefault(subObj->m_pObject1, 0xE0010000);
        }

        // Handle singleton-managed object
        if (subObj->m_pObject2) {
            // Check if object is in singleton registry
            if (!rage_FreeResourceMemory(subObj->m_pObject2)) {
                // Not in singleton registry — free via the thread-local
                // rage::sysMemAllocator (vtable slot 2). The original PPC
                // code fetches the allocator from r13+0 → TLS[1] (+4),
                // then calls allocator->Free(ptr). sysMemAllocator_Free
                // already wraps this path through rage_free → free().
                sysMemAllocator_Free(subObj->m_pObject2);
            }
        }
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// plrPlayerMgr  [2 vtables @ 0x82039A24 and 0x82039AB0]
//
// Player manager with multiple inheritance.
// Contains 2 sub-objects at offset +20 (48 bytes total).
// ─────────────────────────────────────────────────────────────────────────────

/**
 * plrPlayerMgr::~plrPlayerMgr() @ 0x82188D40 | size: 0x98
 *
 * Destructor for player manager with multiple inheritance.
 *
 * Structure (verified via Python analysis):
 *   +0x00 (0):  Primary vtable @ 0x82039A24
 *   +0x10 (16): Secondary vtable @ 0x82039AB0
 *   +0x14 (20): Sub-object array (48 bytes, 2 objects × 24 bytes)
 *     Sub-object 0: +0x14 (20) - pointers at +20 and +36
 *     Sub-object 1: +0x2C (44) - pointers at +44 and +60
 *
 * Destructor sequence:
 *   1. Set initial vtables for destruction phase
 *   2. Clear global player manager state
 *   3. Destroy sub-objects via plrPlayerMgr_ReleaseResourcePairs (processes in reverse order)
 *   4. Restore base class vtables
 *   5. Call singleton cleanup
 *   6. Conditional free handled by caller based on flags
 */
plrPlayerMgr::~plrPlayerMgr() {
    // Set initial vtables for destruction phase
    vtable = (void**)0x82039A24;    // m_vtable1   // Primary vtable
    // m_vtable2 (secondary vtable at +16): 0x82039AB0   // Secondary vtable (at offset +16)

    // Clear global player manager state
    g_plrPlayerMgr_state = 0;  // @ 0x82066430

    // Destroy sub-objects in reverse order
    // Pass pointer to sub-object array base at offset +20
    plrPlayerMgr_ReleaseResourcePairs(&m_subObjects[0]);

    // Restore base class vtables after sub-object destruction
    m_vtable2 = (void**)0x82027B34;   // Base class vtable (secondary)
    m_vtable1 = (void**)0x8203338C;   // Base class vtable (primary)

    // Call singleton cleanup
    rage::ReleaseSingleton(this);

    // Note: Conditional free handled by caller
    // If (flags & 1), caller will invoke rage_free(this)
}


////////////////////////////////////////////////////////////////////////////////
// RAGE Serialization System
////////////////////////////////////////////////////////////////////////////////

/**
 * Overload kept for older callers. The function itself, 0x821A8F58, is in
 * src/rage/data/serialized_fields.cpp.
 */
void RegisterSerializedField(void* object, const char* name, void* field, const void* type, int flags);

void RegisterSerializedField(void* obj, const void* fieldKey, void* fieldPtr, const void* schemaDesc, uint32_t flags) {
    RegisterSerializedField(obj, static_cast<const char*>(fieldKey), fieldPtr, schemaDesc, static_cast<int>(flags));
}
