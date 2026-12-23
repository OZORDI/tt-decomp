/**
 * net_connection_manager.cpp — connections to other consoles over UDP
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage/network/net_connection_manager.hpp"

#include "rage/network/net_message.hpp"
#include "xam/xapi.h"

extern "C" void nop_8240E6D0(const char* format, ...);   // debug output, empty in the shipped game
extern "C" void* _crt_tls_fiber_setup();   // GetCurrentThreadId @ 0x82566B78

namespace rage {

namespace {

/** Its first value is its own address. @ 0x825E62F0 */
uint32_t g_nonceSeed = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&g_nonceSeed));

uint32_t SwapHalves(uint32_t value) {
    return value << 16 | value >> 16;
}

/** Prints a text that ends with an address. */
void Print(const char* format, const netAddress& address) {
    nop_8240E6D0(format, address.m_ip >> 24, address.m_ip >> 16 & 0xFF, address.m_ip >> 8 & 0xFF, address.m_ip & 0xFF,
                 address.m_port);
}
void Print(const char* format, int connection, const netAddress& address) {
    nop_8240E6D0(format, connection, address.m_ip >> 24, address.m_ip >> 16 & 0xFF, address.m_ip >> 8 & 0xFF,
                 address.m_ip & 0xFF, address.m_port);
}

void PrintInvalidConnection(int connection) {
    nop_8240E6D0("Invalid connection:%d", connection);
}

} // namespace

bool netAddress::IsLocalHost() const {
    return m_ip == kLocalHost;
}

uint64_t CreateNonce() {
    constexpr uint32_t kMultiplier = 0x5CDCFAA7;

    uint8_t bytes[8];
    const uint32_t time = GetTickCount();
    const auto thread = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(_crt_tls_fiber_setup()));
    const auto stack = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(bytes));
    g_nonceSeed ^= SwapHalves(time) ^ SwapHalves(stack) ^ thread;

    // The random numbers of the engine: the carry is a part of the state.
    uint32_t state = g_nonceSeed != 0 ? g_nonceSeed : 1;
    uint32_t carry = SwapHalves(g_nonceSeed) ^ g_nonceSeed;
    uint64_t nonce = 0;
    for (int i = 0; i < 8; ++i) {
        const uint64_t product = static_cast<uint64_t>(state) * kMultiplier + carry;
        state = static_cast<uint32_t>(product);
        carry = static_cast<uint32_t>(product >> 32);
        nonce = nonce << 8 | (state & 0xFF);
    }
    return nonce;
}

// ── life ────────────────────────────────────────────────────────────────────

netConnectionManager::~netConnectionManager() {
    Shutdown();
}

bool netConnectionManager::Init(uint16_t port, int maxConnections, int maxMessages, uint16_t protocolId) {
    if (!m_hardware.StartNetwork()) {
        nop_8240E6D0("netHardware::StartNetwork() failed");
        Shutdown();
        return false;
    }
    m_protocolId = protocolId;
    m_pSocket = m_hardware.CreateSocket();
    if (m_pSocket == nullptr) {
        nop_8240E6D0("Error creating socket");
        Shutdown();
        return false;
    }
    if (!m_pSocket->Bind(port)) {
        nop_8240E6D0("Error binding socket to port:%d", port);
        Shutdown();
        return false;
    }
    m_isInitialized = true;
    CreateConnections(maxConnections);
    m_messages.Create(maxMessages);
    return true;
}

void netConnectionManager::Shutdown() {
    if (m_isInitialized) {
        if (m_pSocket != nullptr) {
            m_hardware.DestroySocket(m_pSocket);
        }
        m_hardware.StopNetwork();
    }
    m_pSocket = nullptr;
    m_pListener = nullptr;
    m_isInitialized = false;
    m_freeConnections.Clear();
    m_usedConnections.Clear();
    m_connectionsByAddress.Clear();
    delete[] m_pConnections;
    m_pConnections = nullptr;
    m_connectionCount = 0;
    m_connectionCapacity = 0;
    m_messages.Destroy();
}

