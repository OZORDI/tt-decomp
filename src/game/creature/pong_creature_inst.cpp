/**
 * pong_creature_inst.cpp - pongCreatureInst, the physics instance of a creature
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "pong_creature_inst.hpp"

#include "globals.h"
#include "rage/animation/anim_frame.hpp"
#include "rage/data/resource_map.hpp"

extern "C" float g_hitVectorFlip[4];                    // @ 0x82606750, zero; a vector is flipped as g_hitVectorFlip - v
extern void* g_creatureManager;   // @ 0x826063B8
extern void* g_networkStatePtr;   // @ 0x8271A36C

extern void phBound_Place(void* resource, void* bound);  // @ 0x8228DBC0
namespace rage {
struct fragInstLayout;
extern fragInstLayout* fragInst_PrepareForActivation(fragInstLayout* inst, uint32_t* outCollider,
                                                     const phImpactList* impacts, const phImpact* impact,
                                                     const phContact* contacts);  // @ 0x82120120
}  // namespace rage

extern "C" void pongCreatureInst_Cleanup(void* object);

namespace {

/** Vtables, by their address in the original image. */
constexpr uint32_t kDatBaseVtable = 0x820276C4;
constexpr uint32_t kPhInstVtable = 0x8205991C;
constexpr uint32_t kCreatureInstVtable = 0x82027DAC;
constexpr uint32_t kFragInstVtable = 0x82032D2C;
constexpr uint32_t kBoundStride = 0x100;  // of the array at m_unk124

/** The callback object at +0x35C of the fragment manager. */
struct AttachCallback {
    uint8_t m_pad00[0x0C];                                                   // +0x00
    uint32_t (*m_onAttach)(AttachCallback* self, pongCreatureInst* instance);  // +0x0C  returns m_unkC0
};

/** The callback object at +0x36C of the fragment manager. */
struct DetachCallback {
    uint8_t m_pad00[0x0C];                                   // +0x00
    void (*m_onDetach)(DetachCallback* self, uint32_t arg);  // +0x0C
};

struct FragManagerInfo {
    uint8_t m_pad00[8];  // +0x00
    void*   m_unk08;     // +0x08
};

struct FragManager {
    uint8_t          m_pad000[0x2F0];  // +0x000
    FragManagerInfo* m_unk2F0;         // +0x2F0
    uint8_t          m_pad2F4[0x68];   // +0x2F4
    AttachCallback   m_attach;         // +0x35C
    DetachCallback   m_detach;         // +0x36C
};

/** Children of the composite bound, as far as slots 37 and 38 read them. */
struct CompositeChildren {
    uint8_t  m_pad00[0x70];  // +0x00
    void**   m_children;     // +0x70
    uint8_t  m_pad74[4];     // +0x74
    float*   m_matrices;     // +0x78  4x4 each
    uint8_t  m_pad7C[4];     // +0x7C
    uint16_t m_maxChildren;  // +0x80
    uint16_t m_childCount;   // +0x82
};

}  // namespace

// ---------------------------------------------------------------------------
// Virtual methods
// ---------------------------------------------------------------------------

/** The resource constructor of rage::fragInst, which includes that of rage::phInst. @ 0x8211D3B8 | size: 0xB8 */
static void RestoreFragInst(pongCreatureInst* instance) {
    SetVtable(instance, kPhInstVtable);
    rage::RelocateOrClear(instance->m_archetype);

    SetVtable(instance, kFragInstVtable);
    instance->m_flags = 0;
    instance->m_cacheEntry = nullptr;
    rage::RelocateOrClear(instance->m_unk58);
    rage::RelocateOrClear(instance->m_unk5C);
    instance->m_unk58 = nullptr;
    instance->m_unk5C = nullptr;
    for (float& value : instance->m_unk70) {
        value = 0.0f;
    }
    instance->m_unk80 = 0.0f;
    rage::RelocateOrClear(instance->m_type);
    rage::RelocateOrClear(instance->m_extra);
    instance->m_unkA0 = 0;
    AttachCallback* callback = &((FragManager*)g_creatureManager)->m_attach;
    instance->m_unkC0 = callback->m_onAttach(callback, instance);
}

/** pongCreatureInst::Restore @ 0x820C9090 | size: 0xD8 (the resource constructor) */
void pongCreatureInst::Restore(const rage::ResourceMap& map) {
    RestoreFragInst(this);
    SetVtable(this, kCreatureInstVtable);
    rage::Relocate(m_unk124, map);
    for (int i = 0; i < m_unk128; ++i) {
        phBound_Place(const_cast<rage::ResourceMap*>(&map), (uint8_t*)m_unk124 + i * kBoundStride);
    }
    rage::Relocate(m_creature, map);
}

/** pongCreatureInst::Destroy @ 0x820C8EE0 | size: 0x9C [vtable slot 0] */
pongCreatureInst* pongCreatureInst::Destroy(int flags) {
    if (m_unk12A && m_unk124) {
        // The element count is stored 16 bytes before an array from new[].
        int32_t* header = (int32_t*)((uint8_t*)m_unk124 - 16);
        if (*header) {
            void** vtable = *(void***)m_unk124;
            ((void (*)(void*, int))vtable[0])(m_unk124, 3);
        } else {
            rage_free(header);
        }
    }

    Detach();
    if (flags & 1) {
        rage_free(this);
    }
    return this;
}

