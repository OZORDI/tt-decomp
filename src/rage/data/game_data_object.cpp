/**
 * game_data_object.cpp — gdGameData and methods found alongside it
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The slot numbers come from the exported symbols, which do not name the
 * class; only the destructor's vtable (0x8203CDF4) ties a method to one.
 */

#include "../memory/memory_internal.hpp"

extern void* g_pLevelDataManager;  // @ 0x8271A310

extern void gdGameData_EnumerateResources(void* gameData);    // @ 0x821DC0D8
extern void atSingleton_vfn_0_AA28_1(atSingleton* obj);       // @ 0x821CAA28

/** gdGameData_Destructor @ 0x821C7900 | size: 0x48 (vtable slot 0) — returns `obj`. */
void* gdGameData_Destructor(atSingleton* obj, int deleteFlag) {
    Field<uint32_t>(obj, 0) = 0x8203CDF4;
    if ((deleteFlag & 1) != 0) {
        rage_free(obj);
    }
    return obj;
}

/** gdGameData_LoadProperties @ 0x821C85D0 | size: 0x10 (vtable slot 2) — ignores `obj`. */
void gdGameData_LoadProperties(atSingleton* obj) {
    (void)obj;
    gdGameData_EnumerateResources(g_pLevelDataManager);
}

/** gdGameData_ClearLoadedFlag @ 0x821F0400 | size: 0x10 (vtable slot 4) */
void gdGameData_ClearLoadedFlag(atSingleton* obj) {
    Field<uint8_t>(obj, 8) = 0;
}

/** gdGameData_GetPropertyString @ 0x82229638 | size: 0x10 (vtable slot 15) */
const char* gdGameData_GetPropertyString() {
    return "shShell";  // @ 0x8204E918
}

/** atSingleton_GetDictionaryEntryCount @ 0x821E7170 | size: 0x10 */
uint16_t atSingleton_GetDictionaryEntryCount(atSingleton* obj) {
    void* container = GuestPointer(Field<uint32_t>(obj, 0x13C));
    return Field<uint16_t>(container, 0x14);
}

/**
 * atSingleton_DestructorThunk @ 0x821CAD48 | size: 0x8
 *
 * Enters the destructor through a base class placed 4 bytes into the object.
 */
void atSingleton_DestructorThunk(atSingleton* obj) {
    atSingleton_vfn_0_AA28_1(reinterpret_cast<atSingleton*>(reinterpret_cast<uint8_t*>(obj) - 4));
}
