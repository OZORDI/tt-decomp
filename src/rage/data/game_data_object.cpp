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
extern void* parMember_LoadByName(void* registry, const char* name, void* type);  // @ 0x8234D6E8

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

/**
 * gdGameData_ReplaceLoadedProperty @ 0x821E8430 | size: 0x80 (vtable slot 3)
 *
 * Loads one of the four 0x7C-byte entries at +8 from the "TOURNEY" node. The
 * entry's virtual slot 0 returns the type to load; the entry's address is
 * then stored in the loaded node's record. Always returns 0.
 */
uint32_t gdGameData_ReplaceLoadedProperty(atSingleton* obj, void* registry, uint32_t slotIndex) {
    if (slotIndex <= 3) {
        void* entry = reinterpret_cast<uint8_t*>(obj) + slotIndex * 0x7C + 8;
        using GetTypeFn = void* (*)(void* self);
        void* type = GuestVirtual<GetTypeFn>(entry, 0)(entry);
        void* node = parMember_LoadByName(registry, "TOURNEY", type);
        void* record = GuestPointer(Field<uint32_t>(node, 4));
        Field<uint32_t>(record, 4) = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(entry));
    }
    return 0;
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
