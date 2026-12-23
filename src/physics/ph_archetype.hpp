/**
 * ph_archetype.hpp — physics archetypes: the bound, flags, mass and damping that
 * the instances of one object type share.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Include "ph_physics.hpp" for every physics class.
 *
 * The objects keep their original layout: vtable and pointer words are 32-bit
 * addresses. Virtual slots are listed next to the methods; calls through the
 * vtable use phGuestVCall.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace rage {

struct ResourceMap;
struct phArchetypeMgr;

enum phArchetypeType : int32_t {
    PH_ARCHETYPE_BASE = 0,
    PH_ARCHETYPE_PHYS = 1,
    PH_ARCHETYPE_DAMP = 2,
};

/** rage::phArchetypeBase, vtable @ 0x82059B40. */
struct phArchetypeBase {
    uint32_t m_pVtable;  // +0x00

    void* ScalarDestructor(uint32_t flags);  // [0] @ 0x822C9498
};

/** rage::phArchetype, vtable @ 0x82059B4C. */
struct phArchetype : phArchetypeBase {
    int32_t  m_type;           // +0x04  phArchetypeType
    uint32_t m_unk08;          // +0x08
    uint32_t m_pBound;         // +0x0C  counted reference
    uint32_t m_typeFlags;      // +0x10
    uint32_t m_includeFlags;   // +0x14
    uint16_t m_propertyFlags;  // +0x18
    uint16_t m_refCount;       // +0x1A

    static phArchetype* Construct(void* memory);              // @ 0x822C98B8
    static phArchetype* CreateOfType(void* tokenizer);        // @ 0x822C9750
    static phArchetype* Load(const char* name, void* bound);  // @ 0x822C9610

    void  Destruct();                                       // @ 0x822C99C8
    void* ScalarDestructor(uint32_t flags);                 // [0]  @ 0x822C9918
    static const char* GetTypeName();                       // [2]  @ 0x822C94E0
    void  Reset();                                          // [3]  @ 0x822C9968
    void  LoadData(void* tokenizer, void* bound);           // [4]  @ 0x822C9A28
    void  CopyFrom(const phArchetype* source);              // [5]  @ 0x822C9C18
    phArchetype* Clone() const;                             // [6]  @ 0x822C9CD0
    static float GetUnitMass();                             // [7], [8], [12] @ 0x822C94F0
    static const float* GetUnitInertia();                   // [9], [10] @ 0x822C9500
    static void CalcInvInertiaMatrix(const phArchetype* self, const float* matrix, float* out);  // [11] @ 0x822C9510

    void SetBound(void* bound);                             // @ 0x822C9E50
};
static_assert(sizeof(phArchetype) == 0x1C, "phArchetype");

struct ResourceMap;
/** Relocates a pointer in a resource and restores the archetype it leads to. @ 0x82243DA0 */
void phArchetype_PlacePointer(const ResourceMap& map, uint32_t& pointer);

/** rage::phArchetypePhys, vtable @ 0x82059B9C. */
struct phArchetypePhys : phArchetype {
    float    m_mass;              // +0x1C
    float    m_invMass;           // +0x20
    float    m_gravityFactor;     // +0x24
    uint32_t m_unk28[2];          // +0x28
    float    m_angInertia[4];     // +0x30
    float    m_invAngInertia[4];  // +0x40

    static phArchetypePhys* Construct(void* memory);        // @ 0x822C9EC0

    static const char* GetTypeName();                       // [2]  @ 0x822C9558
    void  Reset();                                          // [3]  @ 0x822C9F38
    void  LoadData(void* tokenizer, void* bound);           // [4]  @ 0x822C9F90
    void  CopyFrom(const phArchetype* source);              // [5]  @ 0x822CA288
    const float* GetInvAngInertia() const;                  // [10] @ 0x822C95F8
    void  CalcInvInertiaMatrix(const float* matrix, float* out) const;  // [11] @ 0x822CA278
    void  SetMass(float mass);                              // [13] @ 0x822C9568
    void  SetAngInertia(const float* angInertia);           // [14] @ 0x822CA238
    void  SetGravityFactor(float factor);                   // [15] @ 0x822C95F0
};
static_assert(sizeof(phArchetypePhys) == 0x50, "phArchetypePhys");

/** rage::phArchetypeDamp, vtable @ 0x82059BEC. */
struct phArchetypeDamp : phArchetypePhys {
    enum { kDampingTypeCount = 6 };  // linear C, V, V2, angular C, V, V2

    float    m_damping[kDampingTypeCount][4];       // +0x50
    uint8_t  m_dampingEnabled[kDampingTypeCount];   // +0xB0
    uint16_t m_unkB6[5];                            // +0xB6

    static phArchetypeDamp* Construct(void* memory);        // @ 0x822CA350
    bool  IsDampingEnabled(int type) const;                 // @ 0x8224E1B0

    static const char* GetTypeName();                       // [2] @ 0x822C9600
    void  Reset();                                          // [3] @ 0x822CA3D8
    void  LoadData(void* tokenizer, void* bound);           // [4] @ 0x822CA438
    void  CopyFrom(const phArchetype* source);              // [5] @ 0x822CA680
};
static_assert(sizeof(phArchetypeDamp) == 0xC0, "phArchetypeDamp");

/** Constructor for an archetype of any type in a resource. The map is not used. @ 0x822CA700 */
void phArchetype_ResourceConstruct(const ResourceMap* map, phArchetype* archetype);

/** rage::phArchetypeMgr, vtable @ 0x82059F18 — archetypes by name. */
struct phArchetypeMgr {
    struct Entry {
        uint32_t m_pName;       // +0x0  owned copy
        uint32_t m_pArchetype;  // +0x4  0 when the entry is free
    };

    uint32_t    m_pVtable;   // +0x00
    uint32_t    m_pEntries;  // +0x04  Entry[]
    uint32_t    m_pNameMap;  // +0x08  hash map from name to Entry*
    int32_t     m_capacity;  // +0x0C
    phArchetype m_default;   // +0x10  stands for bounds that failed to load

    static phArchetypeMgr* Create();                                                     // @ 0x822DD600
    phArchetypeMgr* ScalarDestructor(uint32_t flags);                                    // [0] @ 0x822DD6E8
    void         Init(int capacity);                                                     // @ 0x822DD750
    void         Clear();                                                                // @ 0x822DD870
    phArchetype* Get(const char* name);                                                  // @ 0x822DDA88
    phArchetype* LoadOrCreate(void* bound, const char* name, float density, int type);   // @ 0x822DDB90
    phArchetype* AddWithUniqueName(phArchetype* archetype, const char* name);            // @ 0x822DDC90
    Entry*       AllocateEntry(const char* name);                                        // @ 0x822DDD28
    bool         Remove(int index);                                                      // @ 0x822DDE78
    phArchetype* Add(phArchetype* archetype, const char* name);                          // @ 0x822DE010
    void         SetMassFromBound(phArchetype* archetype, const void* bound, float density);  // @ 0x822DE088
};
static_assert(sizeof(phArchetypeMgr) == 0x2C, "phArchetypeMgr");

} // namespace rage
