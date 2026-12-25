/**
 * pong_net_message_queue.cpp — lists of things the network code has to do later
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_net_message_queue.hpp"

#include <new>

#include "game/network/pong_net_connections.hpp"
#include "game/network/pong_net_game_access.hpp"
#include "game/network/pong_net_message.hpp"
#include "rage/game_loop_types.h"

extern "C" gameLoop* g_pShell;                    // @ 0x825EAB30

namespace pongnet {

// ── NetTimedMessageNode ─────────────────────────────────────────────────────

NetTimedMessageNode* NetTimedMessageNode::s_pNodes = nullptr;
NetTimedMessageNode* NetTimedMessageNode::s_pFirstFree = nullptr;
int32_t              NetTimedMessageNode::s_nodeCount = 0;
int32_t              NetTimedMessageNode::s_poolReferences = 0;

namespace {

constexpr int kMaxTimedMessages = 500;

float GetMessageTime(const NetTimedMessageNode* node) {
    return node->m_pMessage != nullptr ? node->m_pMessage->m_time : FLT_MAX;
}

}  // namespace

/** NetTimedMessageNode::AcquirePool @ 0x823CEF30 | size: 0xE8 */
void NetTimedMessageNode::AcquirePool() {
    if (s_poolReferences++ != 0) {
        return;
    }
    s_pNodes = new NetTimedMessageNode[kMaxTimedMessages];
    s_pFirstFree = s_pNodes;
    s_nodeCount = kMaxTimedMessages;
    for (int i = 0; i + 1 < kMaxTimedMessages; ++i) {
        s_pNodes[i].m_pNext = &s_pNodes[i + 1];
        s_pNodes[i + 1].m_pPrevious = &s_pNodes[i];
    }
}

void NetTimedMessageNode::ReleasePool() {
    if (--s_poolReferences != 0) {
        return;
    }
    delete[] s_pNodes;
    s_pFirstFree = nullptr;
    s_nodeCount = 0;
}

/** Null when all nodes are in use, which Add does not check. */
NetTimedMessageNode* NetTimedMessageNode::Allocate() {
    NetTimedMessageNode* node = s_pFirstFree;
    if (node != nullptr) {
        s_pFirstFree = node->m_pNext;
        node->m_pNext = nullptr;
        if (s_pFirstFree != nullptr) {
            s_pFirstFree->m_pPrevious = nullptr;
        }
    }
    return node;
}

/** NetTimedMessageNode::Release @ 0x823CF018 | size: 0x68 */
void NetTimedMessageNode::Release() {
    if (m_pMessage != nullptr) {
        m_pMessage->ReturnToPool();
        m_pMessage = nullptr;
    }
    NetTimedMessageNode* next = s_pFirstFree;
    m_reservedAfterMessage = -1;
    m_pNext = next;
    s_pFirstFree = this;
    next->m_pPrevious = this;
}

// ── NetTimedMessageList ─────────────────────────────────────────────────────

/**
 * NetTimedMessageList::Insert @ 0x823CF080 | size: 0xFC
 *
 * A message that is not the earliest ends up behind the first one that is later
 * than it, not in front of it. The order is therefore not exact; the original
 * has the same mistake.
 */
void NetTimedMessageList::Insert(NetTimedMessageNode* node) {
    if (m_pFirst == nullptr) {
        m_pFirst = node;
        return;
    }
    const float time = GetMessageTime(node);
    if (time <= GetMessageTime(m_pFirst)) {
        node->m_pNext = m_pFirst;
        m_pFirst->m_pPrevious = node;
        m_pFirst = node;
        return;
    }

    NetTimedMessageNode* previous = m_pFirst;
    NetTimedMessageNode* next = previous->m_pNext;
    while (next != nullptr) {
        if (GetMessageTime(previous) >= time && time <= GetMessageTime(next)) {
            previous->m_pNext = node;
            node->m_pPrevious = previous;
            node->m_pNext = next;
            next->m_pPrevious = previous;
            return;
        }
        previous = next;
        next = next->m_pNext;
    }
    previous->m_pNext = node;
    node->m_pPrevious = previous;
}

NetTimedMessageNode* NetTimedMessageList::TakeFirst() {
    --m_count;
    NetTimedMessageNode* node = m_pFirst;
    m_pFirst = node->m_pNext;
    if (m_pFirst != nullptr) {
        m_pFirst->m_pPrevious = nullptr;
    }
    node->m_pNext = nullptr;
    return node;
}

// ── NetTimedMessageSortedQueue ──────────────────────────────────────────────

/** NetTimedMessageSortedQueue::NetTimedMessageSortedQueue @ 0x823CF180 | size: 0x78 */
NetTimedMessageSortedQueue::NetTimedMessageSortedQueue() {
    NetTimedMessageNode::AcquirePool();
}

