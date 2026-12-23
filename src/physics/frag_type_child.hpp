/**
 * frag_type_child.hpp — the parts of a breakable object (rage::fragType): its
 * children, each with a drawable and a bound, and the groups they break off in.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * In a *.type file:
 *   group name {
 *       strength 100  ...
 *       child { pristineMass 5  bound { ... }  lodgroup { ... } }
 *       group name2 { ... }
 *   }
 */
#pragma once

#include "ph_bound_layout.hpp"
#include "rage/rmcore/rmc_type_file_parser.hpp"

struct grcResourceMap;

namespace rage {

/** rage::evtSet, 0x18 bytes [vtable @ 0x8204DA44]: what happens at one occasion. */
struct phEventSetLayout {
    uint32_t m_pVtable;    // +0x00
    uint32_t m_pEvents;    // +0x04  evtInstance**
    uint16_t m_count;      // +0x08
    uint16_t m_capacity;   // +0x0A
    uint32_t m_unk0C;      // +0x0C
    uint32_t m_unk10;      // +0x10
    uint32_t m_unk14;      // +0x14
};
static_assert(sizeof(phEventSetLayout) == 0x18, "phEventSetLayout");

/** An array of pointers to rage::atAny holders; each holder belongs to the array. */
struct phAnyArrayLayout {
    uint32_t m_pItems;     // +0x00  their number is in the word before them
    uint16_t m_count;      // +0x04
    uint16_t m_capacity;   // +0x06
};
static_assert(sizeof(phAnyArrayLayout) == 0x08, "phAnyArrayLayout");

/** Plays an event set and holds the parameters for its events. */
struct phEventPlayerLayout {
    enum State : int32_t { kForward = 0, kStill = 1, kBackward = 2 };

    phAnyArrayLayout m_parameters;    // +0x00
    uint32_t m_pParameterSource;      // +0x08  phAnyArrayLayout that m_parameters was copied from
    uint32_t m_pTimeline;             // +0x0C  used if there is no set
    uint32_t m_pSet;                  // +0x10  phEventSetLayout
    uint8_t  m_active[0xA0];          // +0x14  pairs of an event and its data
    int32_t  m_activeCount;           // +0xB4
    float    m_time;                  // +0xB8
    int32_t  m_state;                 // +0xBC
    int32_t  m_nextEvent;             // +0xC0
    uint32_t m_unkC4;                 // +0xC4
    uint8_t  m_isPlaying;             // +0xC8
    uint8_t  m_unkC9;                 // +0xC9
    uint8_t  m_unkCA;                 // +0xCA
    uint8_t  m_unkCB;                 // +0xCB
};
static_assert(sizeof(phEventPlayerLayout) == 0xCC, "phEventPlayerLayout");

/** The part of rage::fragDrawable [vtable @ 0x82033094] that is used here. */
struct fragDrawableLayout {
    uint32_t m_pVtable;              // +0x000
    uint32_t m_pShaders;             // +0x004  grmShaderGroup, shared by all parts
    uint32_t m_pSkeletonData;        // +0x008
    uint8_t  m_unk00C[0xB4];         // +0x00C
    phMat44  m_boundMatrix;          // +0x0C0
    uint32_t m_pBound;               // +0x100
    uint32_t m_pExtraBounds;         // +0x104  phBound**
    uint32_t m_unk108;               // +0x108
    uint32_t m_pExtraBoundMatrices;  // +0x10C  phMat44*
    uint16_t m_extraBoundCount;      // +0x110
    uint8_t  m_unk112[0x1E];         // +0x112
};
static_assert(sizeof(fragDrawableLayout) == 0x130, "fragDrawableLayout");

/** rage::fragTypeChild [vtable @ 0x82033040] */
struct fragTypeChildLayout {
    enum Flags : uint8_t { kDisappearsWhenDead = 1 << 0 };

    uint32_t m_pVtable;                    // +0x000
    float    m_minDamageForce;             // +0x004
    float    m_damageHealth;               // +0x008
    float    m_latchBreak;                 // +0x00C
    uint8_t  m_unk010[0x80];               // +0x010
    float    m_pristineMass;               // +0x090  below 0 = from the volume of the bound
    float    m_damagedMass;                // +0x094
    uint8_t  m_groupIndex;                 // +0x098
    uint8_t  m_flags;                      // +0x099
    uint16_t m_boneIndex;                  // +0x09A
    uint32_t m_pDrawable;                  // +0x09C  fragDrawable
    uint32_t m_pDamagedDrawable;           // +0x0A0  fragDrawable; may be null
    uint32_t m_pContinuousEvents;          // +0x0A4  phEventSetLayout
    uint32_t m_pCollisionEvents;           // +0x0A8
    uint32_t m_pBreakEvents;               // +0x0AC
    phEventPlayerLayout m_collisionPlayer; // +0x0B0
    phEventPlayerLayout m_breakPlayer;     // +0x17C
    uint32_t m_unk248[2];                  // +0x248
};
static_assert(sizeof(fragTypeChildLayout) == 0x250, "fragTypeChildLayout");

/** rage::fragTypeGroup: children that stay together. */
struct fragTypeGroupLayout {
    static constexpr uint8_t kNone = 0xFF;

