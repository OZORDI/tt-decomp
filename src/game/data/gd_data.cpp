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
