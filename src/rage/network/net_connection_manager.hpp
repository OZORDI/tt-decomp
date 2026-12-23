/**
 * net_connection_manager.hpp — connections to other consoles over UDP
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * TODO: the classes are not decompiled (0x82412DA0–0x82419350). Only what the sessions use is
 * declared here.
 */
#pragma once

#include <cstdint>

#include "game/network/net_io_bit_buffer.hpp"
#include "rage/intrusive_map.hpp"
#include "rage/safe_list.hpp"

namespace rage {

/** Address in the network, as in a SOCKADDR_IN. */
struct netAddress {
    static constexpr uint32_t kLocalHost = 0x7F000001;

    bool operator<(const netAddress& other) const {
        return m_ip < other.m_ip || (m_ip == other.m_ip && m_port < other.m_port);
    }
    bool IsLocalHost() const;   // @ 0x82416628

    uint32_t m_ip = 0;     // +0x00
    uint16_t m_port = 0;   // +0x04
};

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
    using Function = uint32_t (*)(void* object, const Address* from, int connection, netBitBuffer* message);

    virtual ~netMessageFunctor() = default;

    bool IsBound() const { return m_function != nullptr; }
    uint32_t operator()(const Address& from, int connection, netBitBuffer& message) const {
        return m_function(m_object, &from, connection, &message);
    }

    /** Sets a member function: Bind<T, &T::Method>(object). */
    template <class T, uint32_t (T::*Method)(const Address&, int, netBitBuffer&)> void Bind(T* object) {
        Bind(object, [](void* self, const Address* from, int connection, netBitBuffer* message) {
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

/** State and queues of a connection. The name is ours. Size 0xD0 */
class netChannel {
public:
    enum State : int32_t { kClosed = 0, kOpening = 1, kOpen = 2, kClosing = 3 };
    /** The queues that ChangeAddress() changes. */
    enum Queues : uint32_t { kReliableQueue = 0x01, kUnreliableQueue = 0x02, kAllQueues = 0x03 };

    bool IsClosed() const { return m_state == kClosed; }
    /** Is open or is being opened. @ 0x824172D8 */
    bool CanSend() const;
    /** Also changes the messages that are waiting in queues. True. @ 0x824171C0 */
    bool ChangeAddress(const netAddress& address, uint32_t queues);

    uint8_t    m_unk00[0x50];
    int32_t    m_id;           // +0x50
    netAddress m_address;      // +0x54
    uint8_t    m_unk5C[0x64];
    int32_t    m_state;        // +0xC0  State
    uint8_t    m_unkC4[0x0C];
};

/** Element of the array of connections, size 0xF8 */
struct netConnection {
    uint8_t m_unk00[8];                                 // +0x00
    MapLink<netConnection, netAddress> m_addressLink;   // +0x08
    uint8_t m_unk1C[0x0C];                              // +0x1C
    netChannel m_channel;                               // +0x28
};

/** Only the used part. */
struct netSocket {
    uint8_t  m_unk00[0x0C];
    uint16_t m_port;           // +0x0C
};

/** rage::netConnectionManager, size 0x264 */
class netConnectionManager {
public:
    /** Bits of the flags of a message. */
    enum SendFlags : uint32_t {
        kReliable = 0x01,
        kSendNow  = 0x02,   // does not wait for other messages
    };

    /** vtable @ 0x8206E640 */
    class MessageHandler final : public netMessageFunctor<netAddress> {
    public:
        ~MessageHandler() override { Unregister(); }
        void Unregister() {
            if (m_pManager != nullptr) {
                m_pManager->m_messageHandlers.Remove(this);
                m_pManager = nullptr;
            }
        }

        ListLinks<MessageHandler> m_links;            // +0x0C
        netConnectionManager* m_pManager = nullptr;   // +0x14
    };

    virtual ~netConnectionManager();   // [0] @ 0x82413440, body @ 0x82413490
    bool Init(uint16_t port, int unk5, int unk6, int unk7);   // @ 0x82413538
    void Shutdown();                                 // @ 0x82413680
    void AddHandler(MessageHandler* handler);        // @ 0x82413840
    void RemoveHandler(MessageHandler* handler) {    // inlined in the original
        m_messageHandlers.Remove(handler);
        handler->m_pManager = nullptr;
    }

    /** Adds a message to a queue. @ 0x82414128 */
    bool Send(int connection, netBitBuffer& message, uint32_t flags, uint16_t* sequence);
    /** Sends a message to a console without a connection. @ 0x82414098 */
    bool SendUnconnected(const netAddress& address, netBitBuffer& message);
    /** Sends a message to all consoles in the local network. @ 0x82413F30 */
    bool Broadcast(netBitBuffer& message);
    /** Asks another console for a connection. Returns its number, -1 on failure. @ 0x824139E8 */
    int RequestConnection(const netAddress& address, netBitBuffer* message);
    /** Creates the connection that another console has asked for. @ 0x824138C0 */
    int AcceptConnection(const netAddress& address);
    void CloseConnection(int connection);            // @ 0x82413B78

protected:
    /** The connections that exist, by address. */
    struct AddressMap {
        /** Moves the iterators that are at the connection. @ 0x82415C10 */
        void Remove(netConnection* connection);

        void* m_unk00;   // +0x00  vtable @ 0x820785EC
        IntrusiveMap<netConnection, netAddress, &netConnection::m_addressLink> m_map;   // +0x04
        uint8_t m_unk10[0x0C];   // +0x10  iterators
    };

    /** Null for a wrong number or a connection that is not used. Inlined in the original. */
    netConnection* GetUsedConnection(int connection) const {
        if (connection < 0 || connection >= m_connectionCount) {
            return nullptr;
        }
        netConnection* element = &m_pConnections[connection];
        return element != nullptr && !element->m_channel.IsClosed() ? element : nullptr;
    }

    netSocket* m_pSocket;                          // +0x004
    uint8_t m_unk008[0x1C8];
    SafeList<MessageHandler> m_messageHandlers;    // +0x1D0
    netConnection* m_pConnections;                 // +0x1EC
    uint16_t m_connectionCount;                    // +0x1F0
    uint8_t m_unk1F2[0x3A];
    AddressMap m_connectionsByAddress;             // +0x22C
    uint8_t m_unk248[0x1C];
};

} // namespace rage
