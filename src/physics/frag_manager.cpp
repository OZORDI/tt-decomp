/**
 * frag_manager.cpp — the manager of breakable objects
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "frag_manager.hpp"

#include "ph_heap.hpp"

extern void* rage_Alloc(uint32_t size);    // @ 0x820DEC88

namespace rage {

void phFunctor_InvokeOnImpacts(const phFunctor* functor, void* instance, phImpactList* impacts, void* other);  // @ 0x822C4CF0

/** Lets the instance handle it itself, with its virtual function 55. @ 0x82122BF0 (was Holder_2BF0_p45) | size: 0x10 */
static void OnBreak(void* inst, const uint32_t* childBits, void* partInst) {
    phGuestVCall<55>(inst, childBits, partInst);
}

/** fragManager::fragManager @ 0x82122910 (was xe_2910) | size: 0x2E0 */
fragManager::fragManager(phFunctor onNewInst, phFunctor onAdd, phFunctor onRemove, phFunctor onMove,
                         phFunctor onConstruct, phFunctor onDestruct, phFunctor unk37C, phFunctor findClass)
    : m_unk008(80, 128), m_unk2F8(2), m_unk2FC(-1), m_typeFlags(0), m_includeFlags(0xFFFFFFFF),
      m_bNothingBreaks(false), m_unk309(false), m_onNewInst(onNewInst), m_onAdd(onAdd), m_onRemove(onRemove),
      m_onMove(onMove), m_onConstruct(onConstruct), m_onDestruct(onDestruct), m_unk37C(unk37C),
      m_findClass(findClass) {
    spdShaft_Constructor(&m_view);
    m_onBreak.m_pFunction = phGuestAddress(reinterpret_cast<const void*>(&OnBreak));
    m_onBreak.m_unk04 = 0;
    m_onBreak.m_pObject = 0;
    m_onBreak.m_pInvoke = phGuestAddress(reinterpret_cast<const void*>(&phFunctor_InvokeOnImpacts));
    g_creatureManager = this;

    m_pPageHeap = phGuestPtr<fragPageHeap>(phHeap_Allocate(sizeof(fragPageHeap)));
    if (m_pPageHeap != nullptr) {
        m_pPageHeap->m_count = 0;
        m_pPageHeap->m_pPools = phGuestAddress(rage_Alloc(kPageHeapPools * sizeof(uint32_t)));
        m_pPageHeap->m_capacity = kPageHeapPools;
    }

    m_pCache = phGuestPtr<fragCache>(phHeap_Allocate(sizeof(fragCache)));
    if (m_pCache != nullptr) {
        m_pCache->m_capacity = 2;
        m_pCache->m_frame = 1;
        m_pCache->m_entries.m_pFirst = 0;
        m_pCache->m_entries.m_pLast = 0;
        m_pCache->m_entries.m_count = 0;
    }
    m_pCache->Init();
}

}  // namespace rage