/** NetTimedMessageSortedQueue::~NetTimedMessageSortedQueue @ 0x823CF248 | size: 0x80 */
NetTimedMessageSortedQueue::~NetTimedMessageSortedQueue() {
    NetTimedMessageNode::ReleasePool();
}

/** NetTimedMessageSortedQueue::Add @ 0x823CF400 | size: 0x68 */
void NetTimedMessageSortedQueue::Add(PongNetMessage* message) {
    NetTimedMessageNode* node = NetTimedMessageNode::Allocate();
    node->m_pMessage = message;
    m_messages.Insert(node);
    ++m_messages.m_count;
}

/** NetTimedMessageSortedQueue::Clear @ 0x823CF468 | size: 0xA0 */
void NetTimedMessageSortedQueue::Clear() {
    while (m_messages.m_pFirst != nullptr) {
        m_messages.TakeFirst()->Release();
    }
}

/** NetTimedMessageSortedQueue::Remove @ 0x823CF508 | size: 0x84 */
void NetTimedMessageSortedQueue::Remove(NetTimedMessageNode* node) {
    if (node == m_messages.m_pFirst) {
        m_messages.m_pFirst = node->m_pNext;
    }
    if (node->m_pNext != nullptr) {
        node->m_pNext->m_pPrevious = node->m_pPrevious;
    }
    if (node->m_pPrevious != nullptr) {
        node->m_pPrevious->m_pNext = node->m_pNext;
    }
    node->m_pNext = nullptr;
    node->m_pPrevious = nullptr;
    node->Release();
    --m_messages.m_count;
}

/** NetTimedMessageSortedQueue::UseDueMessages @ 0x823CF2C8 | size: 0x134 */
void NetTimedMessageSortedQueue::UseDueMessages() {
    const float now = GetTime();
    const float frameTime = m_pSource != nullptr ? m_pSource->m_pFrameTime->m_frameTime
                                                 : 1.0f / g_pShell->m_fRefreshRate;
    const float limit = frameTime * 0.5f + now;
    while (m_messages.m_pFirst != nullptr && limit > GetMessageTime(m_messages.m_pFirst)) {
        NetTimedMessageNode* node = m_messages.TakeFirst();
        node->m_pMessage->Use();
        node->Release();
    }
}

NetTimedMessageNode* NetTimedMessageSortedQueue::Find(const netMessageType& type) const {
    NetTimedMessageNode* node = m_messages.m_pFirst;
    while (node != nullptr && node->m_pMessage->GetTypeId() != type.m_id) {
        node = node->m_pNext;
    }
    return node;
}

// ── NetDataRequestQueue ─────────────────────────────────────────────────────

/** NetDataRequestQueue::NetDataRequestQueue @ 0x823D2B28 | size: 0xBC */
NetDataRequestQueue::NetDataRequestQueue() = default;

NetDataRequestQueue::~NetDataRequestQueue() {
    Clear();
}

/** NetDataRequestQueue::Add @ 0x823D2D20 | size: 0xDC */
void NetDataRequestQueue::Add(int32_t dataId, int connection, const IsReady& isReady) {
    ++m_count;
    netDataRequest* request = m_pool.Allocate();
    request->m_dataId = dataId;
    request->m_connection = connection;
    request->m_object = isReady.m_object;
    request->m_isReady = isReady.m_function;

    netDataRequest** end = &m_pFirst;
    while (*end != nullptr) {
        end = &(*end)->m_pNext;
    }
    *end = request;
}

/** NetDataRequestQueue::Free @ 0x823D2E00 | size: 0x88 */
void NetDataRequestQueue::Free(netDataRequest* request) {
    --m_count;
    request->m_dataId = -1;
    request->m_connection = -1;
    request->m_pNext = nullptr;
    m_pool.Free(request);
}

/** NetDataRequestQueue::Update @ 0x823D2C48 | size: 0xD4. Requests that may not be served are dropped. */
void NetDataRequestQueue::Update() {
    while (m_pFirst != nullptr && m_pCurrent == nullptr) {
        const bool isReady = m_pFirst->m_isReady(m_pFirst->m_object, m_pFirst->m_connection);
        m_pCurrent = m_pFirst;
        m_pFirst = m_pCurrent->m_pNext;
        m_pCurrent->m_pNext = nullptr;
        if (isReady) {
            PostEvent(static_cast<uint16_t>(m_pCurrent->m_dataId), kEventSendNow);
        } else {
            Free(m_pCurrent);
            m_pCurrent = nullptr;
        }
    }
}

