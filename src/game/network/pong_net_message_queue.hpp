/**
 * pong_net_message_queue.hpp — lists of things the network code has to do later
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * NetTimedMessageSortedQueue holds received messages until their time comes,
 * NetDataRequestQueue the requests of the other machines for data that is not
 * ready, NetSpectatorSyncList the spectators that are about to get match data.
 */
#pragma once

#include <cfloat>
#include <cstdint>

#include "game/network/pong_net_clock.hpp"
#include "game/network/pong_net_message.hpp"
#include "game/network/pong_net_message_data.hpp"
#include "game/network/pong_net_message_pool.hpp"

/** Element of a NetTimedMessageSortedQueue. */
struct NetTimedMessageNode {
    ~NetTimedMessageNode() {}                    // not trivial: the pool has its length in front of the nodes
    void Release();                              // @ 0x823CF018, returns the message and the node

    PongNetMessage*      m_pMessage = nullptr;   // +0x00
    int32_t              m_reservedAfterMessage = -1;  // +0x04  only ever set to -1, purpose unknown
    NetTimedMessageNode* m_pPrevious = nullptr;  // +0x08
    NetTimedMessageNode* m_pNext = nullptr;      // +0x0C

    // The nodes of all queues, 500. They exist as long as there is a queue.
    static void AcquirePool();                   // @ 0x823CEF30
    static void ReleasePool();                   // inlined in the original
    static NetTimedMessageNode* Allocate();      // inlined in the original

    static NetTimedMessageNode* s_pNodes;        // @ 0x826066A8
    static NetTimedMessageNode* s_pFirstFree;    // @ 0x826066AC
    static int32_t              s_nodeCount;     // @ 0x826066B0
    static int32_t              s_poolReferences;   // @ 0x826066B4
};

/** Messages by their time. */
struct NetTimedMessageList {
    void Insert(NetTimedMessageNode* node);      // @ 0x823CF080
    NetTimedMessageNode* TakeFirst();            // inlined in the original

    NetTimedMessageNode* m_pFirst = nullptr;     // +0x00
    int32_t              m_count = 0;            // +0x04
};

/**
 * NetTimedMessageSortedQueue — vtable @ 0x82070D84
 *
 * A match clock with the messages that are used when it reaches their time. The
 * earliest one is first.
 */
struct NetTimedMessageSortedQueue : NetMatchTimer {
    NetTimedMessageSortedQueue();                // @ 0x823CF180
    ~NetTimedMessageSortedQueue() override;      // [0] @ 0x823CF1F8, body @ 0x823CF248

    void Add(PongNetMessage* message);           // @ 0x823CF400
    void Remove(NetTimedMessageNode* node);      // @ 0x823CF508
    void Clear();                                // @ 0x823CF468
    /** Uses the messages whose time comes before the middle of the next frame. @ 0x823CF2C8 */
    void UseDueMessages();
    /** First node with a message of the type, null if there is none. Inlined in the original. */
    NetTimedMessageNode* Find(const netMessageType& type) const;

    NetTimedMessageList m_messages;              // +0x5C
};

/** The first message of a class that waits, null if there is none. Copies in the original: see the client classes. */
template <class Message>
Message* FindPending(const NetTimedMessageSortedQueue& queue) {
    const NetTimedMessageNode* node = queue.Find(Message::s_type);
    return node != nullptr ? static_cast<Message*>(node->m_pMessage) : nullptr;
}

/** Removes the first message of a class that waits, after using it if asked to. */
template <class Message>
void RemovePending(NetTimedMessageSortedQueue* queue, bool use = false) {
    if (NetTimedMessageNode* node = queue->Find(Message::s_type)) {
        if (use) {
            node->m_pMessage->Use();
        }
        queue->Remove(node);
    }
}

/** Asks for data and sends it, see NetDataRequestQueue. */
struct netDataRequest {
    using IsReadyFunction = bool (*)(void* object, int connection);

    int32_t         m_dataId = -1;               // +0x00  number of a game event
    int32_t         m_connection = -1;           // +0x04
    void*           m_object = nullptr;          // +0x08
    IsReadyFunction m_isReady = nullptr;         // +0x0C
    netDataRequest* m_pNext = nullptr;           // +0x10
};

/**
 * Requests of other machines for a block of data. The game event with the number
 * m_dataId makes the game fill m_block and send it.
 */
class NetDataRequestQueue {
public:
    static constexpr int kMaxRequests = 50;

    // The function decides whether the data can be sent now, with `object` as its
    // first argument.
    struct IsReady {
        void*                           m_object;
        netDataRequest::IsReadyFunction m_function;
    };

    NetDataRequestQueue();                       // @ 0x823D2B28
    ~NetDataRequestQueue();                      // inlined in the original
    void Add(int32_t dataId, int connection, const IsReady& isReady);   // @ 0x823D2D20
    /** Starts to serve the next request unless one is being served. @ 0x823D2C48 */
    void Update();
    /** Forgets all requests. @ 0x823D2BE8 */
    void Clear();
    void Free(netDataRequest* request);          // @ 0x823D2E00

    NetMessagePool<netDataRequest, kMaxRequests> m_pool;   // +0x000
    alignas(16) netDataRequest* m_pFirst = nullptr;        // +0x4C0
    netDataRequest* m_pCurrent = nullptr;        // +0x4C4  is being served
    int32_t         m_count = 0;                 // +0x4C8
    netDataBlock    m_block;                     // +0x4CC
};

/** Element of a NetSpectatorSyncList. */
struct netSpectatorSync {
    using IsWaitingFunction = bool (*)(void* object, int connection);

    void Reset();                                // inlined in the original

    int32_t           m_connection = -1;         // +0x00
    float             m_addedTime = FLT_MAX;     // +0x04
    float             m_startTime = FLT_MAX;     // +0x08  FLT_MAX until Start is called
    float             m_roundTripTime;           // +0x0C  seconds, set by Start
    netSpectatorSync* m_pPrevious = nullptr;     // +0x10
    netSpectatorSync* m_pNext = nullptr;         // +0x14
    void*             m_object = nullptr;        // +0x18
    IsWaitingFunction    m_isWaiting = nullptr;  // +0x1C
};

/**
 * Spectators whose machine is getting the match data. An element disappears when
 * its function returns false, or two round trips and 0.1 seconds after its start.
 */
class NetSpectatorSyncList {
public:
    static constexpr int kMaxSpectators = 4;

    struct IsWaiting {
        void*                            m_object;
        netSpectatorSync::IsWaitingFunction m_function;
    };

    NetSpectatorSyncList() = default;            // part of 0x82391D80
    ~NetSpectatorSyncList();                     // @ 0x823D24B8

    /** Does nothing if the connection is in the list. @ 0x823D2758 */
    void Add(int connection, const IsWaiting& isWaiting);
    void Update();                               // @ 0x823D25D0
    void Start(int index);                       // @ 0x823D28B0
    /** Null if there are not that many. Inlined in the original. */
    netSpectatorSync* Get(int index) const;
    void Clear();                                // @ 0x823D2528

    int32_t           m_count = 0;               // +0x00
    netSpectatorSync* m_pFirst = nullptr;        // +0x04
    alignas(16) NetMessagePool<netSpectatorSync, kMaxSpectators> m_pool;   // +0x10, constructor @ 0x823D2A30

private:
    void Unlink(netSpectatorSync* sync);         // inlined in the original
    void Free(netSpectatorSync* sync);           // @ 0x823D2988
};
