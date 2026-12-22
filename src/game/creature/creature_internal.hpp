/**
 * creature_internal.hpp - declarations shared by the files in src/game/creature
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Pointers in these structs are native; offsets in comments are those of the
 * original 32-bit layout.
 */
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

struct pongCreature;

extern "C" void nop_8240E6D0(const char* format, ...);  // @ 0x8240E6D0, empty in the retail build
extern "C" void rage_free(void* ptr);                       // @ 0x820C00C0

extern uint8_t g_phBoundRefCounting;                   // @ 0x826064E1
extern "C" const float g_identityMatrixRef[16];         // @ 0x825CB800
extern "C" float g_hitVectorFlip[4];                    // @ 0x82606750, zero; a vector is flipped as g_hitVectorFlip - v

/** Stores a vtable by its address in the original image. */
inline void SetVtable(void* object, uint32_t vtable) {
    *(void***)object = (void**)(uintptr_t)vtable;
}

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

/**
 * Moves an address inside a loaded resource to where its block ended up.
 *
 * The table holds the original start address in word 1, one displacement per
 * block from word 2, and the block size in word 19 (+0x4C).
 */
inline uint32_t RelocateAddress(uint32_t address, const uint32_t* relocation) {
    const uint32_t block = (address - relocation[1]) / relocation[19];
    return address + relocation[block + 2];
}

/** An object registered with a player in the match; only the flag set by a teleport is known. */
struct MatchPlayerPart {
    uint8_t m_pad00[0x3E];   // +0x00
    uint8_t m_wasTeleported;  // +0x3E
};

struct MatchPlayerPartB {
    uint8_t m_pad00[0xA4];   // +0x00
    uint8_t m_wasTeleported;  // +0xA4
};

struct MatchPlayerProp;  // see pong_creature.cpp

struct MatchPlayer {
    uint8_t           m_pad0000[0x1D0];   // +0x0000
    int32_t           m_index;            // +0x01D0
    uint8_t           m_pad01D4[0x162C];  // +0x01D4
    MatchPlayerProp*  m_unk1800;          // +0x1800
    uint8_t           m_pad1804[0x10];    // +0x1804
    MatchPlayerPart** m_parts;            // +0x1814
    uint16_t          m_partCount;        // +0x1818
    uint8_t           m_pad181A[2];       // +0x181A
    MatchPlayerPartB* m_unk181C;          // +0x181C
    uint8_t           m_pad1820[0x68];    // +0x1820
    int32_t           m_unk1888;          // +0x1888  1 or 2 while the creature hurries
};

/** Players of the running match. @ *0x82606430 */
struct MatchPlayerTable {
    uint8_t      m_pad00[0x74];  // +0x00
    MatchPlayer* m_players[4];   // +0x74
    int32_t      m_slots[4];     // +0x84  index into m_players, per player index

    MatchPlayer* GetPlayer(uint32_t playerIndex) const { return m_players[m_slots[playerIndex]]; }
};

/** Reference counting of rage::phArchetype: +0x1A holds the count. */
struct phArchetypeRef {
    void**   m_vtable;     // +0x00
    uint8_t  m_pad04[8];   // +0x04
    void*    m_bound;      // +0x0C
    uint8_t  m_pad10[4];   // +0x10
    uint32_t m_flags;      // +0x14
    uint8_t  m_pad18[2];   // +0x18
    uint16_t m_refCount;   // +0x1A
};

/**
 * Drops one reference. At zero the object is deleted, or only told through
 * slot 3 when destroy is false. Returns the references left. @ 0x822C9D98
 */
int phArchetype_Release(phArchetypeRef* archetype, bool destroy);

/** Puts a creature somewhere, now or at its next update. @ 0x820C7CE8 */
void pongCreature_7CE8_g(pongCreature* creature, const char* caller, const float* matrix,
                         bool resetSimulated, bool immediate, bool skipInstance);

/** Puts a creature somewhere now. @ 0x820C7A28 */
void pongCreature_Teleport(pongCreature* creature, const float* matrix, bool resetSimulated,
                           bool notify, bool skipInstance);
