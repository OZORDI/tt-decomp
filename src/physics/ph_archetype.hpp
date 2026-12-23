/**
 * ph_archetype.hpp — physics archetypes: the bound, flags, mass and damping that
 * the instances of one object type share.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Include "ph_physics.hpp" for every physics class.
 *
 * Pointer fields are 32-bit addresses. The offsets are those of the original,
 * where the vtable pointer has four bytes too.
 */
#pragma once

#include "ph_bound_layout.hpp"
#include "ph_field_access.hpp"
#include "rage/data/dat_base.hpp"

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
    virtual ~phArchetypeBase() = default;                   // [0] @ 0x822C9498
};

/** rage::phArchetype, vtable @ 0x82059B4C. The base type stands for something that cannot move. */
struct phArchetype : phArchetypeBase {
    phArchetype();                                          // @ 0x822C98B8
    /** For an archetype in a resource. The other fields keep what the file gave them. Part of 0x82243DA0. */
    explicit phArchetype(const ResourceMap& map);
    ~phArchetype() override;                                // [0]  @ 0x822C9918, body @ 0x822C99C8

    /** A phArchetypeType. */
    virtual int32_t GetType() const { return PH_ARCHETYPE_BASE; }                  // [1]  @ 0x8210CAF8, shared code
    virtual const char* GetTypeName() const;                // [2]  @ 0x822C94E0
    virtual void  Reset();                                  // [3]  @ 0x822C9968
    virtual void  LoadData(void* tokenizer, void* bound);   // [4]  @ 0x822C9A28
    virtual void  CopyFrom(const phArchetype* source);      // [5]  @ 0x822C9C18
    virtual phArchetype* Clone() const;                     // [6]  @ 0x822C9CD0
    virtual float GetMass() const { return 1.0f; }          // [7]  @ 0x822C94F0, also [8] and [12]
    virtual float GetInvMass() const { return 1.0f; }       // [8]
    virtual const float* GetAngInertia() const;             // [9]  @ 0x822C9500, also [10]
    virtual const float* GetInvAngInertia() const;          // [10]
    virtual void  CalcInvInertiaMatrix(const float* matrix, float* out) const;     // [11] @ 0x822C9510
    virtual float GetGravityFactor() const { return 1.0f; }  // [12]
    virtual void  SetMass(float /*mass*/) {}                // [13] @ 0x8240E6D0, shared code, as the next two
    virtual void  SetAngInertia(const float* /*angInertia*/) {}                    // [14]
    virtual void  SetGravityFactor(float /*factor*/) {}     // [15]
    virtual bool  HasDamping() const { return false; }      // [16] @ 0x8210CAF8, shared code

    static phArchetype* CreateOfType(void* tokenizer);        // @ 0x822C9750
    static phArchetype* Load(const char* name, void* bound);  // @ 0x822C9610
    void SetBound(void* bound);                             // @ 0x822C9E50
    /** Drops one reference; the last one deletes the archetype or only resets it. Returns how many are left. */
    int  Release(bool destroy);                             // @ 0x822C9D98

    int32_t  m_type;           // +0x04  phArchetypeType
    uint32_t m_pName;          // +0x08  printed by phCollideInstances
    uint32_t m_pBound;         // +0x0C  counted reference
    uint32_t m_typeFlags;      // +0x10
    uint32_t m_includeFlags;   // +0x14
    uint16_t m_propertyFlags;  // +0x18
    uint16_t m_refCount;       // +0x1A
};
PH_CHECK_OFFSET32(phArchetype, m_pBound, 0x0C);
static_assert(sizeof(void*) != 4 || sizeof(phArchetype) == 0x1C, "phArchetype");

/** Relocates a pointer in a resource and restores the archetype it leads to. @ 0x82243DA0 */
void phArchetype_PlacePointer(const ResourceMap& map, uint32_t& pointer);

/** rage::phArchetypePhys, vtable @ 0x82059B9C. */
struct phArchetypePhys : phArchetype {
    phArchetypePhys();                                      // @ 0x822C9EC0
    explicit phArchetypePhys(const ResourceMap& map) : phArchetype(map) {}

