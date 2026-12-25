/**
 * frag_cache_internal.hpp — shared by the files of rage::fragCache.
 */
#pragma once

#include "frag_cache.hpp"
#include "frag_manager.hpp"
#include "frag_type_child.hpp"
#include "ph_field_access.hpp"

extern uint8_t g_phBoundRefCounting;                      // @ 0x826064E1  references are only counted when this is set

extern void* g_pFragTuning;                               // @ 0x8271A36C  rage::fragTuning; may be null

namespace rage {

/** Whether a bone can turn, and about which axes. @ 0x821184E0 */
bool fragBone_GetTurnAxes(const fragBoneLayout* bone, bool* x, bool* y, bool* z);

inline fragCache* Cache() {
    return Manager()->m_pCache;
}

/**
 * Whether the joint frames of the skeletons count (named by its use). A skeleton starts without rotations then, and
 * joints can have the axes of their parent bone.
 */
inline bool UsesJointFrames() {
    return Manager() != nullptr && Manager()->m_usesJointFrames;
}

/** Scales for all breakable objects. The name is inferred. */
struct fragTuning {
    uint8_t m_skippedBeforeForceTransmission[0x10];         // +0x00  not described here
    float   m_forceTransmission;   // +0x10  from a group to the one around it
    float   m_objectForce;         // +0x14  from an outermost group to the object
    float   m_breakForce;          // +0x18  on the group that is hit
    float   m_damage;              // +0x1C
    uint8_t m_skippedBeforeMaxCollisionDamage[0x08];         // +0x20  not described here
    float   m_maxCollisionDamage;  // +0x28  1 without tuning, as the next two
    float   m_minCollisionSpeed;   // +0x2C  a slower collision does no damage
    float   m_maxCollisionSpeed;   // +0x30  the damage does not grow after it
    uint32_t m_pTuneFolder;        // +0x34  char*, for the files with tuning data; may be null
};

inline const fragTuning* Tuning() {
    return static_cast<const fragTuning*>(g_pFragTuning);
}

inline const fragTypeLayout* GetType(const fragInst* inst) {
    const uint32_t type =
        inst->m_pTypeStub != 0 ? phGuestPtr<const fragTypeStubLayout>(inst->m_pTypeStub)->m_pType : inst->m_pType;
    return phGuestPtr<const fragTypeLayout>(type);
}

inline const fragTypeChildLayout* GetChild(const fragTypeLayout* type, int index) {
    return phGuestPtr<const fragTypeChildLayout>(phGuestPtr<const uint32_t>(type->m_pChildren)[index]);
}

inline const fragTypeGroupLayout* GetGroup(const fragTypeLayout* type, int index) {
    return phGuestPtr<const fragTypeGroupLayout>(phGuestPtr<const uint32_t>(type->m_pGroups)[index]);
}

inline bool IsGroupMissing(const fragState* state, int group) {
    return phGuestPtr<const BitSetLayout>(state->m_pMissingGroups)->Test(group);
}

/** Bound of the archetype, a phBoundComposite. */
inline phBoundComposite* GetBound(const fragInst* inst) {
    return static_cast<phBoundComposite*>(static_cast<const phInst*>(inst)->Bound());
}

inline void ReleaseBound(uint32_t* bound) {
    if (*bound != 0) {
        phGuestPtr<phBound>(*bound)->Release(true);
    }
    *bound = 0;
}

inline void AddBoundReference(uint32_t bound) {
    if (g_phBoundRefCounting != 0) {
        phGuestPtr<phBound>(bound)->m_refCount++;
    }
}

/** Puts a bound, which may be null, in the place of a child. */
inline void SetChildBound(phBoundComposite* composite, int index, uint32_t bound) {
    if (bound != 0) {
        AddBoundReference(bound);
    }
    const uint32_t old = phGuestPtr<const uint32_t>(composite->m_pChildren)[index];
    if (old != 0) {
        phGuestPtr<phBound>(old)->Release(true);
    }
    phGuestPtr<uint32_t>(composite->m_pChildren)[index] = bound;
}

/** Sets the axes only; w keeps what it has. */
inline void SetIdentityAxes(phMat44* matrix) {
    for (int i = 0; i < 3; i++) {
        phVec4& row = matrix->row[i];
        row.x = i == 0 ? 1.0f : 0.0f;
        row.y = i == 1 ? 1.0f : 0.0f;
        row.z = i == 2 ? 1.0f : 0.0f;
    }
}

}  // namespace rage