void netConnectionManager::CreateConnections(int count) {
    m_pConnections = new netConnection[count];
    m_connectionCapacity = static_cast<uint16_t>(count);
    for (int i = 0; i < count; ++i) {
        netConnection& element = m_pConnections[m_connectionCount];
        ++m_connectionCount;
        element.m_channel.Reset();
        element.m_channel.Init(i, m_protocolId, &m_messages);
        m_freeConnections.PushBack(&element);
    }
}

void netConnectionManager::AddHandler(MessageHandler* handler) {
    m_messageHandlers.PushBack(handler);
    handler->m_pManager = this;
}

// ── connections ─────────────────────────────────────────────────────────────

netConnection* netConnectionManager::GetConnection(int connection) const {
    return GetUsedConnection(connection);
}

bool netConnectionManager::IsOpen(int connection) const {
    const netConnection* const element = GetUsedConnection(connection);
    return element != nullptr && element->m_channel.IsOpen();
}

int32_t netConnectionManager::GetPing(int connection) const {
    constexpr int32_t kNotMeasured = -1;
    const netConnection* const element = GetUsedConnection(connection);
    if (element == nullptr || element->m_channel.GetPolicies().m_qosInterval == 0) {
        return kNotMeasured;
    }
    return static_cast<int32_t>(element->m_channel.GetStatistics().GetAverage());
}

int netConnectionManager::FindConnection(const netAddress& address) {
    // The original does this with an iterator as well.
    const AddressMap::Iterator iterator(m_connectionsByAddress, m_connectionsByAddress.Find(address));
    return iterator.Get() != nullptr ? iterator.Get()->m_channel.GetId() : kNoConnection;
}

void netConnectionManager::SetPolicies(const netChannelPolicies& policies) {
    m_policies = policies;
    SafeList<netConnection>::Iterator iterator(m_usedConnections);
    for (; iterator.Get() != nullptr; iterator.Next()) {
        iterator.Get()->m_channel.SetPolicies(policies);
    }
}

void netConnectionManager::SetConnectionPolicies(int connection, const netChannelPolicies& policies) {
    if (netConnection* const element = GetUsedConnection(connection)) {
        element->m_channel.SetPolicies(policies);
    }
}

const netChannelPolicies* netConnectionManager::GetConnectionPolicies(int connection) const {
    const netConnection* const element = GetUsedConnection(connection);
    return element != nullptr ? &element->m_channel.GetPolicies() : nullptr;
}

int netConnectionManager::AcceptConnection(const netAddress& address) {
    Print("Creating connection to %d.%d.%d.%d:%d...", address);
    if (FindConnection(address) >= 0) {
        Print("Connection to %d.%d.%d.%d:%d already exists", address);
        return kNoConnection;
    }
    if (m_usedConnections.GetCount() >= m_connectionCount) {
        Print("Cannot add connection for %d.%d.%d.%d:%d - no connections left in pool.", address);
        return kNoConnection;
    }
    const int connection = AddConnection(address);
    netChannel& channel = GetConnection(connection)->m_channel;
    channel.SetState(netChannel::kOpen);
    netMessage message(g_netNotifyOpenMessageType);     // @ 0x824165A0
    Dispatch(channel.GetAddress(), connection, message);
    return connection;
}

int netConnectionManager::RequestConnection(const netAddress& address, netBitBuffer* message) {
    Print("Requesting connection to %d.%d.%d.%d:%d...", address);
    if (FindConnection(address) >= 0) {
        Print("Connection to %d.%d.%d.%d:%d already exists", address);
        return kNoConnection;
    }
    if (m_usedConnections.GetCount() >= m_connectionCount) {
        Print("Cannot add connection for %d.%d.%d.%d:%d - no connections left in pool.", address);
        return kNoConnection;
    }
    const int connection = AddConnection(address);
    netConnection* const element = GetConnection(connection);
    if (!Send(connection, *message, kReliable, nullptr)) {
        nop_8240E6D0("Error sending initial message on connection:%d", connection);
        if (connection >= 0) {
            CloseConnection(connection);
        }
        return kNoConnection;
    }
    element->m_timeLimit = GetTickCount() + element->m_channel.GetPolicies().m_connectTimeout;
    netMessage notification(g_netNotifyOpenMessageType);
    Dispatch(element->m_channel.GetAddress(), connection, notification);
    return connection;
}

