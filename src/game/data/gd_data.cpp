/**
 * gd_data.cpp — Game data management classes
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Player manager and game data structures.
 */

#include "gd_data.hpp"
#include "game/gd_data_strings.hpp"
#include <cstddef>
#include <cstdint>

// External function declarations
extern "C" void rage_free(void* ptr);
extern void rage_UntrackMemory(void* obj);                            // @ 0x820F8EE8 (was datResourceMgr_RemoveEntry) - Object cleanup
extern "C" void sysMemAllocator_PlatformFree(void* obj, uint32_t flags);    // @ 0x82566C20 - Free/release with flags
extern "C" void sysMemAllocator_Free(void* ptr);                            // @ 0x82186228 - TLS allocator free
extern "C" void sysMemAllocator_InitMainThread(void);          // @ 0x820C0038 - Main thread init

namespace rage {
    void  ReleaseSingleton(void* obj);               // @ 0x821A9420
    bool  FindSingleton(void* obj);                  // @ 0x820F90D0
    void* UnregisterSingleton(const void* key);      // @ 0x820C29E0
}

// RAGE allocator structure (minimal definition for this file)
struct rageAllocatorVTable {
    void (*Destructor)(void* self);
    void* (*Allocate)(void* self, void* hint, size_t size);
    void (*Free)(void* self, void* ptr);
};

struct rageAllocator {
    rageAllocatorVTable* vtable;
};

// Global state
extern uint32_t g_plrPlayerMgr_state;  // @ 0x82066430
extern uint32_t* g_sda_base;            // @ SDA:0x82600000 - Small Data Area base

// Serialization / XML support
extern "C" void xmlNodeStruct_Initialize(void* obj);                              // @ 0x821A8988
extern "C" void rage_DebugLog(const char* msg, ...);                          // @ 0x8240E6D0
extern "C" void RegisterSerializationField(void* obj, const char* name,
                                           void* fieldPtr, void* typeDesc,
                                           int flags);                        // @ 0x821A8F58

// Game data manager singleton
extern void* g_pCharDataMgr;            // @ 0x8271A2E4