    int32_t GetType() const override { return PH_ARCHETYPE_PHYS; }                 // [1]  @ 0x8210CBD0, shared code
    const char* GetTypeName() const override;               // [2]  @ 0x822C9558
    void  Reset() override;                                 // [3]  @ 0x822C9F38
    void  LoadData(void* tokenizer, void* bound) override;  // [4]  @ 0x822C9F90
    void  CopyFrom(const phArchetype* source) override;     // [5]  @ 0x822CA288
    float GetMass() const override { return m_mass; }       // [7]  @ 0x82162528
    float GetInvMass() const override { return m_invMass; }  // [8]  @ 0x82160768
    const float* GetAngInertia() const override { return m_angInertia; }           // [9]  @ 0x82380920
    const float* GetInvAngInertia() const override;         // [10] @ 0x822C95F8
    void  CalcInvInertiaMatrix(const float* matrix, float* out) const override;    // [11] @ 0x822CA278
    float GetGravityFactor() const override { return m_gravityFactor; }            // [12] @ 0x82162530
    void  SetMass(float mass) override;                     // [13] @ 0x822C9568
    void  SetAngInertia(const float* angInertia) override;  // [14] @ 0x822CA238
    void  SetGravityFactor(float factor) override;          // [15] @ 0x822C95F0

    float    m_mass;              // +0x1C
    float    m_invMass;           // +0x20
    float    m_gravityFactor;     // +0x24
    uint32_t m_unk28[2];          // +0x28
    float    m_angInertia[4];     // +0x30
    float    m_invAngInertia[4];  // +0x40
};
PH_CHECK_OFFSET32(phArchetypePhys, m_angInertia, 0x30);
static_assert(sizeof(void*) != 4 || sizeof(phArchetypePhys) == 0x50, "phArchetypePhys");

/** rage::phArchetypeDamp, vtable @ 0x82059BEC. */
struct phArchetypeDamp : phArchetypePhys {
    enum { kDampingTypeCount = 6 };  // linear C, V, V2, angular C, V, V2

    phArchetypeDamp();                                      // @ 0x822CA350
    explicit phArchetypeDamp(const ResourceMap& map) : phArchetypePhys(map) {}

    int32_t GetType() const override { return PH_ARCHETYPE_DAMP; }                 // [1]  @ 0x8210CC08, shared code
    const char* GetTypeName() const override;               // [2]  @ 0x822C9600
    void  Reset() override;                                 // [3]  @ 0x822CA3D8
    void  LoadData(void* tokenizer, void* bound) override;  // [4]  @ 0x822CA438
    void  CopyFrom(const phArchetype* source) override;     // [5]  @ 0x822CA680
    bool  HasDamping() const override { return true; }      // [16] @ 0x8210CBD0, shared code

    bool  IsDampingEnabled(int type) const;                 // @ 0x8224E1B0

    float    m_damping[kDampingTypeCount][4];       // +0x50
    uint8_t  m_dampingEnabled[kDampingTypeCount];   // +0xB0
    uint16_t m_unkB6[5];                            // +0xB6
};
PH_CHECK_OFFSET32(phArchetypeDamp, m_dampingEnabled, 0xB0);
static_assert(sizeof(void*) != 4 || sizeof(phArchetypeDamp) == 0xC0, "phArchetypeDamp");

/** Constructor for an archetype of any type in a resource. @ 0x822CA700 */
void phArchetype_ResourceConstruct(const ResourceMap& map, phArchetype* archetype);

/** Archetype of a phInst. */
inline phArchetype* phInst_GetArchetype(const void* instance) {
    return phGuestPtr<phArchetype>(FieldAt<uint32_t>(instance, 0x04));
}
/** Bound of the archetype of a phInst. */
inline phBoundLayout* phInst_GetBound(const void* instance) {
    return phGuestPtr<phBoundLayout>(phInst_GetArchetype(instance)->m_pBound);
}

/** rage::phArchetypeMgr, vtable @ 0x82059F18 — archetypes by name. */
struct phArchetypeMgr : datBase {
    struct Entry {
        uint32_t m_pName;       // +0x0  owned copy
        uint32_t m_pArchetype;  // +0x4  0 when the entry is free
    };

    phArchetypeMgr();
    ~phArchetypeMgr() override;                                                          // [0] @ 0x822DD6E8

    uint32_t    m_pEntries;  // +0x04  Entry[]
    uint32_t    m_pNameMap;  // +0x08  hash map from name to Entry*
    int32_t     m_capacity;  // +0x0C
    phArchetype m_default;   // +0x10  stands for bounds that failed to load

    static phArchetypeMgr* Create();                                                     // @ 0x822DD600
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
PH_CHECK_OFFSET32(phArchetypeMgr, m_default, 0x10);
static_assert(sizeof(void*) != 4 || sizeof(phArchetypeMgr) == 0x2C, "phArchetypeMgr");

} // namespace rage
