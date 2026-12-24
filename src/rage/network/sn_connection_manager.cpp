/**
 * sn_connection_manager.cpp — connections between the consoles of the sessions
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage/network/sn_connection_manager.hpp"

#include <new>

#include "rage/network/net_message_type.hpp"
#include "rage/network/sn_session.hpp"
#include "xam/network.h"

extern "C" void rage_DebugLog(const char* format, ...);   // debug output, empty in the shipped game

namespace rage {

// ── snConnection ────────────────────────────────────────────────────────────

bool snConnection::HasOwner(const snSession* session) const {
    for (int i = 0; i < m_ownerCount; ++i) {
        if (m_owners[i] == session) {
            return true;
        }
    }
    return false;
}

/** False if there are too many owners; true if the session is one already. */
bool snConnection::AddOwner(snSession* session) {
    if (m_ownerCount >= kMaxOwners) {
        return false;
    }
    if (!HasOwner(session)) {
        m_owners[m_ownerCount] = session;
        ++m_ownerCount;
    }
    return true;
}

void snConnection::RemoveOwner(const snSession* session) {
    for (int i = 0; i < m_ownerCount; ++i) {
        if (m_owners[i] == session) {
            for (int j = i + 1; j < m_ownerCount; ++j) {
                m_owners[j - 1] = m_owners[j];
            }
            --m_ownerCount;
            m_owners[m_ownerCount] = nullptr;
            return;
        }
    }
}

// ── life ────────────────────────────────────────────────────────────────────

void snConnectionManager::Init(void* owner, uint16_t port) {
    constexpr int kMaxConnections = 0x20;
    constexpr int kMaxMessages = 0x100;
    constexpr uint16_t kProtocolId = 0x4AD1;
    if (m_isInitialized) {
        return;
    }
    netConnectionManager::Init(port, kMaxConnections, kMaxMessages, kProtocolId);
    netConnectionManager::AddHandler(&m_messageHandler);
    m_pOwner = owner;
    m_pPool = new atPoolBase(sizeof(snConnection), kMaxConnections);
    m_isInitialized = 1;
}

/** snConnectionManager::Shutdown @ 0x823DA828 | size: 0x114 */
void snConnectionManager::Shutdown() {
    if (!m_isInitialized) {
        return;
    }
    while (!m_byAddress.IsEmpty()) {
        snConnection* connection = m_byAddress.First();
        // Close() removes the owner from the array and frees the connection with the last one, but
        // the original goes on with the next index. The outer loop does the rest.
        for (int i = 0; i < connection->m_ownerCount; ++i) {
            Close(connection->GetAddress(), connection->m_owners[i]);
        }
    }
    m_messageHandlers.Remove(&m_messageHandler);
    m_messageHandler.m_pManager = nullptr;
    netConnectionManager::Shutdown();
    m_pOwner = nullptr;
    m_byAddress.Clear();
    m_byId.Clear();
    delete m_pPool;
    m_pPool = nullptr;
    m_isInitialized = 0;
}

/** snConnectionManager::AddHandler @ 0x823DA940 | size: 0x78 */
void snConnectionManager::AddHandler(MessageHandler* handler) {
    m_sessionHandlers.PushFront(handler);
    handler->m_pManager = this;
}

// ── connections ─────────────────────────────────────────────────────────────

/** snConnectionManager::Open @ 0x823DB2D8 | size: 0x2A8 */
snConnection* snConnectionManager::Open(OpenMode mode, const rlPeerAddress& address, snSession* session,
                                        netBitBuffer* message) {
    snConnection* connection = Find(address);
    if (connection != nullptr) {
        if (message != nullptr) {
            SendTo(connection->GetId(), *message, kReliable, nullptr);
        }
    } else {
        netAddress target;
        if (!Resolve(address, *session, target)) {
            rage_DebugLog("Error retrieving peer address");
            return nullptr;
        }
        if (target.IsLocalHost()) {
            rage_DebugLog("Attempted to connect to myself");
            return nullptr;
        }
        if (!m_pPool->HasFree()) {
            rage_DebugLog("Cannot allocate a snConnection");
            return nullptr;
        }

        int id = -1;
        if (mode == kRequest) {
            id = RequestConnection(target, message);
        } else if (mode == kAccept) {
            id = AcceptConnection(target);
        }
        if (id < 0) {
            rage_DebugLog("Error opening connection to peer");
            return nullptr;
        }
        connection = AddConnection(address, id);
        if (connection == nullptr) {
            rage_DebugLog("Error allocating connection");
            CloseConnection(id);
            return nullptr;
        }
        connection->m_serial = m_nextSerial;
        if (++m_nextSerial == 0) {
            ++m_nextSerial;
        }
    }

    if (!IsConnected(address, session) && !AddOwner(address, session)) {
        rage_DebugLog("Error associating connection:%d with session:0x%I64x", connection->GetId(),
                      session->GetNonce());
        return nullptr;
    }
    return connection;
}