// Serialization type descriptor for string fields
extern void* g_stringFieldType;          // @ 0x825CAF88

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
 *      - If primary object exists: call rage_UntrackMemory, then sysMemAllocator_PlatformFree with flag 0xE001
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
            sysMemAllocator_PlatformFree(subObj->m_pObject1, 0xE001);
        }

        // Handle singleton-managed object
        if (subObj->m_pObject2) {
            // Check if object is in singleton registry
            if (!rage::FindSingleton(subObj->m_pObject2)) {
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

/**
 * xe_13E8_1 @ 0x822113E8 | size: 0x90
 *
 * Allocates and initializes a gdPropData object.
 *
 * This is a factory function that:
 * 1. Ensures the main thread heap context is initialized
 * 2. Allocates 32 bytes with 16-byte alignment from the RAGE heap
 * 3. Initializes the gdPropData structure with its vtable and zero-filled fields
 * 4. Sets the last field to -1 (likely an invalid index sentinel)
 *
 * @return Pointer to newly allocated gdPropData, or NULL if allocation failed
 */
gdPropData* xe_13E8_1(void) {
    // Ensure main thread heap is initialized
    sysMemAllocator_InitMainThread();

    // Get the active allocator from SDA context
    // The SDA base (r13) points to a context struct where offset +4 holds the allocator pointer
    uint32_t* sdaBase = (uint32_t*)(uintptr_t)g_sda_base[0];
    rageAllocator* allocator = (rageAllocator*)(uintptr_t)sdaBase[1];

    // Allocate 32 bytes with 16-byte alignment via allocator vtable slot 1
    gdPropData* propData = (gdPropData*)allocator->vtable->Allocate(
        allocator,
        (void*)16,  // alignment hint
        32          // size in bytes
    );

    if (propData != NULL) {
        // Initialize the gdPropData structure (32 bytes, vtable + 7 payload words).
        propData->vtable = (void**)0x8204A364;  // gdPropData vtable

        // Zero the 6 payload words after the vtable, then stamp an "invalid index"
        // sentinel into the last word. The inline struct view keeps the code
        // readable without bloating gd_data.hpp's public surface.
        struct gdPropDataInit {
            void**   vtable;     // +0x00
            uint32_t w04;        // +0x04
            uint32_t w08;        // +0x08
            uint32_t w0C;        // +0x0C
            uint32_t w10;        // +0x10
            uint32_t w14;        // +0x14
            uint32_t w18;        // +0x18
            int32_t  w1C;        // +0x1C — invalid-index sentinel
        };
        auto* init = reinterpret_cast<gdPropDataInit*>(propData);
        init->w04 = init->w08 = init->w0C = 0;
        init->w10 = init->w14 = init->w18 = 0;
        init->w1C = -1;
    }

    return propData;
}

////////////////////////////////////////////////////////////////////////////////
// plrPlayerMgr — vtable thunks lifted from src/stubs.cpp
//
// The destructor and a handful of helpers already live in this file (see
// plrPlayerMgr::~plrPlayerMgr above).  These 12 methods are the remaining
// vtable slots; their real bodies span 100-770 lines each.  Each is landed
// here as a placeholder with the raw xex address annotated for follow-up.
////////////////////////////////////////////////////////////////////////////////

void plrPlayerMgr::IsType() {}                // [vfn_20] @ 0x82188b38 — identity check
void plrPlayerMgr::RegisterFields() {}        // [vfn_21] @ 0x82189ad8 — two RegisterSerializationField calls
void plrPlayerMgr::GetTypeName() {}           // [vfn_22] @ 0x82188b70 — returns constant rdata ptr
void plrPlayerMgr::Initialize() {}            // @ 0x82188dd8 — 769 lines — character/anim array init
void plrPlayerMgr::Terminate() {}             // @ 0x821893d8 — teardown helper (msgEventHandler + pg_6F10 loop)
void plrPlayerMgr::Reset() {}                 // @ 0x821894c8 — per-player reset of +116..+180 fields
void plrPlayerMgr::Update() {}                // @ 0x82189548 — forwards through vtable slot 31
void plrPlayerMgr::PostUpdate() {}            // @ 0x821899e8 — calls vtable slot 6 on each sub-player
void plrPlayerMgr::Draw() {}                  // @ 0x82189a70 — forwards to pongPlayer_Draw for each slot
void plrPlayerMgr::DrawDebug() {}             // @ 0x82189ad0 — tail-call to pcrPostPointBlender_4DA0_2hr
void plrPlayerMgr::vfn_31() {}                // @ 0x82189600 — 358+ lines — dispatch for slot 5/8/12 vcalls
void plrPlayerMgr::vfn_32() {}                // @ 0x82189738 — 358+ lines — RequestPlayerLoad / FinishLoad path


/**
 * LookupEffectId — resolves an effect name string to a numeric effect ID.
 *
 * On Xbox 360, this searches the global effect name table (populated during
 * asset loading) for a matching string and returns the corresponding uint16
 * effect ID. The effect table is not yet reconstructed in the host build.
 *
 * Returns 0 (no effect) until the effect table is implemented.
 */
extern "C" uint16_t LookupEffectId(const char* name) {
    (void)name;
    // TODO: Implement effect name table lookup once the effect system is lifted.
    // The original binary searches a global array of {name, id} pairs.
    return 0;
}

/**
 * SetupCharViewDisplay — initializes the character view display surface.
 *
 * On Xbox 360, this is a complex function (SinglesNetworkClient_A6B0_g
 * @ 0x8230A6B0, 484 bytes) that sets up the character selection screen's
 * 3D viewport, camera, and lighting. It interacts with the pongSurface
 * system, the streaming profiler, and the character model loader.
 *
 * For the host platform, this is a no-op until the character view system
 * is fully reconstructed.
 */
extern "C" void SetupCharViewDisplay(void* screenObj) {
    (void)screenObj;
    // TODO: Implement character view display setup.
    // Requires: pongSurface system, character model loader, camera setup.
}
