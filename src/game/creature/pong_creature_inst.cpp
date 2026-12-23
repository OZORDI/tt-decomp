/**
 * pong_creature_inst.cpp - pongCreatureInst, the physics instance of a creature
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "pong_creature_inst.hpp"

#include "globals.h"
#include "physics/frag_cache.hpp"
#include "physics/frag_manager.hpp"
#include "physics/ph_archetype.hpp"
#include "rage/animation/anim_frame.hpp"
#include "rage/data/resource_map.hpp"

extern void* g_pFragTuning;       // @ 0x8271A36C

extern void phBound_Place(void* resource, void* bound);  // @ 0x8228DBC0

namespace {

constexpr uint32_t kBoundStride = 0x100;  // of the array at m_unk124

}  // namespace

// ---------------------------------------------------------------------------
// pongCreatureInst
// ---------------------------------------------------------------------------

/** pongCreatureInst::pongCreatureInst @ 0x820C9090 | size: 0xD8 (the resource constructor) */
pongCreatureInst::pongCreatureInst(const rage::ResourceMap& map) : rage::fragInst(map) {
    rage::Relocate(m_unk124, map);
    for (int i = 0; i < m_unk128; ++i) {
        phBound_Place(const_cast<rage::ResourceMap*>(&map), reinterpret_cast<uint8_t*>(m_unk124) + i * kBoundStride);
    }
    rage::Relocate(m_creature, map);
}

/** pongCreatureInst::~pongCreatureInst @ 0x820C8EE0 | size: 0x9C [vtable slot 0] */
pongCreatureInst::~pongCreatureInst() {
    if (m_unk12A && m_unk124) {
        // The element count is stored 16 bytes before an array from new[].
        int32_t* const header = reinterpret_cast<int32_t*>(reinterpret_cast<uint8_t*>(m_unk124) - 16);
        if (*header) {
            phGuestVCall<0, void, int>(m_unk124, 3);
        } else {
            rage_free(header);
        }
    }
}

/**
 * pongCreatureInst::PrepareForActivation @ 0x820C8F80 | size: 0x24 [vtable slot 30]
 *
 * Runs the base class version but discards its result.
 */
rage::phInst* pongCreatureInst::PrepareForActivation(uint32_t* outCollider, const rage::phImpactList* impacts,
                                                     const rage::phImpact* impact,
                                                     const rage::phContact* contacts) {
    rage::fragInst::PrepareForActivation(outCollider, impacts, impact, contacts);
    return nullptr;
}

const fragType* pongCreatureInst::GetFragType() const {
    const uint32_t type =
        m_pTypeStub != 0 ? phGuestPtr<const rage::fragTypeStubLayout>(m_pTypeStub)->m_pType : m_pType;
    return phGuestPtr<const fragType>(type);
}

// ---------------------------------------------------------------------------
// Helpers used by the instance methods that are not decompiled yet
// ---------------------------------------------------------------------------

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

/** Array_RemoveItem @ 0x822C9420 (was pongCreatureInst_9420_h) | size: 0x74 */
void Array_RemoveItem(uint32_t* array, const void* element, int32_t* count) {
    const uint32_t address = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(element));
    for (int i = 0; i < *count; i++) {
        if (array[i] == address) {
            --*count;
            for (; i < *count; i++) {
                array[i] = array[i + 1];
            }
            return;
        }
    }
}

/** fragTuning_IsSet @ 0x8211C9C8 (was pongCreatureInst_C9C8_w) | size: 0x20 */
bool fragTuning_IsSet() {
    return g_pFragTuning != nullptr;
}

/** AnimSkeleton_GetBoneMatrixByIndex @ 0x821183B0 (was pongCreatureInst_83B0) | size: 0x88 */
void AnimSkeleton_GetBoneMatrixByIndex(const AnimSkeleton* skeleton, int boneIndex, float* matrix) {
    if (skeleton->m_data->m_flags & 8) {
        std::memcpy(matrix, skeleton->m_boneMatrices[boneIndex], 16 * sizeof(float));
    } else {
        AnimSkeleton_CalcBoneMatrix(skeleton, skeleton->m_data->m_bones + boneIndex, matrix);
    }
}