/** snConnectionManager::Close @ 0x823DA9B8 | size: 0x88 */
void snConnectionManager::Close(const rlPeerAddress& address, snSession* session) {
    const snConnection* connection = Find(address);
    if (connection != nullptr && connection->HasOwner(session)) {
        RemoveOwner(address, session);
    }
}

/** snConnectionManager::IsConnected @ 0x823DAAF0 | size: 0x88 */
bool snConnectionManager::IsConnected(const rlPeerAddress& address, const snSession* session) const {
    const snConnection* connection = Find(address);
    return connection != nullptr && connection->HasOwner(session);
}

bool snConnectionManager::AddOwner(const rlPeerAddress& address, snSession* session) {
    snConnection* connection = Find(address);
    return connection != nullptr && connection->AddOwner(session);
}

/** snConnectionManager::RemoveOwner @ 0x823DAF60 | size: 0x17C */
void snConnectionManager::RemoveOwner(const rlPeerAddress& address, snSession* session) {
    snConnection* connection = Find(address);
    if (connection == nullptr) {
        return;
    }
    connection->RemoveOwner(session);
    if (connection->m_ownerCount > 0) {
        UpdateAddress(address, netChannel::kAllQueues);
        return;
    }
    if (GetUsedConnection(connection->GetId()) != nullptr) {
        CloseConnection(connection->GetId());
    }
    FreeConnection(connection);
}

/** snConnectionManager::AddConnection @ 0x823DB0E0 | size: 0x11C */
snConnection* snConnectionManager::AddConnection(const rlPeerAddress& address, int id) {
    if (!m_pPool->HasFree()) {
        return nullptr;
    }
    void* memory = m_pPool->Allocate();
    snConnection* connection = nullptr;
    if (memory != nullptr) {
        connection = new (memory) snConnection;
        connection->m_idLink.m_key = -1;
    }
    if (!m_byAddress.Insert(address, connection) || !m_byId.Insert(id, connection)) {
        FreeConnection(connection);
        return nullptr;
    }
    return connection;
}

/** snConnectionManager::FreeConnection @ 0x823DB200 | size: 0xD4. False if it was in no map. */
bool snConnectionManager::FreeConnection(snConnection* connection) {
    snConnection* byAddress = m_byAddress.Find(connection->GetAddress());
    snConnection* byId = m_byId.Find(connection->GetId());
    const bool isFound = byAddress != nullptr || byId != nullptr;
    if (byAddress != nullptr) {
        m_byAddress.Remove(byAddress);
    }
    if (byId != nullptr) {
        m_byId.Remove(byId);
    }
    connection->m_idLink.m_key = -1;
    connection->m_addressLink.m_key = rlPeerAddress();
    m_pPool->Free(connection);
    return isFound;
}

// ── addresses ───────────────────────────────────────────────────────────────

/** snConnectionManager::Resolve @ 0x823DAA40 | size: 0xB0 */
bool snConnectionManager::Resolve(const rlPeerAddress& address, const snSession& session,
                                  netAddress& result) const {
    const XNKID sessionId = session.GetInfo().m_session.sessionID;
    const XNADDR xnAddress = address.m_address;
    uint32_t ip;
    if (XNetXnAddrToInAddr(&xnAddress, &sessionId, &ip) != 0) {
        return false;
    }
    result.m_ip = ip;
    result.m_port = m_pSocket != nullptr ? m_pSocket->GetPort() : 0;
    return true;
}

/** snConnectionManager::UpdateAddresses @ 0x823DAB78 | size: 0x98 */
void snConnectionManager::UpdateAddresses(uint32_t queues) {
    for (snConnection* connection = m_byAddress.First(); connection != nullptr;
         connection = m_byAddress.Next(connection)) {
        UpdateAddress(connection->GetAddress(), queues);
    }
}

