/**
 * net_connection_manager.hpp — connections to other consoles over UDP
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A connection starts with a reliable message to another console. That console accepts the
 * connection and answers with a reliable message, too.
 */
#pragma once

#include <cstdint>

#include "game/network/net_io_bit_buffer.hpp"
#include "platform/layout.h"
#include "rage/at_array.hpp"
#include "rage/intrusive_map.hpp"
#include "rage/network/net_address.hpp"
#include "rage/network/net_channel.hpp"
#include "rage/network/net_hardware.hpp"
#include "rage/safe_list.hpp"
#include "rage/safe_map.hpp"

extern "C" uint32_t GetTickCount(void);   // @ 0x82566F98

namespace rage {

/** A random number for sessions and requests. @ 0x82416650 */
uint64_t CreateNonce();

/** What a handler has done with a message; the results of all handlers are combined. */
enum netMessageResult : uint32_t {
    kMessageIgnored = 0,
    kMessageStops   = 1,   // other handlers do not get it
    kMessageHandled = 2,
};

/** A function for messages, with the object that it belongs to. rage::atFunctor3 in the original. */
template <class Address> class netMessageFunctor {
public:
    using Function = uint32_t (*)(void* object, const Address* from, int connection, datBitBuffer* message);

    virtual ~netMessageFunctor() = default;

    bool IsBound() const { return m_function != nullptr; }
    uint32_t operator()(const Address& from, int connection, datBitBuffer& message) const {
        return m_function(m_object, &from, connection, &message);
    }

    /** Sets a member function: Bind<T, &T::Method>(object). */
    template <class T, uint32_t (T::*Method)(const Address&, int, datBitBuffer&)> void Bind(T* object) {
        Bind(object, [](void* self, const Address* from, int connection, datBitBuffer* message) {
            return (static_cast<T*>(self)->*Method)(*from, connection, *message);
        });
    }
    void Bind(void* object, Function function) {
        m_object = object;
        m_function = function;
    }

private:
    void* m_object = nullptr;        // +0x04
    Function m_function = nullptr;   // +0x08
};

/** rage::netConnectionManager, size 0x264, vtable @ 0x820785BC */
class netConnectionManager {
public:
    static constexpr int kNoConnection = -1;

    /** A connection, size 0xF8. */
    struct CxnRecord {
        CxnRecord() = default;                          // @ 0x82413160

        ListLinks<CxnRecord> m_links;                   // +0x00
        MapLink<CxnRecord, netAddress> m_addressLink;   // +0x08
        uint32_t m_timeLimit = 0;                           // +0x1C  for the answer to a request
        uint16_t m_lastAcknowledged = 0;                    // +0x20  the last that a message was made for
        netChannel m_channel;                               // +0x28
    };

    /** Bits of the flags of a message. */
    enum SendFlags : uint32_t {
        kReliable = netChannel::kReliable,
        kSendNow  = 0x02,   // does not wait for other messages
    };
    /** Why a connection was dropped, in netNotifyDropMessage. */
    enum DropReason : uint32_t {
        kNetworkError = 0,
        kNoRoomForMessage = 1,
        kTimeout = 2,
    };

    /** vtable @ 0x8206E640 */
    class MessageHandler final : public netMessageFunctor<netAddress> {
    public:
        MessageHandler() = default;                    // @ 0x823DA620
        ~MessageHandler() override { Unregister(); }   // @ 0x823A9B20
        void Unregister() {
            if (m_pManager != nullptr) {
                m_pManager->m_messageHandlers.Remove(this);
                m_pManager = nullptr;
            }
        }

        ListLinks<MessageHandler> m_links;            // +0x0C
        netConnectionManager* m_pManager = nullptr;   // +0x14
    };

    netConnectionManager() = default;                // @ 0x824131D8
    netConnectionManager(const netConnectionManager&) = delete;
    netConnectionManager& operator=(const netConnectionManager&) = delete;
    virtual ~netConnectionManager();                 // [0] @ 0x82413440, body @ 0x82413490

    /** The protocol id has to be the same on all consoles. @ 0x82413538 */
    bool Init(uint16_t port, int maxConnections, int maxMessages, uint16_t protocolId);
    void Shutdown();                                 // @ 0x82413680
    /** Receives what has come and sends some of the queues. @ 0x824145E0 */
    void Update();
    /** Sends the queues of all connections. @ 0x824143D8 */
    void SendAll();

    /** For every frame: receives and sends everything. Inlined in the original. */
    void UpdateAndSend() {
        Update();
        SendAll();
        if (m_pListener != nullptr) {
            m_pListener->OnUpdate(GetTickCount());
        }
    }

    void AddHandler(MessageHandler* handler);        // @ 0x82413840
    void RemoveHandler(MessageHandler* handler) {    // inlined in the original
        m_messageHandlers.Remove(handler);
        handler->m_pManager = nullptr;
    }

