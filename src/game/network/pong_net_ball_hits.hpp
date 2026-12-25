/**
 * pong_net_ball_hits.hpp — hits of the ball that the network code keeps track of
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The class names come from the RTTI and the debug output of the original.
 */
#pragma once

#include <cfloat>
#include <cstdint>

#include "game/network/pong_net_message_data.hpp"
#include "game/network/pong_net_message_pool.hpp"
#include "rage/data/dat_base.hpp"

struct pongGameEvent;

/** Copy of the last hit of a player. */
struct netBallHitRecord {
    static constexpr int kCount = 100;
    using NetBallHitManagerFreeList = NetMessagePool<netBallHitRecord, kCount>;   // constructor @ 0x823D0918; name from a debug text

    void Free();                                 // @ 0x823D00C8

    int32_t        m_playerIndex = -1;           // +0x00
    int32_t        m_reservedAfterPlayer = 0;    // +0x04  only ever set to 0, purpose unknown
    float          m_time = -FLT_MAX;            // +0x08  match time of the copy
    netBallHitData m_hit;                        // +0x10

    static NetBallHitManagerFreeList* s_pPool;   // @ 0x826066B8
};

/** Array of records with the number of its elements at the end. */
class PongBallHitDataStack {
public:
    static constexpr int kCapacity = 50;

    PongBallHitDataStack() = default;            // inlined in the original
    ~PongBallHitDataStack() { Clear(); }

    void Push(netBallHitRecord* record) { m_records[m_count++] = record; }
    /** Keeps the records ordered by their update count. @ 0x823D0220 */
    void Insert(netBallHitRecord* record);
    void Clear();                                // @ 0x823D0338

    netCallback       m_onRemove{nullptr, reinterpret_cast<void*>(&rage_free), nullptr,
                                 netCallback::kPlain};   // +0x00  gets the removed record
    netBallHitRecord* m_records[kCapacity];      // +0x10
    int32_t           m_count = 0;               // +0xD8

private:
    netBallHitRecord* Pop() { return m_count != 0 ? m_records[--m_count] : nullptr; }
};

/** EventBase — vtable @ 0x82070DC4 */
struct EventBase {
    virtual void Reset();                        // [0] @ 0x823CF590
    void CopyFrom(const EventBase& other);       // inlined in the original

    float   m_time = -1.0f;                      // +0x04  network time
    int32_t m_playerIndex = -1;                  // +0x08
};

/** EventSwingStart — vtable @ 0x82070DD0 */
struct EventSwingStart : EventBase {
    void Reset() override;                       // [0] @ 0x823CF5A8
    void CopyFrom(const EventSwingStart& other);

    bool m_isFromHit = false;                    // +0x0C  known only because hit data arrived
};

/** The last events of one kind. The oldest one is dropped when the list is full. */
template <class Event>
class NetEventList {
public:
    static constexpr int kCapacity = 50;

    ~NetEventList() { Clear(); }

    void Add(const Event& event);
    void Clear();
    /** Whether the last event belongs to the player. */
    bool IsLastOf(int playerIndex) const {
        return m_pLast != nullptr && m_pLast->m_event.m_playerIndex == playerIndex;
    }

    struct Node {
        Event m_event;
        Node* m_pNext = nullptr;
    };

    int32_t m_count = 0;                         // +0x00
    Node*   m_pFirst = nullptr;                  // +0x04
    Node*   m_pLast = nullptr;                   // +0x08
    alignas(16) NetMessagePool<Node, kCapacity> m_pool;   // +0x10

private:
    Node* RemoveFirst();                         // inlined in the original
};

/** NetBallHitManager — vtable @ 0x82070DDC */
class NetBallHitManager : public rage::datBase {
public:
    NetBallHitManager();                         // @ 0x823CF5C8
    ~NetBallHitManager() override;               // [0] @ 0x823CF788

    void Reset();                                // @ 0x823CF810
    /** Handles an event of the game. True if it is one of those this class uses. @ 0x823CF878 */
    bool OnEvent(const pongGameEvent& event);
    /** Handles a message that this machine received. The result is as above. @ 0x823CFCA0 */
    bool OnMessage(int32_t messageType, int playerIndex);
    /** Advances the timer that says when to send a sample of the hit. Inlined in the original. */
    void UpdateSampleTimer(float samplesPerSecond, float frameLength);

    PongBallHitDataStack          m_receivedHits;    // +0x004
    PongBallHitDataStack          m_ownHits;         // +0x0E0
    float                         m_hitTime = 0.0f;  // +0x1BC  estimate, -1 if not known
    float                         m_sampleTimer = 0.0f;    // +0x1C0  a sample is due at each whole number
    alignas(16) NetEventList<EventBase>       m_hits;      // +0x1D0
    alignas(16) NetEventList<EventSwingStart> m_swings;    // +0x5D0
    bool                          m_isSampleDue = false;   // +0xAA0

private:
    /** Copy of the present hit of a player. @ 0x823D0138 */
    netBallHitRecord* CreateRecord(int playerIndex);
    void ClearRecords();                         // inlined in the original
    void AddHit(int playerIndex);                // inlined in the original
    void AddSwing(int playerIndex, bool isFromHit);        // inlined in the original
};