/** snConnectionManager::UpdateAddress @ 0x823DAC10 | size: 0x100 */
void snConnectionManager::UpdateAddress(const rlPeerAddress& address, uint32_t queues) {
    snConnection* connection = Find(address);
    if (connection == nullptr) {
        return;
    }
    const snSession* session = connection->m_owners[0];
    netAddress target;
    if (!session->GetFirstGamer()->IsOnline() || !Resolve(address, *session, target)) {
        return;
    }
    netConnection* element = GetUsedConnection(connection->GetId());
    if (element != nullptr && element->m_channel.ChangeAddress(target, queues)) {
        m_connectionsByAddress.Remove(element);
        m_connectionsByAddress.Insert(element->m_channel.GetAddress(), element);
    }
}

// ── messages ────────────────────────────────────────────────────────────────

/** snConnectionManager::Broadcast @ 0x823DAD10 | size: 0x138 */
void snConnectionManager::Broadcast(netBitBuffer& message, const rlPeerAddress* exceptions,
                                    int exceptionCount, uint32_t flags) {
    for (snConnection* connection = m_byAddress.First(); connection != nullptr;
         connection = m_byAddress.Next(connection)) {
        bool isSent = true;
        for (int i = 0; exceptions != nullptr && i < exceptionCount; ++i) {
            if (exceptions[i].IsSameConsole(connection->GetAddress())) {
                isSent = false;
                break;
            }
        }
        if (isSent) {
            SendTo(connection->GetId(), message, flags, nullptr);
        }
    }
}

/** snConnectionManager::SendTo @ 0x823DAE48 | size: 0x58 */
bool snConnectionManager::SendTo(const rlPeerAddress& address, netBitBuffer& message) {
    const snConnection* connection = Find(address);
    return connection != nullptr && SendTo(connection->GetId(), message, kReliable, nullptr);
}

/** snConnectionManager::SendTo @ 0x823DAEA0 | size: 0xC0 */
bool snConnectionManager::SendTo(int id, netBitBuffer& message, uint32_t flags, uint16_t* sequence) {
    const netConnection* connection = GetUsedConnection(id);
    if (connection == nullptr || !connection->m_channel.CanSend()) {
        return false;
    }
    return Send(id, message, flags, nullptr);   // `sequence` is not used
}

/** Removes the connection from all sessions. */
void snConnectionManager::OnConnectionKilled(int id) {
    const snConnection* connection = m_byId.Find(id);
    if (connection == nullptr) {
        return;
    }
    rage_DebugLog("Destroying connection:%d", id);
    // As in Shutdown(), every second owner is skipped.
    for (int i = 0; i < connection->m_ownerCount; ++i) {
        Close(connection->GetAddress(), connection->m_owners[i]);
    }
}

/** snConnectionManager::DispatchMessage @ 0x823DB580 | size: 0x324 */
uint32_t snConnectionManager::DispatchMessage(const netAddress& from, int id, netBitBuffer& message) {
    constexpr int kHeaderBits = 0x30;

    rlPeerAddress address;
    if (id >= 0) {
        const snConnection* connection = m_byId.Find(id);
        if (connection != nullptr) {
            address = connection->GetAddress();
        }
    } else if (!message.IsHeaderBroadcast()) {   // set for messages to all consoles
        XNADDR xnAddress;
        XNKID sessionId;
        if (XNetInAddrToXnAddr(from.m_ip, &xnAddress, &sessionId) != 0) {
            const uint16_t type = message.GetHeaderValue14();
            rage_DebugLog("Received non-broadcast message:%s(%d) from an invalid address",
                          GetNetMessageName(message.GetHeaderValue14()), type);
            return kMessageIgnored;
        }
        address.m_address = xnAddress;
    } else {
        return kMessageIgnored;
    }

    uint32_t result = kMessageIgnored;
    SafeList<MessageHandler>::Iterator iterator(m_sessionHandlers);
    for (; iterator.Get() != nullptr; iterator.Next()) {
        const MessageHandler& handler = *iterator.Get();
        if (handler.IsBound()) {
            if (message.m_numBits >= kHeaderBits) {
                message.m_readBit = kHeaderBits;
            }
            result |= handler(address, id, message);
            if ((result & kMessageStops) != 0) {
                break;
            }
        }
    }

    if (IsMessage(message, g_netNotifyKillMessageType) || IsMessage(message, g_netNotifyDropMessageType) ||
        IsMessage(message, g_netNotifyCloseMessageType)) {
        OnConnectionKilled(id);
    }
    return result;
}

} // namespace rage