/** pongCreatureInst::SetSubObjectTransform @ 0x820C8E98 | size: 0x40 [vtable slot 3] */
void pongCreatureInst::SetSubObjectTransform(const float* matrix) {
    std::memcpy(m_unkE0, matrix, sizeof(m_unkE0));
}

/** pongCreatureInst::ClearBoundingVector @ 0x822C90F8 | size: 0x10 [vtable slot 4] */
void pongCreatureInst::ClearBoundingVector(float* outVector) const {
    std::memset(outVector, 0, 4 * sizeof(float));
}

/**
 * pongCreatureInst::UpdateBoundsWithDefaults @ 0x822C90B0 | size: 0x1C [vtable slot 9]
 *
 * Calls slot 10 with the position and two zero arguments.
 */
void pongCreatureInst::UpdateBoundsWithDefaults(void* arg) {
    ((void (*)(void*, void*, void*, void*, void*))m_vtable[10])(this, arg, &m_matrix[12], nullptr, nullptr);
}

/** pongCreatureInst::ForwardToSlot15 @ 0x822C90A0 | size: 0x10 [vtable slot 10] */
void pongCreatureInst::ForwardToSlot15() {
    CallSlot(this, 15);
}

/** pongCreatureInst::ForwardToSlot10 @ 0x822C90E0 | size: 0x14 [vtable slot 14] */
void pongCreatureInst::ForwardToSlot10(void* arg1, void* arg2, void* arg3) {
    ((void (*)(void*, void*, void*, void*, void*))m_vtable[10])(this, arg1, arg2, arg3, nullptr);
}

/**
 * pongCreatureInst::RefreshCacheEntry @ 0x8211DDB8 | size: 0x3C [vtable slot 22]
 *
 * Copies one pointer from the fragment manager into the cache entry, if the
 * instance has one. Always returns true.
 */
bool pongCreatureInst::RefreshCacheEntry() {
    if (m_cacheEntry) {
        m_cacheEntry->m_unk0C = ((const FragManager*)g_creatureManager)->m_unk2F0->m_unk08;
    }
    return true;
}

/**
 * pongCreatureInst::PrepareForActivation @ 0x820C8F80 | size: 0x24 [vtable slot 30]
 *
 * Runs the base class version but discards its result.
 */
int pongCreatureInst::PrepareForActivation(uint32_t* outCollider, const rage::phImpactList* impacts,
                                           const rage::phImpact* impact, const rage::phContact* contacts) {
    rage::fragInst_PrepareForActivation(reinterpret_cast<rage::fragInstLayout*>(this), outCollider, impacts, impact,
                                        contacts);
    return 0;
}

/** pongCreatureInst::ClearMatrix @ 0x822C9200 | size: 0x38 [vtable slot 31] */
void pongCreatureInst::ClearMatrix(float* outMatrix) const {
    for (int row = 0; row < 4; row++) {
        std::memcpy(outMatrix + 4 * row, g_hitVectorFlip, 4 * sizeof(float));  // the zero vector
    }
}

/** pongCreatureInst::CountChildBounds @ 0x822C92D8 | size: 0x40 [vtable slot 37] */
int pongCreatureInst::CountChildBounds() const {
    const CompositeChildren* bound = (const CompositeChildren*)m_archetype->m_bound;
    int count = 0;
    for (int i = 0; i < bound->m_childCount; i++) {
        if (bound->m_children[i]) {
            count++;
        }
    }
    return count;
}

/** pongCreatureInst::GetChildMatrix @ 0x822C9318 | size: 0x18 [vtable slot 38] */
float* pongCreatureInst::GetChildMatrix(int index) const {
    return ((const CompositeChildren*)m_archetype->m_bound)->m_matrices + 16 * index;
}

// ---------------------------------------------------------------------------
// Destruction and reference counting
// ---------------------------------------------------------------------------

/**
 * pongCreatureInst::Detach @ 0x8211D470 | size: 0x58
 *
 * The fragInst destructor: tells the fragment manager, then runs the phInst
 * destructor.
 */
void pongCreatureInst::Detach() {
    SetVtable(this, kFragInstVtable);
    DetachCallback* callback = &((FragManager*)g_creatureManager)->m_detach;
    callback->m_onDetach(callback, m_unkC0);
    pongCreatureInst_Cleanup(this);
}

/** pongCreatureInst_Cleanup @ 0x822C8FD0 | size: 0x5C (the phInst destructor) */
extern "C" void pongCreatureInst_Cleanup(void* object) {
    pongCreatureInst* instance = (pongCreatureInst*)object;
    SetVtable(instance, kPhInstVtable);
    if (instance->m_archetype) {
        phArchetype_Release(instance->m_archetype, true);
    }
    instance->m_archetype = nullptr;
    SetVtable(instance, kDatBaseVtable);
}

