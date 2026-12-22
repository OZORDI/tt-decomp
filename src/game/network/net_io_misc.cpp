/**
 * net_io_misc.cpp — small helpers shared by the network code
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include <cstdint>

#include "game/pong_network_io.hpp"

namespace {

// Fixed pool of 50 entries with a free list and a list of entries in use.
// What the entries hold is not known.
struct PoolEntry {
    uint32_t m_unk00;        // +0x00  -1 when free
    uint32_t m_unk04;        // +0x04  -1 when free
    uint8_t  m_pad08[8];     // +0x08
    uint32_t m_pNextUsed;    // +0x10  PoolEntry*
    uint16_t m_prevFree;     // +0x14
    uint16_t m_nextFree;     // +0x16
};
static_assert(sizeof(PoolEntry) == 24, "PoolEntry is overlaid on client memory");

struct EntryPool {
    PoolEntry m_entries[50];   // +0x000
    uint16_t  m_freeCount;     // +0x4B0
    uint16_t  m_pad4B2;        // +0x4B2
    uint16_t  m_firstFree;     // +0x4B4
    uint8_t   m_pad4B6[10];    // +0x4B6
    uint32_t  m_pFirstUsed;    // +0x4C0  PoolEntry*
    uint32_t  m_unk4C4;        // +0x4C4
    int32_t   m_usedCount;     // +0x4C8
    uint16_t  m_unk4CC;        // +0x4CC
    uint16_t  m_unk4CE;        // +0x4CE
    uint8_t   m_pad4D0[0x1F8]; // +0x4D0
    int16_t   m_unk6C8;        // +0x6C8

    static constexpr uint16_t kNoEntry = 0xFFFF;
};
static_assert(sizeof(EntryPool) == 0x6CC, "EntryPool is overlaid on client memory");

/** ReleasePoolEntry @ 0x823D2E00 | size: 0x88 */
void ReleasePoolEntry(EntryPool* pool, PoolEntry* entry) {
    const auto index = static_cast<uint16_t>(entry - pool->m_entries);

    --pool->m_usedCount;
    entry->m_unk00 = 0xFFFFFFFFu;
    entry->m_unk04 = 0xFFFFFFFFu;
    entry->m_pNextUsed = 0;
    pool->m_entries[index].m_nextFree = pool->m_firstFree;
    if (pool->m_firstFree != EntryPool::kNoEntry) {
        pool->m_entries[pool->m_firstFree].m_prevFree = index;
    }
    pool->m_firstFree = index;
    ++pool->m_freeCount;
}

} // namespace

/**
 * SinglesNetworkClient_2BE8_g @ 0x823D2BE8 | size: 0x60
 *
 * Returns every used entry of the pool at `poolPtr` to its free list.
 */
void SinglesNetworkClient_2BE8_g(void* poolPtr) {
    auto* pool = static_cast<EntryPool*>(poolPtr);

    while (pool->m_pFirstUsed != 0) {
        auto* entry =
            reinterpret_cast<PoolEntry*>(static_cast<uintptr_t>(pool->m_pFirstUsed));
        pool->m_pFirstUsed = entry->m_pNextUsed;
        ReleasePoolEntry(pool, entry);
    }
    pool->m_usedCount = 0;
    pool->m_unk4CC = 0;
    pool->m_unk4CE = 0;
    pool->m_unk6C8 = -1;
    pool->m_unk4C4 = 0;
}

/**
 * GetPlayerID @ 0x8225E408 | size: 0x78
 *
 * Player that an animation message is addressed to: 0 or 1, or -1 when the low
 * five bits of the byte at +2 name neither. The original then logs "GetPlayerID
 * - msg tgt not player 0 ^ 1!" if `reportError` is set.
 */
int GetPlayerID(void* message, uint32_t /*reportError*/) {
    const uint8_t target = static_cast<const uint8_t*>(message)[2] & 0x1F;
    if (target == 1) {
        return 0;
    }
    if (target == 2) {
        return 1;
    }
    return -1;
}

extern "C" int SinglesNetworkClient_GetPlayerID_E408(void* message, uint32_t reportError) {
    return GetPlayerID(message, reportError);
}

/**
 * snListNode_Init @ 0x82121B00 | size: 0xF4
 *
 * Constructs a 32-bit pointer field: null, or relocated when the object is
 * being placed inside a resource that the current thread is loading. Resource
 * loading keeps that state in thread-local storage and does not exist in the
 * port, so only the first case is covered here.
 */
void snListNode_Init(void* pointerField) {
    *static_cast<uint32_t*>(pointerField) = 0;
}
