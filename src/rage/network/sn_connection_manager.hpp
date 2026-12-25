/**
 * sn_connection_manager.hpp — connections between the consoles of the sessions
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Two sessions can have members on the same console; they share one connection. It is closed when
 * its last session does not need it any more.
 */
#pragma once

#include "rage/at_pool.hpp"
#include "rage/network/net_connection_manager.hpp"
#include "rage/network/rl_gamer_id.hpp"

namespace rage {

class snSession;

/** A connection that sessions use. rage::snConnection, size 0x58 */
class snConnection {
public:
    static constexpr int kMaxOwners = 4;

    int GetId() const { return m_idLink.m_key; }
    const rlPeerDescriptor& GetAddress() const { return m_addressLink.m_key; }

    // The functions for the sessions are inlined in the original.
    bool HasOwner(const snSession* session) const;
    bool AddOwner(snSession* session);
    void RemoveOwner(const snSession* session);

    uint32_t   m_serial = 0;                              // +0x00
    snSession* m_owners[kMaxOwners] = {};                 // +0x04
    int32_t    m_ownerCount = 0;                          // +0x14
    MapLink<snConnection, rlPeerDescriptor> m_addressLink;   // +0x18  the key at +0x24
    MapLink<snConnection, int32_t> m_idLink;              // +0x48  the key at +0x54, -1 for none
};

/** rage::snConnectionManager, vtable @ 0x82071F24, size 0x2C0 */
class snConnectionManager : public netConnectionManager {
public:
    enum OpenMode : int { kRequest = 0, kAccept = 2 };

    /** Gets the messages of all connections. vtable @ 0x8205C750 */
    class MessageHandler final : public atFunctor3<uint32_t, const rlPeerDescriptor&, int, datBitBuffer&> {
    public:
        MessageHandler() = default;                  // @ 0x822EDA08
        virtual ~MessageHandler() { Unregister(); }    // [0] @ 0x822EDA60
        void Unregister() {
            if (m_pManager != nullptr) {
                m_pManager->m_sessionHandlers.Remove(this);
                m_pManager = nullptr;
            }
        }

        ListLinks<MessageHandler> m_links;           // +0x0C
        snConnectionManager* m_pManager = nullptr;   // +0x14  null while not registered
    };

    snConnectionManager() {                          // @ 0x823DA678
        m_messageHandler.Bind<snConnectionManager, &snConnectionManager::DispatchMessage>(this);
    }
    ~snConnectionManager() override = default;       // [0] @ 0x823DA748, body @ 0x823DA798
    void Shutdown();                                 // @ 0x823DA828

    /** The new handler gets the messages before the others. @ 0x823DA940 */
    void AddHandler(MessageHandler* handler);
    void RemoveHandler(MessageHandler* handler) {   // inlined in the original
        m_sessionHandlers.Remove(handler);
        handler->m_pManager = nullptr;
    }

    /** Connects a session with another console. Null on failure. @ 0x823DB2D8 */
    snConnection* Open(OpenMode mode, const rlPeerDescriptor& address, snSession* session, datBitBuffer* message);
    /** The session no longer needs its connection. @ 0x823DA9B8 */
    void Close(const rlPeerDescriptor& address, snSession* session);
    bool IsConnected(const rlPeerDescriptor& address, const snSession* session) const;   // @ 0x823DAAF0
    snConnection* Find(const rlPeerDescriptor& address) const { return m_byAddress.Find(address); }

    /** Finds out how to reach a console in the network of a session. @ 0x823DAA40 */
    bool Resolve(const rlPeerDescriptor& address, const snSession& session, netAddress& result) const;
    /**
     * Uses the network of the session that a connection belongs to first. Needed when that session
     * has changed. `queues` are netChannel::Queues. @ 0x823DAC10
     */
    void UpdateAddress(const rlPeerDescriptor& address, uint32_t queues);
    void UpdateAddresses(uint32_t queues);           // @ 0x823DAB78

    /** Sends to all consoles but some. The flags are SendFlags. @ 0x823DAD10 */
    void Broadcast(datBitBuffer& message, const rlPeerDescriptor* exceptions, int exceptionCount, uint32_t flags);
    /** Sends a reliable message. @ 0x823DAE48 */
    bool SendTo(const rlPeerDescriptor& address, datBitBuffer& message);
    /** False if the connection does not exist or is closing. @ 0x823DAEA0 */
    bool SendTo(int connection, datBitBuffer& message, uint32_t flags, uint16_t* sequence);

    /** Handles the messages of the base class. @ 0x823DB580, called by 0x823DCE40 */
    uint32_t DispatchMessage(const netAddress& from, int connection, datBitBuffer& message);

    /** In front of everything: called by snSessionManager::Init. Inlined in the original. */
    void Init(void* owner, uint16_t port);

private:
    void RemoveOwner(const rlPeerDescriptor& address, snSession* session);   // @ 0x823DAF60
    snConnection* AddConnection(const rlPeerDescriptor& address, int connection);   // @ 0x823DB0E0
    bool FreeConnection(snConnection* connection);                        // @ 0x823DB200
    bool AddOwner(const rlPeerDescriptor& address, snSession* session);      // inlined in the original
    void OnConnectionKilled(int connection);                              // inlined in the original

    netConnectionManager::MessageHandler m_messageHandler;   // +0x264
    atInBinTree<snConnection, rlPeerDescriptor, &snConnection::m_addressLink, rlPeerDescriptorLess> m_byAddress;   // +0x27C
    atInBinTree<snConnection, int32_t, &snConnection::m_idLink> m_byId;   // +0x288
    atPoolBase* m_pPool = nullptr;                   // +0x294
    uint32_t m_nextSerial = 1;                       // +0x298  never 0
    void* m_pOwner = nullptr;                        // +0x29C  the session manager
    atSafeDLListSimple<MessageHandler> m_sessionHandlers;      // +0x2A0
    uint8_t m_isInitialized : 1 = 0;                 // +0x2BC  bit 7
};

} // namespace rage