int netConnectionManager::AddConnection(const netAddress& address) {
    if (FindConnection(address) >= 0) {
        Print("Attempt to add an existing connection: %d.%d.%d.%d:%d", address);
        return kNoConnection;
    }
    if (m_freeConnections.First() == nullptr) {
        Print("Cannot create a new connection to: %d.%d.%d.%d:%d - no more available connections", address);
        return kNoConnection;
    }
    const SafeList<netConnection>::Iterator iterator(m_freeConnections);
    netConnection* const element = iterator.Get();
    netChannel& channel = element->m_channel;
    channel.Restart();
    channel.Open(address);
    m_freeConnections.Remove(element);
    m_usedConnections.PushBack(element);
    m_connectionsByAddress.Insert(channel.GetAddress(), element);
    channel.SetPolicies(m_policies);
    channel.SetListener(m_pListener);
    Print("Added connection:%d (%d.%d.%d.%d:%d)", channel.GetId(), address);
    return channel.GetId();
}

bool netConnectionManager::CloseConnection(int connection) {
    netConnection* const element = GetUsedConnection(connection);
    if (element == nullptr) {
        PrintInvalidConnection(connection);
        return false;
    }
    netChannel& channel = element->m_channel;
    if (channel.IsClosed() || channel.IsClosing()) {
        nop_8240E6D0("Connection:%d is already closed", connection);
    }
    if (channel.IsOpen()) {
        Print("Closing connection:%d - %d.%d.%d.%d:%d...", connection, channel.GetAddress());
        channel.SetState(netChannel::kClosing);
        {
            netMessage message(g_netNotifyCloseMessageType);
            Dispatch(channel.GetAddress(), connection, message);
        }
        // SendQueued() does the rest when the queues are empty.
        if (!channel.HasMessages() && !channel.OwesAcknowledgement()) {
            KillConnection(connection);
        }
    } else if (!channel.IsClosing()) {
        KillConnection(connection);
    }
    return true;
}

void netConnectionManager::DropConnection(int connection, uint32_t reason) {
    nop_8240E6D0("Dropping connection:%d", connection);
    netConnection* const element = GetUsedConnection(connection);
    if (element == nullptr) {
        return;
    }
    netChannel& channel = element->m_channel;
    if (channel.IsOpening()) {
        netMessage message(g_netNotifyConnectFailedMessageType);
        Dispatch(channel.GetAddress(), connection, message);
    } else if (!channel.IsClosing()) {
        channel.SetState(netChannel::kClosing);
        netMessage message(g_netNotifyDropMessageType);
        message.AppendUnsigned(reason, 4);
        Dispatch(channel.GetAddress(), connection, message);
    }
    KillConnection(connection);
}

bool netConnectionManager::KillConnection(int connection) {
    netConnection* const element = GetUsedConnection(connection);
    if (element == nullptr) {
        PrintInvalidConnection(connection);
        return false;
    }
    netChannel& channel = element->m_channel;
    Print("Killing connection:%d (%d.%d.%d.%d:%d)", channel.GetId(), channel.GetAddress());
    const netAddress address = channel.GetAddress();
    channel.Restart();
    {
        netMessage message(g_netNotifyKillMessageType);
        Dispatch(address, connection, message);
    }
    if (connection < m_connectionCount) {
        nop_8240E6D0("Removing connection:%d", channel.GetId());
        m_usedConnections.Remove(element);
        m_freeConnections.PushBack(element);
        m_connectionsByAddress.Remove(element);
        channel.SetListener(nullptr);
    }
    return true;
}

bool netConnectionManager::CheckConnection(int connection) {
    netConnection* const element = GetUsedConnection(connection);
    if (element == nullptr) {
        PrintInvalidConnection(connection);
        return false;
    }
    const netChannel& channel = element->m_channel;
    const auto maxRetries = static_cast<uint32_t>(channel.GetPolicies().m_maxRetries);
    if (static_cast<uint32_t>(channel.GetMaxSendCount()) <= maxRetries) {
        if (!channel.IsOpening() || static_cast<int32_t>(GetTickCount() - element->m_timeLimit) < 0) {
            return true;
        }
        nop_8240E6D0("Connection attempt for connection:%d failed due to timeout", connection);
    }
    DropConnection(connection, kTimeout);
    return false;
}

// ── sending ─────────────────────────────────────────────────────────────────

