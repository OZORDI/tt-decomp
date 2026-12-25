/**
 * creature_internal.hpp - declarations shared by the files in src/game/creature
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Pointers in these structs are native; offsets in comments are those of the
 * original 32-bit layout.
 */
#pragma once

#include <cstddef>
#include "game/data/player_slots.hpp"
#include "rage/misc/rage_cm_types.hpp"
#include <cstdint>
#include <cstring>

struct pongCreature;
struct pongPlayer;

extern "C" void rage_DebugLog(const char* format, ...);  // @ 0x8240E6D0, empty in the retail build
extern "C" void rage_free(void* ptr);                       // @ 0x820C00C0

extern uint8_t g_phBoundRefCounting;                   // @ 0x826064E1

/** Deletes an object through vtable slot 0 (the original's deleting destructor). */
inline void DeleteObject(void* object) {
    if (object) {
        void** vtable = *(void***)object;
        ((void (*)(void*, int))vtable[0])(object, 1);
    }
}

/** Calls a virtual method that takes nothing but the object. */
inline void CallSlot(void* object, int slot) {
    void** vtable = *(void***)object;
    ((void (*)(void*))vtable[slot])(object);
}

/** A player of the running match, null when there is none. */
inline pongPlayer* GetMatchPlayer(uint32_t playerIndex) {
    return reinterpret_cast<pongPlayer*>(plrPlayerMgr::GetPlayer(static_cast<int>(playerIndex)));
}

/** Puts a creature somewhere, now or at its next update. @ 0x820C7CE8 */
void pongCreature_RequestTeleport(pongCreature* creature, const char* caller, const float* matrix,
                                  bool resetSimulated, bool immediate, bool skipInstance);

/** Puts a creature somewhere now. @ 0x820C7A28 */
void pongCreature_Teleport(pongCreature* creature, const float* matrix, bool resetSimulated,
                           bool notify, bool skipInstance);
