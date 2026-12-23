/**
 * frag_cache_internal.hpp — shared by the files of rage::fragCache.
 */
#pragma once

#include "frag_cache.hpp"
#include "frag_type_child.hpp"
#include "ph_field_access.hpp"

extern uint8_t g_phBoundRefCounting;                      // @ 0x826064E1  references are only counted when this is set
int phBound_Release(void* bound, int destroyAtZero);      // @ 0x8228CEE0

extern void* g_creatureManager;                           // @ 0x826063B8  the manager of breakable objects

/** Whether a bone can turn, and about which axes. Not decompiled yet. @ 0x821184E0 */
bool util_84E0(const void* bone, bool* x, bool* y, bool* z);

namespace rage {

/** AnimBone (rage/animation/anim_frame.hpp) with 32-bit pointers; the part that is used here. */
struct fragBoneLayout {
    uint8_t m_unk00[0x50];   // +0x00
    phVec4  m_restPosition;  // +0x50
    uint8_t m_unk60[0x40];   // +0x60
    phVec4  m_lowEulers;     // +0xA0
    phVec4  m_highEulers;    // +0xB0
};
static_assert(sizeof(fragBoneLayout) == 0xC0, "fragBoneLayout");

inline fragCache* Cache() {
    const uint32_t kManagerCache = 0x2F0;
    return static_cast<fragCache*>(PointerAt(g_creatureManager, kManagerCache));
}

/** Unknown. A skeleton starts without rotations then, and joints can have the axes of their parent bone. */
inline bool ManagerUnkFlag() {
    return g_creatureManager != nullptr && FieldAt<uint8_t>(g_creatureManager, 0x309) != 0;
}

inline const fragTypeLayout* GetType(const fragInstLayout* inst) {
    const uint32_t type =
        inst->m_pTypeHolder != 0 ? phGuestPtr<const fragTypeHolderLayout>(inst->m_pTypeHolder)->m_pType : inst->m_pType;
    return phGuestPtr<const fragTypeLayout>(type);
}

inline const fragTypeChildLayout* GetChild(const fragTypeLayout* type, int index) {
    return phGuestPtr<const fragTypeChildLayout>(phGuestPtr<const uint32_t>(type->m_pChildren)[index]);
}

inline void ReleaseBound(uint32_t* bound) {
    if (*bound != 0) {
        phBound_Release(phGuestPtr(*bound), 1);
    }
    *bound = 0;
}

inline void AddBoundReference(uint32_t bound) {
    if (g_phBoundRefCounting != 0) {
        phGuestPtr<phBoundLayout>(bound)->m_refCount++;
    }
}

}  // namespace rage
