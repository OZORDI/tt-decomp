/**
 * sn_session.hpp — a session of a network game with its members on all consoles
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The functions that change the session only post an event. The state machine handles them one
 * after the other, tells the other consoles and calls the handlers of the game.
 */
#pragma once

#include "rage/at_pool.hpp"
#include "rage/network/hsm.hpp"
#include "rage/network/rl_notifier.hpp"
#include "rage/network/rl_session.hpp"
#include "rage/network/sn_connection_manager.hpp"
#include "rage/network/sn_events.hpp"
#include "rage/network/sn_gamer.hpp"
#include "rage/network/sn_notify.hpp"
#include "rage/network/sn_session_states.hpp"

namespace rage {

class snSessionManager;

/** A gamer that is in a session, size 0x30 */
struct snMember {
    explicit snMember(snGamer* gamer) : m_pGamer(gamer) {}

    snGamer* m_pGamer;                         // +0x00
    MapLink<snMember, netGamerId> m_idLink;    // +0x08  the key at +0x18
};

/** Another console with members of a session, size 0x44 */
struct snPeer {
    static constexpr int kMaxGamers = 4;

    bool HasGamer(const snGamer* gamer) const;       // inlined in the original
    bool AddGamer(snGamer* gamer);                   // inlined in the original
    bool RemoveGamer(const snGamer* gamer);          // @ 0x823E84E8
    const rlPeerDescriptor& GetAddress() const { return m_addressLink.m_key; }

    snGamer* m_gamers[kMaxGamers];                   // +0x00
    int32_t m_gamerCount = 0;                        // +0x10
    MapLink<snPeer, rlPeerDescriptor> m_addressLink;    // +0x14  the key at +0x20
};

/** rage::snSession, vtable @ 0x82072854, size 0x25D0 */
class snSession final : public hsmContext {
public:
    using NotifyCode = snNotifyCode;
    using Notifier = rlNotifier<snSession, snNotifyBase>;
    using MemberMap = IntrusiveMap<snMember, netGamerId, &snMember::m_idLink>;
    using PeerMap = IntrusiveMap<snPeer, rlPeerDescriptor, &snPeer::m_addressLink, rlPeerDescriptorLess>;

    snSession();                                     // @ 0x823E4BC0
    ~snSession() override;                           // [0] @ 0x823EC2D8, body @ 0x823E6750
    void Init(sysMemAllocator* allocator, snSessionManager* manager);   // @ 0x823E6800
    void Shutdown();                                 // @ 0x823E6968
    void Update(int time) override;                  // [1] @ 0x823E7210

    // ── commands ──
    void HostCreate(snGamer* gamer, int32_t type, int32_t publicSlots, int32_t privateSlots,
                    const rlSchema& attributes, uint32_t flags);      // @ 0x823E6AC8
    void GuestCreate(snGamer* gamer, int32_t type, const rlSessionInfo& info, uint32_t flags,
                     bool isRanked);                                  // @ 0x823E6B60
    bool Start();                                                     // @ 0x823E6C08
    bool End();                                                       // @ 0x823E6CB8
    bool Destroy();                                                   // @ 0x823E6D68
    /** Flags of the host's session, rlSession::kChangeableFlags. Inlined in the original. */
    bool ChangePresence(uint32_t flags);
    /** `data` can be null. @ 0x823E6E18 */
    bool Join(snGamer* gamer, int32_t slotType, bool includesPrivate, const netBitBuffer* data);
    bool Leave(snGamer* gamer);                                       // @ 0x823E6F48
    /** The host makes a gamer of another console leave. @ 0x823E6FF8 */
    void Kick(const snGamer* gamer);

    /** The same for all gamers of a console. Inlined in the original. */
    void KickAll(const rlPeerDescriptor& address);
    /** Moves the session to a new host after the present one has gone. Inlined in the original. */
    bool Migrate(const rlPeerDescriptor& newHost);