bool netConnectionManager::Broadcast(netBitBuffer& message) {
    netPacket packet(m_protocolId, false);
    netBitBuffer copy;
    copy.InitCopy(&message);
    copy.SetHeaderReliable(false);
    copy.SetHeaderBroadcast(true);
    bool isSent = false;
    if (m_pSocket->IsOpen() && m_pSocket->CanBroadcast() && packet.Add(copy)) {
        packet.m_flags |= netPacket::kUnconnected;
        isSent = m_pSocket->SendTo(m_pSocket->GetBroadcastAddress(), &packet, packet.GetSize());
        if (!isSent) {
            nop_8240E6D0("Network error \"%s\"", netSocket::GetErrorText(m_pSocket->GetError()));
        }
    }
    copy.Clear();
    return isSent;
}

bool netConnectionManager::SendUnconnected(const netAddress& address, netBitBuffer& message) {
    netPacket packet(m_protocolId, false);
    packet.Add(message);
    return m_pSocket->SendTo(address, &packet, packet.GetSize());
}

bool netConnectionManager::Send(int connection, netBitBuffer& message, uint32_t flags, uint16_t* sequence) {
    netConnection* const element = GetUsedConnection(connection);
    if (element == nullptr) {
        PrintInvalidConnection(connection);
        return false;
    }
    netChannel& channel = element->m_channel;
    const uint16_t type = message.GetHeaderValue14();
    if (!channel.CanSend()) {
        nop_8240E6D0("Attempt to queue \"%s\":%d to a connection that cannot send", GetNetMessageName(type), type);
        return false;
    }
    if (!channel.Queue(message, flags, sequence)) {
        nop_8240E6D0("Unable to queue \"%s\":%d to connection %d", GetNetMessageName(type), type, connection);
        if ((flags & kReliable) != 0) {
            DropConnection(connection, kNoRoomForMessage);
        }
    } else if ((flags & kSendNow) != 0) {
        SendQueued(connection, (flags & kReliable) != 0 ? netChannel::kReliable : netChannel::kUnreliable);
    }
    return true;
}

void netConnectionManager::SendAll() {
    if (m_pSocket == nullptr || !m_pSocket->IsOpen()) {
        return;
    }
    if (m_sending.Get() == nullptr) {
        m_sending.Start(&m_usedConnections, m_usedConnections.First());
    }
    while (m_sending.Get() != nullptr) {
        SendQueued(m_sending.Get()->m_channel.GetId(), netChannel::kReliable | netChannel::kUnreliable);
        m_sending.Next();
    }
}

void netConnectionManager::SendQueued(int connection, uint32_t kinds) {
    if (m_pSocket == nullptr || !m_pSocket->IsOpen() || !CheckConnection(connection)) {
        return;
    }
    netChannel& channel = GetConnection(connection)->m_channel;
    if (!channel.CanSend() && !channel.IsClosing()) {
        return;
    }
    if (!channel.Send(*m_pSocket, kinds)) {
        nop_8240E6D0("Network error \"%s\"", netSocket::GetErrorText(m_pSocket->GetError()));
        DropConnection(connection, kNetworkError);
    }
    if (channel.IsClosing() && !channel.HasMessages()) {
        KillConnection(connection);
    }
}

// ── receiving ───────────────────────────────────────────────────────────────

void netConnectionManager::Dispatch(const netAddress& from, int connection, netBitBuffer& message) {
    constexpr int kHeaderBits = 8 * netPacket::kMinMessageSize;

    bool isHandled = false;
    SafeList<MessageHandler>::Iterator iterator(m_messageHandlers);
    for (; iterator.Get() != nullptr; iterator.Next()) {
        const MessageHandler& handler = *iterator.Get();
        if (!handler.IsBound()) {
            continue;
        }
        if (message.m_numBits >= kHeaderBits) {
            message.m_readBit = kHeaderBits;
        }
        const uint32_t result = handler(from, connection, message);
        isHandled = isHandled || (result & kMessageHandled) != 0;
        if ((result & kMessageStops) != 0) {
            break;
        }
    }
    if (!isHandled) {
        const uint16_t type = message.GetHeaderValue14();
        const char* const kind = message.IsHeaderBroadcast() ? "BROADCAST"
                                 : message.IsHeaderReliable() ? "RELIABLE"
                                                              : "UNRELIABLE";
        nop_8240E6D0("Received unhandled %s message \"%s\":%d from %d.%d.%d.%d:%d", kind, GetNetMessageName(type),
                     type, from.m_ip >> 24, from.m_ip >> 16 & 0xFF, from.m_ip >> 8 & 0xFF, from.m_ip & 0xFF,
                     from.m_port);
    }
}

