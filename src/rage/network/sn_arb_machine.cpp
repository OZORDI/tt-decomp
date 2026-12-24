/**
 * sn_arb_machine.cpp — part of the state machine of a session that registers it for arbitration
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage/network/sn_arb_machine.hpp"

#include "rage/network/sn_session.hpp"

extern "C" void rage_DebugLog(const char* format, ...);   // debug output, empty in the shipped game

namespace rage {

/** The host waits for the guests. */
void snArbMachine::StartWaiting() {
    constexpr int kTimeoutMs = 10000;
    m_peerCount = m_pSession->GetPeers().GetCount();
    m_replyCount = 0;
    m_registeredCount = 0;
    m_messageHandler.Bind<snArbMachine, &snArbMachine::OnMessage>(this);
    m_pSession->GetConnections().AddHandler(&m_messageHandler);
    if (SendRegisterRequest()) {
        SetTimeout(kTimeoutMs);
    } else {
        Post(EvtArbRegisterFailed());
    }

    Peer* entry = m_peers;
    for (const snPeer* peer = m_pSession->GetPeers().First(); peer != nullptr;
         peer = snSession::PeerMap::Next(peer)) {
        entry->m_address = peer->GetAddress();
        entry->m_hasReplied = 0;
        entry->m_isRegistered = 0;
        ++entry;
    }
}

/** snArbMachine::OnEnter [vtable slot 14] @ 0x823F32B8 | size: 0x1F0 */
void snArbMachine::OnEnter() {
    m_sessionHandler.Bind<snArbMachine, &snArbMachine::OnNotify>(this);
    m_sessionHandler.Register(m_pSession->GetOnlineSession().GetNotifier());
    m_peerCount = 0;
    m_replyCount = 0;
    m_registeredCount = 0;
    if (m_pSession->IsHost() && m_pSession->GetPeers().GetCount() != 0) {
        StartWaiting();
    } else if (!m_pSession->GetOnlineSession().RegisterForArbitration()) {
        Post(EvtArbRegisterFailed());
    }
}

/** snArbMachine::OnExit [vtable slot 15] @ 0x823F34A8 | size: 0x70 */
void snArbMachine::OnExit() {
    m_pSession->GetOnlineSession().GetNotifier().Remove(&m_sessionHandler);
    m_sessionHandler.m_pNotifier = nullptr;
    if (m_messageHandler.m_pManager != nullptr) {
        m_pSession->GetConnections().RemoveHandler(&m_messageHandler);
    }
}

/** snArbMachine::OnEvent [vtable slot 12] @ 0x823F3518 | size: 0xE8 */
void snArbMachine::OnEvent(const hsmEvent& event, bool& isHandled) {
    isHandled = true;
    if (event.GetType() == hsmEvent::kTimeout) {
        m_pSession->GetOnlineSession().Cancel();
        Post(EvtArbRegisterFailed());
    } else {
        isHandled = false;
    }
}

/** snArbMachine::SendRegisterRequest @ 0x823F3600 | size: 0xD0 */
bool snArbMachine::SendRegisterRequest() {
    snMessage message(g_snNetMsgArbRegisterRequestType, m_pSession->GetNonce());
    m_pSession->GetConnections().Broadcast(message, nullptr, 0, snConnectionManager::kReliable);
    return true;
}

void snArbMachine::OnReply(const rlPeerAddress& from, bool isRegistered) {
    for (int i = 0; i < m_peerCount; ++i) {
        Peer& peer = m_peers[i];
        if (from.IsSameConsole(peer.m_address) && !peer.m_hasReplied) {
            peer.m_hasReplied = 1;
            peer.m_isRegistered = isRegistered;
            ++m_replyCount;
            if (isRegistered) {
                rage_DebugLog("Peer registered for arbitration");
                ++m_registeredCount;
            } else {
                rage_DebugLog("Peer failed to register for arbitration");
            }
            break;
        }
    }
}

/** snArbMachine::OnMessage @ 0x823F36D0 | size: 0x248, called by 0x823F3C80 */
uint32_t snArbMachine::OnMessage(const rlPeerAddress& from, int /*connection*/, netBitBuffer& message) {
    if (!IsMessage(message, g_snNetMsgArbRegisterReplyType) || !m_pSession->IsHost()) {
        return kMessageIgnored;
    }
    uint32_t isRegistered = 0;
    uint64_t nonce = 0;   // the original does not initialise these two
    if (message.ReadU32(&isRegistered, 1)) {
        message.ReadU64(&nonce);
    }
    if (nonce != m_pSession->GetNonce()) {
        return kMessageIgnored;
    }
    if (m_replyCount < m_peerCount) {
        OnReply(from, isRegistered != 0);
        if (m_replyCount == m_peerCount) {
            if (m_registeredCount != m_peerCount) {
                rage_DebugLog("Some peers failed to register for arbitration");
                Post(EvtArbRegisterFailed());
            } else if (!m_pSession->GetOnlineSession().RegisterForArbitration()) {
                Post(EvtArbRegisterFailed());
            }
        }
    }
    return kMessageHandled;
}

bool snArbMachine::AreLocalGamersIn(const rlArbitrationResults& results) const {
    for (const snMember* member = m_pSession->GetMembers().First(); member != nullptr;
         member = snSession::MemberMap::Next(member)) {
        const snGamer& gamer = *member->m_pGamer;
        if (!gamer.IsLocal()) {
            continue;
        }
        bool isFound = false;
        for (int i = 0; i < static_cast<int>(results.m_gamerCount) && !isFound; ++i) {
            isFound = gamer.GetId().m_id == results.m_gamerIds[i];
        }
        if (!isFound) {
            rage_DebugLog("Local gamer:\"%s\" failed to registered for arbitration", gamer.GetName());
            return false;
        }
    }
    return true;
}

/** snArbMachine::OnNotify @ 0x823F3918 | size: 0x210, called by 0x823F3C78 */
void snArbMachine::OnNotify(rlSession* session, rlSession::NotifyCode code, void* argument) {
    if (code == rlSession::kArbitrationRegisterFailed) {
        Post(EvtArbRegisterFailed());
        return;
    }
    if (code != rlSession::kArbitrationRegistered) {
        return;
    }
    const auto& results = *static_cast<const rlArbitrationResults*>(argument);
    if (session->IsHost()) {
        const uint32_t memberCount = m_pSession->GetMembers().GetCount();
        if (memberCount == results.m_gamerCount) {
            Post(EvtArbRegisterSucceeded());
        } else {
            rage_DebugLog("Session was only able to register %d out of %d gamers for arbitration",
                          results.m_gamerCount, memberCount);
            Post(EvtArbRegisterFailed());
        }
    } else if (AreLocalGamersIn(results)) {
        Post(EvtArbRegisterSucceeded());
    } else {
        Post(EvtArbRegisterFailed());
    }
}

} // namespace rage