    float   m_strength;                     // +0x00
    float   m_forceTransmissionScaleUp;     // +0x04
    float   m_forceTransmissionScaleDown;   // +0x08
    float   m_jointStiffness;               // +0x0C
    float   m_rotationSpeed;                // +0x10
    float   m_rotationStrength;             // +0x14
    uint8_t m_firstGroup;                   // +0x18  of the groups in this one; set even if there are none
    uint8_t m_parentGroup;                  // +0x19  kNone for a group of the object itself
    uint8_t m_firstChild;                   // +0x1A  kNone without children
    uint8_t m_childCount;                   // +0x1B
    uint8_t m_groupCount;                   // +0x1C  of the groups directly in this one
    char    m_name[39];                     // +0x1D
};
static_assert(sizeof(fragTypeGroupLayout) == 0x44, "fragTypeGroupLayout");

/** The part of rage::fragType [vtable @ 0x82032CA4] that is used here. */
struct fragTypeLayout {
    uint8_t  m_unk000[0xA4];       // +0x000
    uint32_t m_pCommonDrawable;    // +0x0A4  fragDrawable
    uint32_t m_pUnkChild;          // +0x0A8  fragTypeChild that is in no group
    uint32_t m_unk0AC;             // +0x0AC
    uint32_t m_pGroups;            // +0x0B0  fragTypeGroup**
    uint32_t m_pChildren;          // +0x0B4  fragTypeChild**
    uint32_t m_pArchetype;         // +0x0B8  of an instance in one piece
    uint32_t m_unk0BC;             // +0x0BC
    uint32_t m_pBound;             // +0x0C0  phBoundComposite
    uint32_t m_pPristineInertias;  // +0x0C4  phVec4 per child
    uint32_t m_pDamagedInertias;   // +0x0C8  phVec4 per child
    uint8_t  m_unk0CC[0xDE];       // +0x0CC
    uint8_t  m_groupCount;         // +0x1AA
    uint8_t  m_childCount;         // +0x1AB
    uint8_t  m_rootGroupCount;     // +0x1AC
};
static_assert(offsetof(fragTypeLayout, m_groupCount) == 0x1AA, "fragTypeLayout");

/** The arguments of the functions that rmcTypeFileParser calls, in the original layout. */
struct fragLoaderArguments {
    uint32_t m_pEntity;       // +0x00
    uint32_t m_pTokenizer;    // +0x04
};

// ── Events ──────────────────────────────────────────────────────────────────

void phAny_Assign(uint32_t* any, const uint32_t* from);                            // @ 0x82123FA8
void phEventPlayer_CopyParameters(phEventPlayerLayout* player, const phAnyArrayLayout* source);  // @ 0x82221C30
void phEventPlayer_SetEventSet(phEventPlayerLayout* player, phEventSetLayout* set);  // @ 0x82220E08
void phEventPlayer_ResourceConstruct(phEventPlayerLayout* player, const grcResourceMap* map);  // @ 0x82124080
void phEventSetPtr_ResourceConstruct(uint32_t* pointer);                           // @ 0x8211C9E8

// ── Children ────────────────────────────────────────────────────────────────

/** The second argument is not used. `boneIndex` is that of the group's bone. */
fragTypeChildLayout* fragTypeChild_Constructor(  // @ 0x82122D58
    fragTypeChildLayout* child, void* drawable, void* unused, float minDamageForce, float damageHealth,
    float latchBreak, float pristineMass, float damagedMass, uint8_t groupIndex, bool unused2, uint16_t boneIndex);
void* fragTypeChild_ResourceConstruct(fragTypeChildLayout* child, const grcResourceMap* map,  // @ 0x82122EC8
                                      void* shaders);
void  fragTypeChild_Destructor(fragTypeChildLayout* child);                        // @ 0x821231A0
void* fragTypeChild_Delete(fragTypeChildLayout* child, uint32_t flags);            // slot 0 @ 0x82122E78
float fragTypeChild_GetBoundMass(const void* unused, const fragDrawableLayout* drawable);  // @ 0x82123E78
fragTypeChildLayout* fragTypeChild_Load(void* tokenizer, void* shaders, uint8_t groupIndex,  // @ 0x82123760
                                        uint16_t boneIndex);
void  fragTypeChild_LoadDamaged(fragTypeChildLayout* child, void* tokenizer, void* shaders);  // @ 0x82123CC8

// ── Groups ──────────────────────────────────────────────────────────────────

/**
 * Loads a group with all that is in it and appends to the lists. A child belongs
 * to the bone with the name of the group. `skeletonData` may be null.
 */
void fragTypeGroup_Load(void* tokenizer, void* skeletonData, void* shaders, uint8_t* groupCount,  // @ 0x82121EF8
                        uint32_t* groups, uint8_t* childCount, uint32_t* children, uint8_t parentGroup);

/** Functions for the entities "child" and "group" of the section "fragments". */
void fragType_LoadChild(fragTypeLayout* type, const fragLoaderArguments* arguments);  // @ 0x82118DB8
void fragType_LoadGroup(fragTypeLayout* type, const fragLoaderArguments* arguments);  // @ 0x82118E00

} // namespace rage
