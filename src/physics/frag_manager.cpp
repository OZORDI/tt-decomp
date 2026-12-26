/**
 * frag_manager.cpp — the manager of breakable objects
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "frag_manager.hpp"

#include "ph_heap.hpp"
#include "rage/rage_allocator.h"

rage::fragManager* g_creatureManager = nullptr;  // @ 0x826063B8


namespace rage {

/** Lets the instance handle it itself, with its virtual function 55. @ 0x82122BF0 | size: 0x10 */
static void OnBreak(fragInst* inst, const uint32_t* childBits, fragInst* parts) {
    inst->OnBreak(childBits, parts);
}

/** fragManager::fragManager @ 0x82122910 | size: 0x2E0 */
fragManager::fragManager(phFunctor onNewInst, phFunctor onAdd, phFunctor onRemove, phFunctor onMove,
                         phFunctor onConstruct, phFunctor onDestruct, phFunctor reservedFunctor, phFunctor findClass)
    : m_reservedPool(80, 128), m_reservedCount(2), m_reservedIndex(-1), m_typeFlags(0), m_includeFlags(0xFFFFFFFF),
      m_bNothingBreaks(false), m_usesJointFrames(false), m_onNewInst(onNewInst), m_onAdd(onAdd), m_onRemove(onRemove),
      m_onMove(onMove), m_onConstruct(onConstruct), m_onDestruct(onDestruct), m_reservedFunctor(reservedFunctor),
      m_findClass(findClass) {
    m_onBreak = phMakeFunctor(&OnBreak);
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
