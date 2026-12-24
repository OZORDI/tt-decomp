/**
 * sn_session.cpp — a session of a network game: life, commands and members
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage/network/sn_session.hpp"

#include <new>

#include "rage/network/sn_session_manager.hpp"

extern "C" void rage_DebugLog(const char* format, ...);   // debug output, empty in the shipped game

namespace rage {

// ── snPeer ──────────────────────────────────────────────────────────────────

bool snPeer::HasGamer(const snGamer* gamer) const {
    for (const snGamer* other : m_gamers) {   // also the places that are not in use
        if (other == gamer) {
            return true;
        }
    }
    return false;
}

bool snPeer::AddGamer(snGamer* gamer) {
    if (m_gamerCount >= kMaxGamers || HasGamer(gamer)) {
        return false;
    }
    m_gamers[m_gamerCount] = gamer;
    ++m_gamerCount;
    return true;
}

/** snPeer::RemoveGamer @ 0x823E84E8 | size: 0x70 */
bool snPeer::RemoveGamer(const snGamer* gamer) {
    for (int i = 0; i < m_gamerCount; ++i) {
        if (m_gamers[i] == gamer) {
            --m_gamerCount;
            m_gamers[i] = m_gamers[m_gamerCount];
            m_gamers[m_gamerCount] = nullptr;
            return true;
        }
    }
    return false;
}

// ── life ────────────────────────────────────────────────────────────────────

/** snSession::snSession @ 0x823E4BC0 | size: 0x130 */
snSession::snSession() { m_messageHandler.Bind<snSession, &snSession::HandleMessage>(this); }

/** snSession::~snSession [vtable slot 0] body @ 0x823E6750 | size: 0xB0 */
snSession::~snSession() { Shutdown(); }

/** snSession::Init @ 0x823E6800 | size: 0x168 */
void snSession::Init(rageAllocator* allocator, snSessionManager* manager) {
    constexpr int kMaxMembers = 32, kMaxPeers = 32;
    rage_DebugLog("Initializing session");
    m_root.InitRoot(this, &m_root);
    hsmContext::Start(allocator, &m_root);
    m_commands.Init(allocator);
    m_pManager = manager;
    m_pConnections = &manager->GetConnections();
    m_pMemberPool = new atPoolBase(sizeof(snMember), kMaxMembers);
    m_members.Clear();
    m_pPeerPool = new atPoolBase(sizeof(snPeer), kMaxPeers);
    m_peers.Clear();
    m_session.Reset();
    m_pConnections->AddHandler(&m_messageHandler);
    m_isInitialized = 1;
    EnterRoot();
}

/** snSession::Shutdown @ 0x823E6968 | size: 0x160 */
void snSession::Shutdown() {
    if (!m_isInitialized) {
        return;
    }
    rage_DebugLog("Shutting down session");
    m_pConnections->RemoveHandler(&m_messageHandler);
    RemoveAllMembers();
    m_commands.Clear();
    m_commands.Init(nullptr);
    m_root.Reset();
    hsmContext::Shutdown();
    m_session.Shutdown();
    m_pConnections = nullptr;
    m_members.Clear();
    delete m_pMemberPool;
    m_pMemberPool = nullptr;
    m_peers.Clear();
    delete m_pPeerPool;
    m_pPeerPool = nullptr;
    m_pManager = nullptr;
    m_pFirstGamer = nullptr;
    m_localGamerCount = 0;
    m_busyCount = 0;
    m_isInitialized = 0;
}

/** snSession::Update [vtable slot 1] @ 0x823E7210 | size: 0x98 */
void snSession::Update(int time) {
    m_session.Update();
    while (!IsBusy()) {
        const hsmEvent* command = m_commands.Pop();
        if (command == nullptr) {
            break;
        }
        DispatchNow(*command);
    }
    hsmContext::Update(time);
}

// ── commands ────────────────────────────────────────────────────────────────