    // ── connections ──
    /** Asks another console for a connection. Returns its number, -1 on failure. @ 0x824139E8 */
    int RequestConnection(const netAddress& address, datBitBuffer* message);
    /** Creates the connection that another console has asked for. @ 0x824138C0 */
    int AcceptConnection(const netAddress& address);
    /** Sends what is left first. False if there is no such connection. @ 0x82413B78 */
    bool CloseConnection(int connection);
    bool IsOpen(int connection) const;               // @ 0x82413D88
    /**
     * Average time to the other console in milliseconds, 0 before the first measurement, -1 if it is not
     * measured. @ 0x82413E00
     */
    int32_t GetPing(int connection) const;
    /** kNoConnection if there is none. @ 0x82413E80 */
    int FindConnection(const netAddress& address);
    /** Also for the connections that will be created. Inlined in 0x82391C30. */
    void SetPolicies(const netChannelPolicies& policies);
    void SetConnectionPolicies(int connection, const netChannelPolicies& policies);   // @ 0x82413758
    /** Null if there is no such connection. @ 0x824137D0 */
    const netChannelPolicies* GetConnectionPolicies(int connection) const;

    // ── messages ──
    /**
     * Adds a message to a queue. False if the connection cannot send. A connection without room for
     * a reliable message is dropped; the result is true. @ 0x82414128
     */
    bool Send(int connection, datBitBuffer& message, uint32_t flags, uint16_t* sequence);
    /** Sends a message to a console without a connection. @ 0x82414098 */
    bool SendUnconnected(const netAddress& address, datBitBuffer& message);
    /** Sends a message to all consoles in the local network. @ 0x82413F30 */
    bool Broadcast(datBitBuffer& message);

protected:
    using AddressMap = atSafeInBinTree<CxnRecord, netAddress, &CxnRecord::m_addressLink>;

    /** Null for a wrong number or a connection that is not used. Inlined in the original. */
    CxnRecord* GetUsedConnection(int connection) const {
        if (connection < 0 || connection >= m_connections.GetCount()) {
            return nullptr;
        }
        auto* const element = const_cast<CxnRecord*>(&m_connections[connection]);
        return element != nullptr && !element->m_channel.IsClosed() ? element : nullptr;
    }

private:
    void CreateConnections(int count);               // @ 0x824142B8
    CxnRecord* GetConnection(int connection) const;   // @ 0x82414E08, the same as GetUsedConnection()
    int AddConnection(const netAddress& address);    // @ 0x82414B78
    /** Drops a connection that does not answer. False if there is no connection. @ 0x82414D08 */
    bool CheckConnection(int connection);
    void SendQueued(int connection, uint32_t kinds);   // @ 0x824144A8  netChannel::Kinds
    void DropConnection(int connection, uint32_t reason);   // @ 0x82415280
    bool KillConnection(int connection);             // @ 0x82414E58

    /** Two parts of Update(). False if the packet is of no use. */
    bool ReceivePacket(const netAddress& from, netPacket& packet, int size, int& droppedCount);
    bool ReceiveMessages(const netAddress& from, CxnRecord& element, const netPacket& packet, int count,
                         int& droppedCount);
    /** Calls the handlers. @ 0x82415048 */
    void Dispatch(const netAddress& from, int connection, datBitBuffer& message);

protected:
    netSocket* m_pSocket = nullptr;                // +0x004
    netHardware m_hardware;                        // +0x008
    netChannelListener* m_pListener = nullptr;     // +0x1B4  for all new channels; nothing sets it
    netChannelPolicies m_policies;                 // +0x1B8  of new channels
    atSafeDLListSimple<MessageHandler> m_messageHandlers;    // +0x1D0
    atArray<CxnRecord> m_connections;          // +0x1EC  destructor @ 0x82415618
    atSafeDLListSimple<CxnRecord> m_freeConnections;     // +0x1F4
    atSafeDLListSimple<CxnRecord> m_usedConnections;     // +0x210
    AddressMap m_connectionsByAddress;             // +0x22C
private:
    atSafeDLListSimple<CxnRecord>::Iterator m_sending;   // +0x248  of SendAll()
    netMessagePool m_messages;                     // +0x25C
    uint16_t m_protocolId = 0;                     // +0x260
    uint8_t m_isInitialized : 1 = 0;               // +0x262
};

TT_ASSERT_SIZE(atSafeDLListSimple<netConnectionManager::CxnRecord>, 0x1C);
TT_ASSERT_SIZE(atSafeDLListSimple<netConnectionManager::CxnRecord>::Iterator, 0x14);
TT_ASSERT_SIZE(netConnectionManager, 0x264);

} // namespace rage