    // ── state ──
    bool Exists() const { return m_session.Exists(); }
    bool IsHost() const { return m_session.IsHost(); }
    rlSession& GetOnlineSession() { return m_session; }
    const rlSession& GetOnlineSession() const { return m_session; }
    const rlSessionInfo& GetInfo() const { return m_session.GetInfo(); }
    snConnectionManager& GetConnections() const { return *m_pConnections; }
    uint64_t GetNonce() const { return m_nonce; }
    snGamer* GetFirstGamer() const { return m_pFirstGamer; }
    const rlPeerDescriptor& GetHostAddress() const {
        return IsHost() ? m_pFirstGamer->GetAddress() : m_hostAddress;
    }
    /** Number of members on a console. @ 0x823E70D0 */
    int GetGamerCount(const rlPeerDescriptor& address) const;
    /** Gets the members on another console; returns their number. @ 0x823E7178 */
    int GetGamers(const rlPeerDescriptor& address, snGamer** gamers, int maxCount) const;
    const MemberMap& GetMembers() const { return m_members; }
    const PeerMap& GetPeers() const { return m_peers; }
    snGamer* FindMember(const netGamerId& id) const {
        const snMember* member = m_members.Find(id);
        return member != nullptr ? member->m_pGamer : nullptr;
    }
    bool HasMember(const netGamerId& id) const { return m_members.Find(id) != nullptr; }
    /** True while a command is executed. @ 0x823E71F0 */
    bool IsBusy() const { return m_busyCount > 0; }

    // ── for the states ──
    Notifier& GetNotifier() { return m_notifier; }
    void AddHandler(Notifier::NotifyHandler* handler) { m_notifier.Add(handler); }   // @ 0x822EDAD8
    void Notify(snNotifyCode code, snNotifyBase* argument = nullptr) { m_notifier.Notify(this, code, argument); }
    /** Handles an event at once, or not at all during a transition. Inlined in the original. */
    void DispatchNow(const hsmEvent& event) {
        if (!IsInTransition()) {
            Dispatch(&event);
        }
    }
    void BeginCommand() { ++m_busyCount; }
    void EndCommand() { --m_busyCount; }
    void SetFirstGamer(snGamer* gamer) { m_pFirstGamer = gamer; }
    void OnCreated(snGamer* firstGamer, uint64_t nonce);   // inlined in the original
    /** Gets the address of the host from the online session. @ 0x823E2508 */
    void UpdateHostAddress();
    void SendAddGamer(const snGamer& gamer);         // @ 0x823E7310; to all but that gamer
    void SendRemoveGamer(const snGamer& gamer);      // @ 0x823E7458
    void SendArbRegisterReply(bool hasSucceeded);    // @ 0x823E75E8
    /** Adds a gamer of another console. Null on failure. @ 0x823E7F48 */
    snGamer* AddRemoteGamer(const netGamerId& id, const char* name, const rlPeerDescriptor& address,
                            const netBitBuffer* data);
    bool AddLocalGamer(snGamer* gamer);              // inlined in the original
    bool InsertMember(snGamer* gamer);               // @ 0x823E8108
    /** Closes the connection with a console after its last member. @ 0x823E81C0 */
    bool RemoveMember(const netGamerId& id);
    void RemoveAllMembers();                         // inlined in the original
    snPeer* AddPeer(const rlPeerDescriptor& address);   // @ 0x823E82E8
    bool RemovePeer(const rlPeerDescriptor& address);   // @ 0x823E8410

private:
    /** Messages of the other consoles. @ 0x823E76E0, called by 0x823EB130 */
    uint32_t HandleMessage(const rlPeerDescriptor& from, int connection, netBitBuffer& message);
    // These are inlined in the original.
    uint32_t HandleGuestMessage(uint32_t id, const rlPeerDescriptor& from, netBitBuffer& message);
    uint32_t HandleConfigRequest(const rlPeerDescriptor& from, netBitBuffer& message);
    uint32_t HandleHostMessage(uint32_t id, netBitBuffer& message);
    bool HasNonce(netBitBuffer& message) const;
    void BroadcastAbout(const snGamer& gamer, netBitBuffer& message);

    Notifier m_notifier;                             // +0x006C
    snConnectionManager::MessageHandler m_messageHandler;   // +0x0088
    snSessionManager* m_pManager = nullptr;          // +0x00A0
    snConnectionManager* m_pConnections = nullptr;   // +0x00A4
    uint64_t m_nonce = 0;                            // +0x00A8  same on all consoles
    rlPeerDescriptor m_hostAddress;                     // +0x00B0  only set for guests
    hsmEventQueue m_commands;                        // +0x00D4
    rlSession m_session;                             // +0x00E8
    atPoolBase* m_pMemberPool = nullptr;             // +0x0EA8
    MemberMap m_members;                             // +0x0EAC
    atPoolBase* m_pPeerPool = nullptr;               // +0x0EB8
    PeerMap m_peers;                                 // +0x0EBC
    snGamer* m_pFirstGamer = nullptr;                // +0x0EC8  the one that has created the session
    int32_t m_localGamerCount = 0;                   // +0x0ECC
    snRoot m_root;                                   // +0x0ED0
    int32_t m_busyCount = 0;                         // +0x25C8
    uint8_t m_isInitialized : 1 = 0;                 // +0x25CC  bit 7
};

} // namespace rage