/** snSession::HostCreate @ 0x823E6AC8 | size: 0x98 */
void snSession::HostCreate(snGamer* gamer, int32_t type, int32_t publicSlots, int32_t privateSlots,
                           const rlSchema& attributes, uint32_t flags) {
    m_commands.Post(EvtHostCreate(gamer, type, publicSlots, privateSlots, attributes, flags));
}

/** snSession::GuestCreate @ 0x823E6B60 | size: 0xA8 */
void snSession::GuestCreate(snGamer* gamer, int32_t type, const rlSessionInfo& info, uint32_t flags,
                            bool isRanked) {
    m_commands.Post(EvtGuestCreate(gamer, type, info, flags, isRanked));
}

/** snSession::Start @ 0x823E6C08 | size: 0xB0 */
bool snSession::Start() { return m_commands.Post(EvtStart()); }

/** snSession::End @ 0x823E6CB8 | size: 0xB0 */
bool snSession::End() { return m_commands.Post(EvtEnd()); }

/** snSession::Destroy @ 0x823E6D68 | size: 0xB0 */
bool snSession::Destroy() { return m_commands.Post(EvtDestroy()); }

bool snSession::ChangePresence(uint32_t flags) {
    EvtChangePresence event;
    event.m_flags = flags;
    return m_commands.Post(event);   // @ 0x823EB950
}

/** snSession::Join @ 0x823E6E18 | size: 0x130 */
bool snSession::Join(snGamer* gamer, int32_t slotType, bool unk, const netBitBuffer* data) {
    return m_commands.Post(EvtJoin(gamer, slotType, unk, data));
}

/** snSession::Leave @ 0x823E6F48 | size: 0xB0 */
bool snSession::Leave(snGamer* gamer) { return m_commands.Post(EvtLeave(gamer)); }

/** snSession::Kick @ 0x823E6FF8 | size: 0x70 */
void snSession::Kick(const snGamer* gamer) {
    snLeaveInfo info;
    info.m_gamerId = gamer->GetId();
    info.m_nonce = m_nonce;
    m_commands.Post(EvtLeaveRequest(info));
}

bool snSession::Migrate(const rlPeerAddress& newHost) {
    return m_commands.Post(EvtMigrateSession(newHost));
}

void snSession::KickAll(const rlPeerAddress& address) {
    snGamer* gamers[snPeer::kMaxGamers];   // allocated for `count` gamers in the original
    const int count = GetGamerCount(address);
    if (count <= 0 || GetGamers(address, gamers, count) != count) {
        return;   // nobody, or this console
    }
    for (int i = 0; i < count; ++i) {
        Kick(gamers[i]);
    }
}

// ── state ───────────────────────────────────────────────────────────────────

/** snSession::UpdateHostAddress @ 0x823E2508 | size: 0x78 */
void snSession::UpdateHostAddress() {
    m_hostAddress = {};
    if (Exists() && !IsHost()) {
        m_hostAddress.m_address = GetInfo().m_session.hostAddress;
    }
}

void snSession::OnCreated(snGamer* firstGamer, uint64_t nonce) {
    m_pFirstGamer = firstGamer;
    m_nonce = nonce;
    UpdateHostAddress();
}

/** snSession::GetGamerCount @ 0x823E70D0 | size: 0xA8 */
int snSession::GetGamerCount(const rlPeerAddress& address) const {
    if (m_pFirstGamer->GetAddress().IsSameConsole(address)) {
        return m_localGamerCount;
    }
    const snPeer* peer = m_peers.Find(address);
    return peer != nullptr ? peer->m_gamerCount : 0;
}

/** snSession::GetGamers @ 0x823E7178 | size: 0x78 */
int snSession::GetGamers(const rlPeerAddress& address, snGamer** gamers, int maxCount) const {
    const snPeer* peer = m_peers.Find(address);
    if (peer == nullptr) {
        return 0;
    }
    for (int i = 0; i < peer->m_gamerCount && i < maxCount; ++i) {
        gamers[i] = peer->m_gamers[i];
    }
    return peer->m_gamerCount;
}