bool netConnectionManager::ReceiveMessages(const netAddress& from, netConnection& element, const netPacket& packet,
                                           int count, int& droppedCount) {
    netChannel& channel = element.m_channel;
    const int connection = channel.GetId();
    if (channel.GetListener() != nullptr) {
        channel.GetListener()->OnPacketReceived(connection, packet);
    }
    if (!channel.ReceiveAcknowledgement(packet) || !channel.CanSend()) {
        return false;
    }
    const uint16_t acknowledged = packet.m_acknowledged;
    if (acknowledged != element.m_lastAcknowledged && channel.GetPolicies().m_notifyAcks) {
        netMessage message(g_netNotifyAckMessageType);
        message.AppendUnsigned(acknowledged, 32);
        message.AppendBool(true);
        Dispatch(from, connection, message);
        element.m_lastAcknowledged = acknowledged;
    }

    netBitBuffer message;
    message.InitForMessage();
    bool isMessage = packet.GetFirst(message);
    for (int i = 0; isMessage && i < count && channel.CanSend(); ++i) {
        const bool isAccepted =
            message.IsHeaderReliable() ? channel.ReceiveReliable(message) : channel.ReceiveUnreliable(message);
        const uint16_t type = message.GetHeaderValue14();
        if (!isAccepted) {
            ++droppedCount;
            nop_8240E6D0("S%d: Dropping \"%s\" (%s), id:%d, size:%d, seq:%d", connection, GetNetMessageName(type),
                         message.IsHeaderReliable() ? "R" : "U", type, message.GetHeaderByteLength(),
                         message.GetHeaderSequence());
        } else if (!IsMessage(type, g_netPingMessageType) && !IsMessage(type, g_netPongMessageType)) {
            Dispatch(from, connection, message);
        }
        isMessage = packet.GetNext(message);
    }
    message.Clear();
    return true;
}

bool netConnectionManager::ReceivePacket(const netAddress& from, netPacket& packet, int size, int& droppedCount) {
    if (!packet.Decompress() || !packet.Validate(m_protocolId, size)) {
        return false;
    }
    const int count = packet.m_messageCount;
    netConnection* const element = GetUsedConnection(FindConnection(from));
    if (element != nullptr && (packet.m_flags & netPacket::kUnconnected) == 0) {
        return ReceiveMessages(from, *element, packet, count, droppedCount);
    }

    netBitBuffer message;
    message.InitForMessage();
    bool isMessage = packet.GetFirst(message);
    for (int i = 0; isMessage && i < count; ++i) {
        Dispatch(from, kNoConnection, message);
        isMessage = packet.GetNext(message);
    }
    message.Clear();
    return true;
}

void netConnectionManager::Update() {
    // The queues are sent in between after so many packets, or messages and packets of no use.
    constexpr int kMaxPackets = 20;
    constexpr int kMaxDropped = 5;

    if (!m_pSocket->IsOpen()) {
        return;
    }
    netPacket packet;
    netAddress from;
    int packetCount = 0;
    int droppedCount = 0;
    int size = m_pSocket->ReceiveFrom(from, &packet);
    while (size > 0) {
        if (!ReceivePacket(from, packet, size, droppedCount)) {
            ++droppedCount;
        }
        if (droppedCount >= kMaxDropped || packetCount >= kMaxPackets) {
            packetCount = 0;
            droppedCount = 0;
            SendAll();
        }
        size = m_pSocket->ReceiveFrom(from, &packet);
        ++packetCount;
    }
    if (size < 0) {
        nop_8240E6D0("Network error \"%s\"", netSocket::GetErrorText(m_pSocket->GetError()));
        const int connection = FindConnection(from);
        if (GetUsedConnection(connection) != nullptr) {
            DropConnection(connection, kNetworkError);
        }
    }
}

} // namespace rage