/** phInst_SetArchetype @ 0x822C9030 (was pongCreatureInst_9030_g) | size: 0x70 */
void phInst_SetArchetype(void* instance, void* archetype) {
    pongCreatureInst* inst = (pongCreatureInst*)instance;
    phArchetypeRef* next = (phArchetypeRef*)archetype;
    if (next && g_phBoundRefCounting) {
        next->m_refCount++;
    }
    if (inst->m_archetype) {
        phArchetype_Release(inst->m_archetype, true);
    }
    inst->m_archetype = next;
}

/** phArchetype_Release @ 0x822C9D98 (was util_9D98) | size: 0xB8 */
int phArchetype_Release(phArchetypeRef* archetype, bool destroy) {
    if (!g_phBoundRefCounting) {
        return 1;
    }
    archetype->m_refCount--;
    if (archetype->m_refCount) {
        return archetype->m_refCount;
    }
    if (destroy) {
        DeleteObject(archetype);
    } else {
        CallSlot(archetype, 3);
    }
    return 0;
}

// ---------------------------------------------------------------------------
// Helpers used by the instance methods that are not decompiled yet
// ---------------------------------------------------------------------------

/** ContactIterator::IsAtEnd @ 0x8211CF90 | size: 0x20 */
bool ContactIterator::IsAtEnd() const {
    return m_index >= m_count;
}

namespace {

/** Reads a word at a guest address. */
template <typename T>
T ReadGuest(uint32_t address) {
    return *(const T*)(uintptr_t)address;
}

constexpr uint32_t kContactRecordSize = 0xB0;

}  // namespace

/**
 * ContactIterator::GetOtherInstance @ 0x8211CFB0 | size: 0x60
 *
 * A record names two instances; returns the one the iterator is not for.
 */
uint32_t ContactIterator::GetOtherInstance() const {
    uint32_t pair;
    if (m_entries) {
        pair = ReadGuest<uint32_t>(m_entries + 4 * m_index) + 0x08;
    } else {
        pair = m_records + kContactRecordSize * m_index + 0xB0;
    }
    const uint32_t first = ReadGuest<uint32_t>(pair);
    return m_instance == first ? ReadGuest<uint32_t>(pair + 4) : first;
}

/** ContactIterator::GetWeight @ 0x8211D010 | size: 0x38 */
float ContactIterator::GetWeight() const {
    if (m_entries) {
        return ReadGuest<float>(ReadGuest<uint32_t>(m_entries + 4 * m_index) + 0x7C);
    }
    return ReadGuest<float>(m_records + kContactRecordSize * m_index + 0x60);
}

/** FragList::PushFront @ 0x821267E8 | size: 0x6C */
void FragList::PushFront(FragNode* node) {
    FragNode* oldHead = m_head;
    if (oldHead) {
        FragNode* previous = oldHead->m_prev;
        node->m_prev = previous;
        if (previous) {
            previous->m_next = node;
        } else {
            m_head = node;
        }
        oldHead->m_prev = node;
        node->m_next = oldHead;
    } else {
        m_head = node;
        m_tail = node;
        node->m_next = nullptr;
        node->m_prev = nullptr;
    }
    m_count++;
}

/** pongCreatureInst_CC48_p42 @ 0x8211CC48 | size: 0x10 */
void pongCreatureInst_CC48_p42(void* object) {
    CallSlot(object, 11);
}

/** pongCreatureInst_CC58_p42 @ 0x8211CC58 | size: 0x10 */
void pongCreatureInst_CC58_p42(void* object) {
    CallSlot(object, 12);
}

/** pongCreatureInst_CC68_p42 @ 0x8211CC68 | size: 0x10 */
void pongCreatureInst_CC68_p42(void* object) {
    CallSlot(object, 13);
}

/** pongCreatureInst_CC78_p33 @ 0x8211CC78 | size: 0x10 */
void pongCreatureInst_CC78_p33(void* object) {
    CallSlot(object, 14);
}

/** pongCreatureInst_9420_h @ 0x822C9420 | size: 0x74 */
void pongCreatureInst_9420_h(void** array, const void* element, int32_t* count) {
    for (int i = 0; i < *count; i++) {
        if (array[i] == element) {
            --*count;
            for (; i < *count; i++) {
                array[i] = array[i + 1];
            }
            return;
        }
    }
}

/** pongCreatureInst_C9C8_w @ 0x8211C9C8 | size: 0x20 */
bool pongCreatureInst_C9C8_w() {
    return g_networkStatePtr != nullptr;
}

/** pongCreatureInst_83B0 @ 0x821183B0 | size: 0x88 */
void pongCreatureInst_83B0(const AnimSkeleton* skeleton, int boneIndex, float* matrix) {
    if (skeleton->m_data->m_flags & 8) {
        std::memcpy(matrix, skeleton->m_boneMatrices[boneIndex], 16 * sizeof(float));
    } else {
        AnimSkeleton_CalcBoneMatrix(skeleton, skeleton->m_data->m_bones + boneIndex, matrix);
    }
}
