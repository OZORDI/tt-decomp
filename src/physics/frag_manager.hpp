/**
 * frag_manager.hpp — the manager of breakable objects
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "frag_cache.hpp"
#include "frag_heap.hpp"
#include "ph_world.hpp"
#include "rage/at_array.hpp"
#include "rage/at_pool.hpp"
#include "rage/spatialdata/spd_shaft.hpp"

namespace rage {

/** 0x3A0 bytes in the original. The name of the class is inferred. */
class fragManager {
public:
    /**
     * Makes the cache and the memory for its entries, and sets g_creatureManager. The functions are described at the
     * members. @ 0x82122910
     */
    fragManager(phFunctor onNewInst, phFunctor onAdd, phFunctor onRemove, phFunctor onMove, phFunctor onConstruct,
                phFunctor onDestruct, phFunctor reservedFunctor, phFunctor findClass);
    fragManager(const fragManager&) = delete;
    fragManager& operator=(const fragManager&) = delete;

    /** Calls one of the functions below. */
    template <class Result = void, class... Arguments>
    static Result Call(const phFunctor& functor, Arguments... arguments) {
        typedef Result (*Invoke)(const phFunctor*, Arguments...);
        return reinterpret_cast<Invoke>(HostPointer(functor.m_pInvoke))(&functor, arguments...);
    }

    atArray<uint32_t> m_reservedArray;   // +0x000  empty; the type of the elements is not known, purpose unknown
    atPoolBase        m_reservedPool;    // +0x008  128 elements of 80 bytes, purpose unknown
    spdShaft          m_view;            // +0x020  the view that instances are tested with
    fragCache*        m_pCache;          // +0x2F0
    fragPageHeap*     m_pPageHeap;       // +0x2F4  memory of the entries of the cache
    int32_t           m_reservedCount;   // +0x2F8  2, purpose unknown
    int32_t           m_reservedIndex;   // +0x2FC  -1, purpose unknown
    uint32_t          m_typeFlags;       // +0x300  for the archetypes: 0
    uint32_t          m_includeFlags;    // +0x304  all
    bool              m_bNothingBreaks;  // +0x308
    bool              m_usesJointFrames;  // +0x309

    // What a functor gets after itself. The value is what onConstruct returned for the instance.
    phFunctor         m_onBreak;         // +0x30C  the instance, bits of the parts that broke off, their instance
    phFunctor         m_onNewInst;       // +0x31C  each instance of the cache
    phFunctor         m_onAdd;           // +0x32C  the value; the instance gets into the world
    phFunctor         m_onRemove;        // +0x33C  the value
    phFunctor         m_onMove;          // +0x34C  the value
    phFunctor         m_onConstruct;     // +0x35C  the instance; returns the value
    phFunctor         m_onDestruct;      // +0x36C  the value
    phFunctor         m_reservedFunctor;  // +0x37C  purpose unknown
    phFunctor         m_findClass;       // +0x38C  the name of a class of entities; returns its number

private:
    static constexpr int kPageHeapPools = 8;
};

static_assert(sizeof(void*) != 4 || sizeof(fragManager) == 0x3A0, "fragManager");

}  // namespace rage

extern void* g_creatureManager;    // @ 0x826063B8

namespace rage {

inline fragManager* Manager() {
    return static_cast<fragManager*>(g_creatureManager);
}

}  // namespace rage