/** NetDataRequestQueue::Clear @ 0x823D2BE8 | size: 0x60. The request being served is not freed. */
void NetDataRequestQueue::Clear() {
    while (m_pFirst != nullptr) {
        netDataRequest* request = m_pFirst;
        m_pFirst = request->m_pNext;
        Free(request);
    }
    m_count = 0;
    m_block.m_tag = 0;
    m_block.m_byteCount = 0;
    m_block.m_readPosition = -1;
    m_pCurrent = nullptr;
}

// ── NetSpectatorSyncList ────────────────────────────────────────────────────

/** NetSpectatorSyncList::~NetSpectatorSyncList @ 0x823D24B8 | size: 0x70 */
NetSpectatorSyncList::~NetSpectatorSyncList() {
    Clear();
    for (auto& slot : m_pool.m_slots) {
        slot.m_message.Reset();
    }
}

void netSpectatorSync::Reset() {
    m_connection = -1;
    m_object = nullptr;
    m_isWaiting = nullptr;
    m_addedTime = FLT_MAX;
    m_startTime = FLT_MAX;
    m_pPrevious = nullptr;
    m_pNext = nullptr;
}

/** NetSpectatorSyncList::Free @ 0x823D2988 | size: 0xA4 */
void NetSpectatorSyncList::Free(netSpectatorSync* sync) {
    --m_count;
    sync->Reset();
    m_pool.Free(sync);
}

void NetSpectatorSyncList::Unlink(netSpectatorSync* sync) {
    if (sync == m_pFirst) {
        m_pFirst = sync->m_pNext;
    }
    if (sync->m_pNext != nullptr) {
        sync->m_pNext->m_pPrevious = sync->m_pPrevious;
    }
    if (sync->m_pPrevious != nullptr) {
        sync->m_pPrevious->m_pNext = sync->m_pNext;
    }
    sync->m_pNext = nullptr;
    sync->m_pPrevious = nullptr;
}

/** NetSpectatorSyncList::Clear @ 0x823D2528 | size: 0xA4 */
void NetSpectatorSyncList::Clear() {
    while (m_pFirst != nullptr) {
        netSpectatorSync* sync = m_pFirst;
        Unlink(sync);
        Free(sync);
    }
    m_count = 0;
    m_pFirst = nullptr;
}

/** NetSpectatorSyncList::Update @ 0x823D25D0 | size: 0x188 */
void NetSpectatorSyncList::Update() {
    netSpectatorSync* next;
    for (netSpectatorSync* sync = m_pFirst; sync != nullptr; sync = next) {
        next = sync->m_pNext;
        bool isWaiting =
            sync->m_isWaiting != nullptr && sync->m_isWaiting(sync->m_object, sync->m_connection);
        if (isWaiting && sync->m_startTime != FLT_MAX) {
            const float timeLimit = sync->m_roundTripTime * 2.0f + 0.1f;
            isWaiting = !(GetFrameTime() - sync->m_startTime >= timeLimit);
        }
        if (!isWaiting) {
            Unlink(sync);
            Free(sync);
        }
    }
}

/** NetSpectatorSyncList::Add @ 0x823D2758 | size: 0x158 */
void NetSpectatorSyncList::Add(int connection, const IsWaiting& isWaiting) {
    netSpectatorSync* last = nullptr;
    for (netSpectatorSync* sync = m_pFirst; sync != nullptr; sync = sync->m_pNext) {
        if (sync->m_connection == connection) {
            return;
        }
        last = sync;
    }

    ++m_count;
    netSpectatorSync* sync = m_pool.Allocate();
    sync->m_connection = connection;
    sync->m_object = isWaiting.m_object;
    sync->m_isWaiting = isWaiting.m_function;
    sync->m_startTime = FLT_MAX;
    sync->m_addedTime = GetFrameTime();
    if (last == nullptr) {
        m_pFirst = sync;
    } else {
        sync->m_pPrevious = last;
        last->m_pNext = sync;
    }
}

netSpectatorSync* NetSpectatorSyncList::Get(int index) const {
    netSpectatorSync* sync = m_pFirst;
    for (int i = 0; i < index && sync != nullptr; ++i) {
        sync = sync->m_pNext;
    }
    return sync;
}

/** NetSpectatorSyncList::Start @ 0x823D28B0 | size: 0xD4 */
void NetSpectatorSyncList::Start(int index) {
    netSpectatorSync* sync = Get(index);
    if (sync == nullptr) {
        return;
    }
    sync->m_startTime = GetFrameTime();
    const auto ping = static_cast<uint16_t>(GetConnections()->GetPing(sync->m_connection));
    sync->m_roundTripTime = static_cast<float>(ping) * 0.001f;
}

} // namespace pongnet
