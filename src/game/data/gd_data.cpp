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
extern "C" void sysMemAllocator_InitMainThread(void);          // @ 0x820C0038 - Main thread init

namespace rage {
    void  ReleaseSingleton(void* obj);               // @ 0x821A9420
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
                                           void* fieldPtr, const void* typeDesc,
                                           int flags);                        // @ 0x821A8F58

// Game data manager singleton
extern void* g_pCharDataMgr;            // @ 0x8271A2E4

// Serialization type descriptor for string fields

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
