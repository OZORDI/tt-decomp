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

namespace rage {

inline fragCache* Cache() {
    const uint32_t kManagerCache = 0x2F0;
    return static_cast<fragCache*>(PointerAt(g_creatureManager, kManagerCache));
}

inline const fragTypeLayout* GetType(const fragInstLayout* inst) {
    const uint32_t type =
        inst->m_pTypeHolder != 0 ? FieldAt<uint32_t>(phGuestPtr(inst->m_pTypeHolder), 0x18) : inst->m_pType;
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
