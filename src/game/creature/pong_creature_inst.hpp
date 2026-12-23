/**
 * pong_creature_inst.hpp - pongCreatureInst, the physics instance of a creature
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * pongCreatureInst (vtable @ 0x82027DAC) derives from rage::fragInst, which
 * derives from rage::phInst. The methods here are called through the vtable;
 * the slot number is given with each. Slots 6, 8, 11, 26, 28, 34-36, 41-43,
 * 46-48, 53 and 56 have not been decompiled.
 */
#pragma once

#include "creature_internal.hpp"
#include "rage/data/resource_map.hpp"

struct AnimSkeleton;
struct fragType;
namespace rage {
struct phContact;
struct phImpact;
struct phImpactList;
}  // namespace rage

/** The object at +0x54 of rage::fragInst; its purpose is not confirmed. */
struct FragCacheEntry {
    uint8_t m_pad00[0x0C];  // +0x00
    void*   m_unk0C;        // +0x0C
    uint8_t m_pad10[0x1D4];  // +0x10
    AnimSkeleton* m_skeleton;  // +0x1E4  receives the creature's pose
};

/** The object at +0x94 of rage::fragInst; only its type is read here. */
struct FragInstExtra {
    uint8_t   m_pad00[0x18];  // +0x00
    fragType* m_type;         // +0x18
};

struct pongCreatureInst {
    void**          m_vtable;         // +0x00
    phArchetypeRef* m_archetype;      // +0x04
    uint16_t        m_levelIndex;     // +0x08  0xFFFF while not in the physics level
    uint8_t         m_pad0A[6];       // +0x0A
    float           m_matrix[16];     // +0x10  row 3 (+0x40) is the position
    uint32_t        m_flags;          // +0x50
    FragCacheEntry* m_cacheEntry;     // +0x54
    void*           m_unk58;          // +0x58
    void*           m_unk5C;          // +0x5C
    uint8_t         m_pad60[0x10];    // +0x60
    float           m_unk70[3];       // +0x70
    uint8_t         m_pad7C[4];       // +0x7C
    float           m_unk80;          // +0x80
    uint8_t         m_pad84[0x0C];    // +0x84
    fragType*       m_type;           // +0x90
    FragInstExtra*  m_extra;          // +0x94  its type is used instead of m_type when set
    uint8_t         m_pad98[8];       // +0x98
    uint32_t        m_unkA0;          // +0xA0
    uint8_t         m_padA4[0x1C];    // +0xA4
    uint32_t        m_unkC0;          // +0xC0  handed to the fragment manager on destruction
    uint8_t         m_padC4[0x0C];    // +0xC4
    pongCreature*   m_creature;       // +0xD0
    uint8_t         m_padD4[0x0C];    // +0xD4
    float           m_unkE0[16];      // +0xE0  matrix, see SetSubObjectTransform
    uint8_t         m_unk120;         // +0x120  the creature only finishes its update when this is set
    uint8_t         m_pad121[3];      // +0x121
    void*           m_unk124;         // +0x124  array of objects with a count 16 bytes before it
    uint16_t        m_unk128;         // +0x128
    uint16_t        m_unk12A;         // +0x12A  array capacity

    /** Finishes an instance that was loaded as a resource. @ 0x820C9090 */
    void Restore(const rage::ResourceMap& map);

    pongCreatureInst* Destroy(int flags);              // [0] @ 0x820C8EE0
    int GetType() const { return 3; }                  // [1] @ 0x8210CC40
    float* GetEmbeddedObject() { return m_unkE0; }     // [2] @ 0x820C8ED8
    void SetSubObjectTransform(const float* matrix);   // [3] @ 0x820C8E98
    void ClearBoundingVector(float* outVector) const;  // [4] @ 0x822C90F8
    void UpdateBoundsWithDefaults(void* arg);          // [9] @ 0x822C90B0
    void ForwardToSlot15();                            // [10] @ 0x822C90A0
    void ForwardToSlot10(void* arg1, void* arg2, void* arg3);  // [14] @ 0x822C90E0
    int GetDefaultIndex() const { return -1; }         // [19] @ 0x824FF7C8
    bool RefreshCacheEntry();                          // [22] @ 0x8211DDB8
    /** A creature never gets a collider, see fragInst_PrepareForActivation. [30] @ 0x820C8F80 */
    int PrepareForActivation(uint32_t* outCollider, const rage::phImpactList* impacts, const rage::phImpact* impact,
                             const rage::phContact* contacts);
    void ClearMatrix(float* outMatrix) const;          // [31] @ 0x822C9200
    int CountChildBounds() const;                      // [37] @ 0x822C92D8
    float* GetChildMatrix(int index) const;            // [38] @ 0x822C9318

    /** Type of the instance, see m_extra. */
    const fragType* GetFragType() const { return m_extra ? m_extra->m_type : m_type; }

    void Detach();                                     // @ 0x8211D470
};

/**
 * Cursor used by slot 26, over records that each name two instances. They are
 * held either as pointers or as an array of 0xB0-byte records. The names here
 * describe what the code does; the original ones are not known.
 */
struct ContactIterator {
    uint32_t m_entries;    // +0x00  guest address of a pointer array, or 0
    uint32_t m_records;    // +0x04  guest address of the records, used when m_entries is 0
    uint32_t m_instance;   // +0x08  guest address of the instance being looked at
    int32_t  m_index;      // +0x0C
    int32_t  m_count;      // +0x10

    bool IsAtEnd() const;                              // @ 0x8211CF90
    uint32_t GetOtherInstance() const;                 // @ 0x8211CFB0
    float GetWeight() const;                           // @ 0x8211D010
};

/** Doubly linked list whose links are inside the nodes. */
struct FragNode {
    uint8_t   m_pad000[0x1C0];  // +0x000
    FragNode* m_prev;           // +0x1C0
    FragNode* m_next;           // +0x1C4
};

struct FragList {
    FragNode* m_head;   // +0x00
    FragNode* m_tail;   // +0x04
    int32_t   m_count;  // +0x08

    void PushFront(FragNode* node);                    // @ 0x821267E8
};

/** Replaces the archetype of an instance. @ 0x822C9030 */
void phInst_SetArchetype(void* instance, void* archetype);

/** Calls virtual slot 11, 12, 13 or 14 of an object. @ 0x8211CC48, 0x8211CC58, 0x8211CC68, 0x8211CC78 */
void pongCreatureInst_CC48_p42(void* object);
void pongCreatureInst_CC58_p42(void* object);
void pongCreatureInst_CC68_p42(void* object);
void pongCreatureInst_CC78_p33(void* object);

/** Removes the first match from a pointer array and closes the gap. @ 0x822C9420 */
void pongCreatureInst_9420_h(void** array, const void* element, int32_t* count);

/** True while a network session object exists. @ 0x8211C9C8 */
bool pongCreatureInst_C9C8_w();

/** Reads one bone matrix, calculating it if the skeleton keeps none. @ 0x821183B0 */
void pongCreatureInst_83B0(const AnimSkeleton* skeleton, int boneIndex, float* matrix);