// ── members ─────────────────────────────────────────────────────────────────

/** snSession::AddRemoteGamer @ 0x823E7F48 | size: 0x1C0 */
snGamer* snSession::AddRemoteGamer(const netGamerId& id, const char* name, const rlPeerAddress& address,
                                   const netBitBuffer* data) {
    snGamer* gamer = m_pManager->FindGamer(id);
    if (gamer == nullptr) {
        gamer = m_pManager->CreateRemoteGamer(id, name, address, data);
        if (gamer == nullptr) {
            rage_DebugLog("Error allocating gamer:%s", name);
            return nullptr;
        }
    }
    gamer->Retain();

    snPeer* peer = m_peers.Find(address);
    if (peer == nullptr) {
        peer = AddPeer(address);
    }
    if (peer == nullptr) {
        rage_DebugLog("Error creating peer");
    } else {
        if (!peer->AddGamer(gamer)) {
            rage_DebugLog("Error adding gamer to peer");
        } else if (InsertMember(gamer)) {
            return gamer;
        } else {
            rage_DebugLog("Error inserting gamer into map");
            peer->RemoveGamer(gamer);
        }
        if (peer->m_gamerCount == 0) {
            RemovePeer(address);
        }
    }
    gamer->Release();
    return nullptr;
}

bool snSession::AddLocalGamer(snGamer* gamer) {
    if (!InsertMember(gamer)) {
        return false;
    }
    ++m_localGamerCount;
    gamer->Retain();
    return true;
}

/** snSession::InsertMember @ 0x823E8108 | size: 0xB8 */
bool snSession::InsertMember(snGamer* gamer) {
    if (HasMember(gamer->GetId()) || !m_pMemberPool->HasFree()) {
        return false;
    }
    snMember* member = new (m_pMemberPool->Allocate()) snMember(gamer);
    return m_members.Insert(gamer->GetId(), member);
}

/** snSession::RemoveMember @ 0x823E81C0 | size: 0x128 */
bool snSession::RemoveMember(const netGamerId& id) {
    snMember* member = m_members.Find(id);
    if (member == nullptr) {
        return false;
    }
    snGamer* gamer = member->m_pGamer;
    if (gamer->IsLocal()) {
        --m_localGamerCount;
    } else {
        const rlPeerAddress& address = gamer->GetAddress();
        snPeer* peer = m_peers.Find(address);
        if (peer != nullptr && peer->HasGamer(gamer)) {
            peer->RemoveGamer(gamer);
            if (peer->m_gamerCount == 0) {
                RemovePeer(address);
            }
        }
    }
    gamer->Release();
    m_members.Remove(member);
    m_pMemberPool->Free(member);
    return true;
}

void snSession::RemoveAllMembers() {
    while (m_members.GetCount() != 0) {
        RemoveMember(m_members.First()->m_pGamer->GetId());
    }
}

/** snSession::AddPeer @ 0x823E82E8 | size: 0x128 */
snPeer* snSession::AddPeer(const rlPeerAddress& address) {
    if (!m_pPeerPool->HasFree()) {
        rage_DebugLog("Attempt to allocate too many peers");
        return nullptr;
    }
    snPeer* peer = new (m_pPeerPool->Allocate()) snPeer;
    m_peers.Insert(address, peer);
    if (m_pConnections->Open(snConnectionManager::kAccept, address, this, nullptr) == nullptr) {
        rage_DebugLog("Error opening connection to peer");
        RemovePeer(address);
        return nullptr;
    }
    return peer;
}

/** snSession::RemovePeer @ 0x823E8410 | size: 0xD8 */
bool snSession::RemovePeer(const rlPeerAddress& address) {
    snPeer* peer = m_peers.Find(address);
    if (peer != nullptr) {
        if (m_pConnections->IsConnected(address, this)) {
            m_pConnections->Close(address, this);
        }
        m_peers.Remove(peer);
        peer->m_addressLink.m_key = {};
        m_pPeerPool->Free(peer);
    }
    return true;
}

} // namespace rage
