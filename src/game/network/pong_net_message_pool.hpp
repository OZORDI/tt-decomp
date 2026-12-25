/**
 * pong_net_message_pool.hpp — fixed-size pools for network messages
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Every network message class owns one pool. The pools are created together
 * when the network starts and destroyed together when it stops, by walking the
 * list of holders below. The class names pongNetMessageHolderBase and
 * pongNetMessageHolder<Message, Count> come from the RTTI of the original; the
 * names of the pool, slot and type structures are ours.
 */
#pragma once

#include "rage/network/net_message_type.hpp"
#include "rage/rage_allocator.h"
#include <cstddef>
#include <cstdint>
#include <new>

extern "C" {
extern "C" void* rage_Alloc(uint32_t byteCount);  // @ 0x820DEC88 — operator new
}

extern "C" uint32_t g_netMessageHolderCount;   // @ 0x826066A4 (src/globals.c)

/**
 * Pool of `Count` messages. Free messages form a doubly linked list of slot
 * indices; the links of a message that is in use are kNoSlot. The original
 * allocates a multiple of 16 bytes for each of the 73 pools, so the class is
 * aligned like that (CreatePool of HitMessage, 0x823BFC68: 0xB0 for 0xA6 bytes).
 */
template <class Message, int Count>
struct NetMessagePool {
    static constexpr uint16_t kNoSlot = 0xFFFF;

    struct Slot {
        Message  m_message;
        uint16_t m_previous;
        uint16_t m_next;
    };

    alignas(16) Slot m_slots[Count];
    uint16_t m_freeCount;
    uint16_t m_capacity;
    uint16_t m_firstFree;

    NetMessagePool() : m_freeCount(Count), m_capacity(Count), m_firstFree(0) {
        m_slots[0].m_previous = kNoSlot;
        m_slots[Count - 1].m_next = kNoSlot;
        for (uint16_t index = 0; index + 1 < m_capacity; ++index) {
            m_slots[index].m_next = static_cast<uint16_t>(index + 1);
            m_slots[index + 1].m_previous = index;
        }
    }

    // Takes the first free message. Returns null when the pool is exhausted.
    Message* Allocate() {
        const uint16_t index = m_firstFree;
        if (index == kNoSlot) {
            return nullptr;
        }
        Slot& slot = m_slots[index];
        m_firstFree = slot.m_next;
        if (m_firstFree != kNoSlot) {
            m_slots[m_firstFree].m_previous = kNoSlot;
        }
        slot.m_next = kNoSlot;
        --m_freeCount;
        return &slot.m_message;
    }

    // Puts a message back at the front of the free list. The original does not
    // check that the message belongs to this pool or is in use.
    void Free(Message* message) {
        const auto offset = reinterpret_cast<uintptr_t>(message) -
                            reinterpret_cast<uintptr_t>(m_slots);
        const auto index = static_cast<uint16_t>(offset / sizeof(Slot));
        m_slots[index].m_next = m_firstFree;
        if (m_firstFree != kNoSlot) {
            m_slots[m_firstFree].m_previous = index;
        }
        m_firstFree = index;
        ++m_freeCount;
    }
};

/**
 * Base of all message holders. vtable @ 0x8206FA88.
 * CreatePool and DestroyPool are pure virtual in the original as well.
 */
class pongNetMessageHolderBase {
public:
    pongNetMessageHolderBase();
    virtual ~pongNetMessageHolderBase();   // [0] @ 0x823B5890
    virtual void CreatePool() = 0;         // [1]
    virtual void DestroyPool() = 0;        // [2]

    static void operator delete(void* block) { rage_free(block); }

    // Used when the network starts and stops, see 0x82390C28 and 0x82390EE0.
    static void CreateAllPools();
    static void DestroyAllPools();

    pongNetMessageHolderBase* m_next;      // +0x04

    static pongNetMessageHolderBase* s_first;   // @ 0x826066A0
};

/**
 * Holder of one message class. The addresses of the instances, their virtual
 * functions and their static constructors are listed in
 * pong_net_message_holders.cpp.
 */
template <class Message, int Count>
class pongNetMessageHolder : public pongNetMessageHolderBase {
public:
    using Pool = NetMessagePool<Message, Count>;

    ~pongNetMessageHolder() override { pongNetMessageHolder::DestroyPool(); }

    void CreatePool() override {
        if (m_pPool != nullptr) {
            return;
        }
        void* block = rage_Alloc(static_cast<uint32_t>(sizeof(Pool)));
        m_pPool = block != nullptr ? new (block) Pool : nullptr;
    }

    void DestroyPool() override {
        if (m_pPool == nullptr) {
            return;
        }
        m_pPool->~Pool();
        rage_free(m_pPool);
        m_pPool = nullptr;
    }

    Pool* m_pPool = nullptr;               // +0x08
};
