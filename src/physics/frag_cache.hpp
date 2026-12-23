/**
 * frag_cache.hpp — what breakable objects (rage::fragInst) need while they are
 * in motion: an own archetype and bound, joints, damage per child.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * There is a fixed number of entries. An instance that needs one gets a free
 * entry or takes over that of an instance that is not in view.
 *
 * The image has no names for these classes; those here are inferred.
 */
#pragma once

#include "ph_archetype.hpp"
#include "ph_bound_layout.hpp"

namespace rage {

struct fragCacheEntry;

/** The part of rage::fragInst [vtable @ 0x82032D2C] that is used here. */
struct fragInstLayout {
    enum Flags : uint32_t { kRemovedWithCacheEntry = 1 << 2 };

    uint32_t m_pVtable;       // +0x00
    uint32_t m_pArchetype;    // +0x04  counted reference
    uint16_t m_levelIndex;    // +0x08  0xFFFF while not in the level
    uint8_t  m_unk0A[0x46];   // +0x0A
    uint32_t m_flags;         // +0x50
    uint32_t m_pCacheEntry;   // +0x54
    uint8_t  m_unk58[0x18];   // +0x58
    phVec4   m_viewCentre;    // +0x70  sphere that is compared with the view
    float    m_viewRadius;    // +0x80
    uint8_t  m_unk84[0x0C];   // +0x84
    uint32_t m_pType;         // +0x90  fragType
    uint32_t m_pTypeHolder;   // +0x94  if set, the type at its +0x18 counts instead
    uint8_t  m_unk98[0x38];   // +0x98
};
static_assert(sizeof(fragInstLayout) == 0xD0, "fragInstLayout");

/** A list that is linked in both directions. Entry has GetLinks(). */
template <class Entry> struct fragList {
    uint32_t m_pLast;   // +0x00
    uint32_t m_pFirst;  // +0x04
    uint32_t m_count;   // +0x08

    void InsertAfterLast(Entry* entry);
    void InsertBeforeFirst(Entry* entry);
    /** Returns the entry that came before. */
    Entry* Remove(Entry* entry);
};

struct fragListLinks {
    uint32_t m_pNext;      // +0x00
    uint32_t m_pPrevious;  // +0x04
};

/** Memory for nodes of one size. */
struct fragNodePool {
    uint8_t  m_unk00[6];   // +0x00
    uint16_t m_freeCount;  // +0x06
    uint32_t m_unk08;      // +0x08
    uint32_t m_pFirstFree; // +0x0C  fragCacheNode
};

/** What the nodes of an entry are for is not known; here they are only given back. */
struct fragCacheNode {
    uint32_t      m_pNextFree;  // +0x00
    uint32_t      m_unk04;      // +0x04
    uint32_t      m_pPool;      // +0x08  fragNodePool
    fragListLinks m_links;      // +0x0C

    fragListLinks* GetLinks() { return &m_links; }
};

struct fragCacheEntry {
    fragList<fragCacheNode> m_nodes;       // +0x000
    uint32_t        m_lastFrame;           // +0x00C  in which it was given out
    uint32_t        m_unk010;              // +0x010
    uint8_t         m_unk014[0x0C];        // +0x014
    phArchetypeDamp m_archetype;           // +0x020
    fragInstLayout  m_ownInst;             // +0x0E0  for parts that have broken off
    uint32_t        m_pBound;              // +0x1B0  phBoundComposite
    uint32_t        m_pInst;               // +0x1B4  the user, fragInst; can be m_ownInst
    uint8_t         m_unk1B8[8];           // +0x1B8
    fragListLinks   m_links;               // +0x1C0  in the cache
    uint32_t        m_pDamageHealth;       // +0x1C8  float per child, not above 0 when damaged
    uint32_t        m_unk1CC;              // +0x1CC
    uint32_t        m_pMissingChildren;    // +0x1D0  uint32_t**, a bit per child
    uint8_t         m_unk1D4[0x10];        // +0x1D4
    uint32_t        m_pSkeleton;           // +0x1E4  AnimSkeleton
    uint8_t         m_unk1E8[8];           // +0x1E8
    uint32_t        m_pConstraints[3];     // +0x1F0  phPointConstraint
    uint32_t        m_pEventPlayers;       // +0x1FC  phEventPlayer* per child
    uint32_t        m_pUpdateObject;       // +0x200  registered with the simulator
    uint8_t         m_unk204[0x0C];        // +0x204

    static fragCacheEntry* Construct(void* memory);  // @ 0x82126F60

    fragListLinks* GetLinks() { return &m_links; }

    /** Takes everything away from the instance that uses the entry. @ 0x82127808 */
    void Release();

    /** Gives the archetype this mass, and the inertia of the children that are left. @ 0x821270F0 */
    void SetMass(float mass);

    /** Whether more than one child is on a bone that can turn. @ 0x82127C48 */
    bool HasTurningChildren() const;
};
static_assert(sizeof(fragCacheEntry) == 0x210, "fragCacheEntry");

/** Finds what belongs to a key; open hashing. */
struct fragCacheMap {
    struct Node {
        uint32_t m_key;    // +0x00
        uint16_t m_unk04;  // +0x04
        uint32_t m_pNext;  // +0x08
    };

    uint32_t m_slotCount;   // +0x00  a power of two
    uint32_t m_count;       // +0x04
    uint32_t m_pSlots;      // +0x08  Node*[]
    uint32_t m_pFirstFree;  // +0x0C
    uint32_t m_pNodes;      // +0x10

    void Init(uint32_t capacity);  // @ 0x82126648
};

struct fragCache {
    uint32_t m_capacity;                 // +0x00
    uint32_t m_usedCount;                // +0x04  these come first in the list
    uint32_t m_frame;                    // +0x08
    fragList<fragCacheEntry> m_entries;  // +0x0C
    uint32_t m_pEntries;                 // +0x18  fragCacheEntry[]
    uint32_t m_pMap;                     // +0x1C  fragCacheMap

    /** Makes the entries; m_capacity has to be set. @ 0x82126148 */
    void Init();

    /** Above 0 if Acquire can give an entry; not the exact number then. @ 0x82126320 */
    int CountAvailable() const;

    /** Null if all entries are in use by instances that have to keep them. @ 0x821263B8 */
    fragCacheEntry* Acquire();
};
static_assert(sizeof(fragCache) == 0x20, "fragCache");

/** The mass of the children that are left. @ 0x82127340 */
float fragDamage_GetMass(const void* unused, const void* type, const uint32_t* damage);

/**
 * Sets the bits of a group, of its children and of all groups in it, except for
 * the group `without`. @ 0x82126FF8
 */
void fragType_CollectGroup(const void* unused, const void* type, uint16_t group, uint32_t* childBits,
                           uint32_t* groupBits, uint16_t without);

}  // namespace rage
