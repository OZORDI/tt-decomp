/**
 * sn_join_machine.cpp — part of the state machine of a session that adds a gamer
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage/debug_log.h"
#include "rage/network/sn_join_machine.hpp"

#include "rage/network/sn_session.hpp"

namespace rage {

// ── machine ─────────────────────────────────────────────────────────────────

/** snJoinMachine::AddChildren [vtable slot 5] @ 0x823E0358 | size: 0x60 */
void snJoinMachine::AddChildren() {
    AddChild(m_localJoinPending);
    AddChild(m_requestingJoin);
    AddChild(m_remoteJoinPending);
    AddChild(m_acceptingJoinRequest);
    AddChild(m_sendingGamerData);
}

/** snJoinMachine::ResetChildren [vtable slot 6] @ 0x823E03B8 | size: 0xE8 */
void snJoinMachine::ResetChildren() {
    ResetChild(m_localJoinPending);
    ResetChild(m_requestingJoin);
    ResetChild(m_remoteJoinPending);
    ResetChild(m_acceptingJoinRequest);
    ResetChild(m_sendingGamerData);
}

/** snJoinMachine::OnEnter [vtable slot 14] @ 0x823DF060 | size: 0xD8 */
void snJoinMachine::OnEnter() {
    m_pGamer = nullptr;
    m_gamerId.m_name[0] = '\0';
    m_gamerId.m_id = 0;
    m_slotType = rlSession::kInvalidSlot;
    m_address = {};
    m_data.Set(nullptr);
    m_reply = EvtJoinReply();
    m_hasOpenedConnection = 0;
    Listen<snJoinMachine, &snJoinMachine::OnNotify>(this);
}

/** snJoinMachine::OnInitialEntry [vtable slot 13] @ 0x823F0A70 | size: 0x2F8 */
void snJoinMachine::OnInitialEntry() {
    const hsmEvent* const event = GetCurrentEvent();
    if (IsEvent<EvtJoin>()) {
        if (m_pSession->IsHost()) {
            GoTo(m_localJoinPending);
        } else {
            GoTo(m_requestingJoin);
        }
    } else if (IsEvent<EvtRemoteJoin>()) {
        if (!m_pSession->HasMember(dynamic_cast<const EvtRemoteJoin*>(event)->m_info.m_gamerId)) {
            GoTo(m_remoteJoinPending);
        } else {
            Post(EvtJoinFailed());
        }
    } else if (IsEvent<EvtJoinRequest>()) {
        if (!m_pSession->HasMember(dynamic_cast<const EvtJoinRequest*>(event)->m_request.m_info.m_gamerId)) {
            GoTo(m_acceptingJoinRequest);
        } else {
            Post(EvtJoinFailed());
        }
    } else {
        Post(EvtJoinFailed());
    }
}

/** snJoinMachine::OnNotify @ 0x823DEF68 | size: 0xE8, called by 0x823EB0F8 */
void snJoinMachine::OnNotify(rlSession*, rlSession::NotifyCode code, void*) {
    if (code == rlSession::kGamerJoined) {
        Post(EvtSessionJoinSucceeded());
    } else if (code == rlSession::kJoinFailed) {
        Post(EvtSessionJoinFailed());
    }
}

void snJoinMachine::NotifyJoin(bool hasSucceeded, const datBitBuffer* data) const {
    snNotifyJoin argument;
    argument.Set(m_pGamer, data);
    m_pSession->Notify(hasSucceeded ? snSession::kJoined : snSession::kJoinFailed, &argument);
}

void snJoinMachine::NotifyGamerAdded() const {
    snNotifyGamerAdded argument(m_pGamer);
    m_pSession->Notify(snSession::kGamerAdded, &argument);
}

/** snJoinMachine::OnEvent [vtable slot 12] @ 0x823DF138 | size: 0x4F0 */
void snJoinMachine::OnEvent(const hsmEvent&, bool& isHandled) {
    isHandled = true;
    if (IsEvent<EvtLocalJoinSucceeded>()) {
        m_pSession->SendAddGamer(*m_pGamer);
        NotifyJoin(true, nullptr);
        NotifyGamerAdded();
        Post(EvtJoinSucceeded());
    } else if (IsEvent<EvtLocalJoinFailed>()) {
        m_pSession->RemoveMember(m_pGamer->GetId());
        NotifyJoin(false, nullptr);
        Post(EvtJoinFailed());
    } else if (IsEvent<EvtRemoteJoinSucceeded>()) {
        NotifyGamerAdded();
        Post(EvtJoinSucceeded());
    } else if (IsEvent<EvtRemoteJoinFailed>()) {
        m_pSession->RemoveMember(m_gamerId);
        Post(EvtJoinFailed());
    } else if (IsEvent<EvtRequestJoinSucceeded>()) {
        NotifyJoin(true, &m_reply.m_reply.m_data);
        NotifyGamerAdded();
        Post(EvtJoinSucceeded());
    } else if (IsEvent<EvtRequestJoinFailed>()) {
        UndoJoinRequest();
        Post(EvtJoinFailed());
    } else if (IsEvent<EvtAcceptJoinRequestSucceeded>()) {
        SendAcceptance();
        Post(EvtJoinSucceeded());
    } else if (IsEvent<EvtAcceptJoinRequestFailed>()) {
        SendDenial();
        Post(EvtJoinFailed());
    } else {
        isHandled = false;
    }
}

/** snJoinMachine::JoinSession @ 0x823EFEB8 | size: 0x80 */
bool snJoinMachine::JoinSession() {
    const rlGamer* const gamer = m_pGamer;
    return m_slotType != rlSession::kInvalidSlot && m_pSession->Exists() &&
           m_pSession->GetOnlineSession().Join(&gamer, &m_slotType);
}

/** snJoinMachine::ChooseSlotType @ 0x823F09E8 | size: 0x88 */
int32_t snJoinMachine::ChooseSlotType(int32_t wanted) const {
    const rlSession& session = m_pSession->GetOnlineSession();
    if ((wanted == rlSession::kPublicSlot && session.GetFreePublicSlots() > 0) ||
        (wanted == rlSession::kPrivateSlot && session.GetFreePrivateSlots() > 0)) {
        return wanted;
    }
    if (session.GetFreePublicSlots() > 0) {
        return rlSession::kPublicSlot;
    }
    return session.GetFreePrivateSlots() > 0 ? rlSession::kPrivateSlot : rlSession::kInvalidSlot;
}

void snJoinMachine::RemoveGamer() {
    if (m_pGamer != nullptr) {
        m_pSession->RemoveMember(m_pGamer->GetId());
    }
}

// ── the host and its own gamer ──────────────────────────────────────────────

/** snJoinMachine::PrepareLocalJoin @ 0x823EFF38 | size: 0x108 */
bool snJoinMachine::PrepareLocalJoin() {
    if (!m_pSession->Exists() || !m_pSession->IsHost()) {
        return false;
    }
    const EvtJoin& event = GetEvent<EvtJoin>();
    m_pGamer = event.m_pGamer;
    m_gamerId = event.m_pGamer->GetId();
    m_slotType = ChooseSlotType(event.m_slotType);
    return m_pSession->AddLocalGamer(m_pGamer);
}

/** snHsmLocalJoinPending::OnEnter [vtable slot 14] @ 0x823DF638 | size: 0x70 */
void snJoinMachine::snHsmLocalJoinPending::OnEnter() {
    if (!m_pMachine->PrepareLocalJoin() || !m_pMachine->JoinSession()) {
        Post(EvtLocalJoinFailed());
    }
}

/** snHsmLocalJoinPending::OnEvent [vtable slot 12] @ 0x823DF6A8 | size: 0x158 */
void snJoinMachine::snHsmLocalJoinPending::OnEvent(const hsmEvent&, bool& isHandled) {
    isHandled = true;
    if (IsEvent<EvtSessionJoinSucceeded>()) {
        Post(EvtLocalJoinSucceeded());
    } else if (IsEvent<EvtSessionJoinFailed>()) {
        Post(EvtLocalJoinFailed());
    } else {
        isHandled = false;
    }
}

// ── a guest and its own gamer ───────────────────────────────────────────────

/** snHsmRequestingJoin::AddChildren [vtable slot 5] @ 0x823DFD78 | size: 0x48 */
void snJoinMachine::snHsmRequestingJoin::AddChildren() {
    AddChild(m_waitingForReply);
    AddChild(m_joinPending);
    AddChild(m_undoing);
}

/** snHsmRequestingJoin::ResetChildren [vtable slot 6] @ 0x823DFDC0 | size: 0xA0 */
void snJoinMachine::snHsmRequestingJoin::ResetChildren() {
    ResetChild(m_waitingForReply);
    ResetChild(m_joinPending);
    ResetChild(m_undoing);
}

/** snJoinMachine::SendJoinRequest @ 0x823F0140 | size: 0x2F8 */
bool snJoinMachine::SendJoinRequest() {
    if (!m_pSession->Exists() || m_pSession->IsHost()) {
        return false;
    }
    const EvtJoin& event = GetEvent<EvtJoin>();
    m_pGamer = event.m_pGamer;
    m_gamerId = event.m_pGamer->GetId();
    if (!m_pSession->AddLocalGamer(m_pGamer)) {
        rage_DebugLog("Error adding gamer:%s to session", m_pGamer->GetName());
        return false;
    }

    snJoinRequest request;
    request.m_info.Set(m_pGamer->GetId(), m_pSession->GetNonce(), event.m_pGamer->GetAddress(), event.m_slotType,
                       &event.m_data);
    request.m_includesPrivate = event.m_includesPrivate;

    snConnectionManager& connections = m_pSession->GetConnections();
    const rlPeerDescriptor& host = m_pSession->GetHostAddress();
    if (connections.IsConnected(host, m_pSession)) {
        bool isSent;
        {
            snNetMsgJoinRequest message(request);
            isSent = connections.SendTo(host, message);
        }
        if (isSent) {
            return true;
        }
    } else {
        bool isOpen;
        {
            snNetMsgJoinRequest message(request);
            isOpen = connections.Open(snConnectionManager::kRequest, host, m_pSession, &message) != nullptr;
        }
        if (isOpen) {
            m_hasOpenedConnection = 1;
            return true;
        }
    }
    rage_DebugLog("Error sending join request message");
    return false;
}

/** snJoinMachine::UndoJoinRequest @ 0x823F0438 | size: 0xF0 */
void snJoinMachine::UndoJoinRequest() {
    m_pSession->RemoveMember(m_pGamer->GetId());
    if (m_hasOpenedConnection) {
        const rlPeerDescriptor& host = m_pSession->GetHostAddress();
        if (m_pSession->GetConnections().IsConnected(host, m_pSession)) {
            m_pSession->GetConnections().Close(host, m_pSession);
        }
    }
    NotifyJoin(false, &m_reply.m_reply.m_data);
}

/** snHsmWaitingForReply::OnEnter [vtable slot 14] @ 0x823DF870 | size: 0xB8 */
void snJoinMachine::snHsmRequestingJoin::snHsmWaitingForReply::OnEnter() {
    constexpr int kExtraSlots = 50, kMsPerSlot = 100;
    Listen<snHsmWaitingForReply, &snHsmWaitingForReply::OnMessage>(this);
    if (!m_pMachine->SendJoinRequest()) {
        Post(EvtRequestJoinFailed());
        return;
    }
    const rlSession::Config& config = m_pMachine->m_pSession->GetOnlineSession().GetConfig();
    const int slots = config.m_publicSlots + config.m_privateSlots;
    SetTimeout((slots + kExtraSlots) * slots * kMsPerSlot);
}

/** snHsmWaitingForReply::OnMessage @ 0x823F0D68 | size: 0x1B8, called by 0x823F1508 */
uint32_t snJoinMachine::snHsmRequestingJoin::snHsmWaitingForReply::OnMessage(const rlPeerDescriptor& from,
                                                                             int connection,
                                                                             datBitBuffer& message) {
    if (connection < 0 || !from.IsSameConsole(m_pSession->GetHostAddress()) ||
        !IsMessage(message, g_snNetMsgJoinReplyType)) {
        return kMessageIgnored;
    }
    snJoinReply reply;
    reply.Read(message);
    if (reply.m_nonce != m_pSession->GetNonce()) {
        return kMessageIgnored;
    }
    if (reply.m_isAccepted) {
        EvtJoinAccepted event;
        event.m_reply = reply;
        m_pSession->DispatchNow(event);
    } else {
        EvtJoinDenied event;
        event.m_reply = reply;
        m_pSession->DispatchNow(event);
    }
    return kMessageHandled;
}

/** snHsmWaitingForReply::OnEvent [vtable slot 12] @ 0x823DF928 | size: 0x1B8 */
void snJoinMachine::snHsmRequestingJoin::snHsmWaitingForReply::OnEvent(const hsmEvent&, bool& isHandled) {
    isHandled = true;
    if (IsEvent<EvtJoinAccepted>()) {
        GoTo(m_pMachine->m_requestingJoin.m_joinPending);
    } else if (IsEvent<EvtJoinDenied>()) {
        m_pMachine->m_reply = GetEvent<EvtJoinDenied>();
        Post(EvtRequestJoinFailed());
    } else if (IsTimeout()) {
        Post(EvtRequestJoinFailed());
    } else {
        isHandled = false;
    }
}

/** snHsmJoinPending::OnEnter [vtable slot 14] @ 0x823DFAF0 | size: 0xC8 */
void snJoinMachine::snHsmRequestingJoin::snHsmJoinPending::OnEnter() {
    m_pMachine->m_reply = GetEvent<EvtJoinAccepted>();
    m_pMachine->m_slotType = m_pMachine->m_reply.m_reply.m_slotType;
    if (!m_pMachine->JoinSession()) {
        Post(EvtSessionJoinFailed());
    }
}

/** snHsmJoinPending::OnEvent [vtable slot 12] @ 0x823DFBB8 | size: 0x168 */
void snJoinMachine::snHsmRequestingJoin::snHsmJoinPending::OnEvent(const hsmEvent&, bool& isHandled) {
    isHandled = true;
    if (IsEvent<EvtSessionJoinSucceeded>()) {
        Post(EvtRequestJoinSucceeded());
    } else if (IsEvent<EvtSessionJoinFailed>()) {
        GoTo(m_pMachine->m_requestingJoin.m_undoing);
    } else {
        isHandled = false;
    }
}

// ── a guest and the gamer of another console ────────────────────────────────

/** snJoinMachine::PrepareRemoteJoin @ 0x823F0040 | size: 0x100 */
bool snJoinMachine::PrepareRemoteJoin() {
    if (!m_pSession->Exists()) {
        return false;
    }
    const snJoinInfo& info = GetEvent<EvtRemoteJoin>().m_info;
    m_gamerId = info.m_gamerId;
    m_slotType = info.m_slotType;
    m_address = info.m_address;
    m_pGamer = m_pSession->AddRemoteGamer(info.m_gamerId, info.m_gamerId.m_name, info.m_address, &info.m_data);
    return m_pGamer != nullptr;
}

/** snHsmRemoteJoinPending::OnEnter [vtable slot 14] @ 0x823DFE70 | size: 0x70 */
void snJoinMachine::snHsmRemoteJoinPending::OnEnter() {
    if (!m_pMachine->PrepareRemoteJoin() || !m_pMachine->JoinSession()) {
        Post(EvtRemoteJoinFailed());
    }
}

/** snHsmRemoteJoinPending::OnEvent [vtable slot 12] @ 0x823DFEE0 | size: 0x158 */
void snJoinMachine::snHsmRemoteJoinPending::OnEvent(const hsmEvent&, bool& isHandled) {
    isHandled = true;
    if (IsEvent<EvtSessionJoinSucceeded>()) {
        Post(EvtRemoteJoinSucceeded());
    } else if (IsEvent<EvtSessionJoinFailed>()) {
        Post(EvtRemoteJoinFailed());
    } else {
        isHandled = false;
    }
}

// ── the host and the gamer of a guest ───────────────────────────────────────

/** Asks the game, which may add data to the reply. */
bool snJoinMachine::AcceptGamer(const snJoinRequest& request) {
    snNotifyJoinRequest argument;
    argument.m_pGamer = m_pGamer;
    argument.m_slotType = m_slotType;
    argument.m_includesPrivate = request.m_includesPrivate;
    argument.m_requestData.Set(&request.m_info.m_data);
    argument.m_replyData.Set(nullptr);
    m_pSession->Notify(snSession::kJoinRequested, &argument);
    m_data = argument.m_replyData;
    return argument.m_isAccepted;
}

/** snJoinMachine::PrepareAccept @ 0x823F0528 | size: 0x250 */
bool snJoinMachine::PrepareAccept() {
    if (!m_pSession->Exists() || !m_pSession->IsHost()) {
        return false;
    }
    const snJoinRequest& request = GetEvent<EvtJoinRequest>().m_request;
    const snJoinInfo& info = request.m_info;
    m_gamerId = info.m_gamerId;
    m_address = info.m_address;
    m_slotType = ChooseSlotType(info.m_slotType);
    if (m_slotType == rlSession::kInvalidSlot) {
        rage_DebugLog("Join denied - no empty slots");
    } else {
        m_pGamer = m_pSession->AddRemoteGamer(info.m_gamerId, info.m_gamerId.m_name, info.m_address, nullptr);
        if (m_pGamer == nullptr) {
            rage_DebugLog("Error adding gamer:%s to session", info.m_gamerId.m_name);
        } else if (AcceptGamer(request)) {
            return true;
        } else {
            rage_DebugLog("Join denied by application");
        }
    }
    if (m_pGamer != nullptr) {
        RemoveGamer();
        m_pGamer = nullptr;
    }
    return false;
}

/** snHsmAcceptingJoinRequest::OnEnter [vtable slot 14] @ 0x823E0048 | size: 0x70 */
void snJoinMachine::snHsmAcceptingJoinRequest::OnEnter() {
    if (!m_pMachine->PrepareAccept() || !m_pMachine->JoinSession()) {
        Post(EvtAcceptJoinRequestFailed());
    }
}

/** snHsmAcceptingJoinRequest::OnEvent [vtable slot 12] @ 0x823E00B8 | size: 0x100 */
void snJoinMachine::snHsmAcceptingJoinRequest::OnEvent(const hsmEvent&, bool& isHandled) {
    isHandled = true;
    if (IsEvent<EvtSessionJoinSucceeded>()) {
        GoTo(m_pMachine->m_sendingGamerData);
    } else if (IsEvent<EvtSessionJoinFailed>()) {
        Post(EvtAcceptJoinRequestFailed());
    } else {
        isHandled = false;
    }
}

void snJoinMachine::InitReply(snJoinReply& reply, bool isAccepted) const {
    reply.m_gamerId = m_gamerId;
    reply.m_nonce = m_pSession->GetNonce();
    reply.m_isAccepted = isAccepted;
    reply.m_data.Set(&m_data);
}

/** snJoinMachine::SendAcceptance @ 0x823F0778 | size: 0x108 */
void snJoinMachine::SendAcceptance() {
    snConnectionManager& connections = m_pSession->GetConnections();
    if (connections.IsConnected(m_address, m_pSession)) {
        snJoinReply reply;
        InitReply(reply, true);
        reply.m_slotType = m_slotType;
        snNetMsgJoinReply message(reply);
        connections.SendTo(m_address, message);
    }
    NotifyGamerAdded();
}

/** snJoinMachine::SendDenial @ 0x823F0880 | size: 0x168 */
void snJoinMachine::SendDenial() {
    snConnectionManager& connections = m_pSession->GetConnections();
    snJoinReply reply;
    InitReply(reply, false);
    if (connections.IsConnected(m_address, m_pSession)) {
        snNetMsgJoinReply message(reply);
        connections.SendTo(m_address, message);
    } else {
        snNetMsgJoinReply message(reply);
        netAddress target;
        if (connections.Resolve(m_address, *m_pSession, target)) {
            rage_DebugLog("Denying connection from %d.%d.%d.%d:%d...", target.m_ip >> 24, (target.m_ip >> 16) & 0xFF,
                          (target.m_ip >> 8) & 0xFF, target.m_ip & 0xFF, target.m_port);
            connections.SendUnconnected(target, message);
        }
    }
    RemoveGamer();
}

/** snSendingGamerData::OnEnter [vtable slot 14] @ 0x823E01E0 | size: 0x18 */
void snJoinMachine::snSendingGamerData::OnEnter() {
    m_index = 0;
    m_nextTime = 0;
    m_phase = kSendGamer;
}

/** snSendingGamerData::Update [vtable slot 9] @ 0x823E01F8 | size: 0x160 */
void snJoinMachine::snSendingGamerData::Update(int time) {
    constexpr int kSendIntervalMs = 100;
    const bool isTimeToSend = HasCome(m_nextTime, time) || m_index == 0;
    if (m_phase == kSendGamer) {
        if (isTimeToSend) {
            SendGamerToPeer();
            m_nextTime = time + kSendIntervalMs;
        }
    } else if (m_phase == kSendMembers) {
        if (isTimeToSend) {
            if (!SendMemberToPeer()) {
                StopUpdates();
                Post(EvtAcceptJoinRequestFailed());
            }
            m_nextTime = time + kSendIntervalMs;
        }
    } else {
        StopUpdates();
        Post(EvtAcceptJoinRequestSucceeded());
    }
}

void snJoinMachine::snSendingGamerData::FinishPhase() {
    m_index = 0;
    ++m_phase;
}

void snJoinMachine::snSendingGamerData::SendJoinInfo(const snGamer& gamer, const rlPeerDescriptor& address) {
    snJoinInfo info;
    const datBitBuffer* data = gamer.GetData();
    info.Set(gamer.GetId(), m_pSession->GetNonce(), gamer.GetAddress(),
             m_pSession->GetOnlineSession().GetSlotType(gamer.GetId()), data);
    snNetMsgAddGamer message(info);
    m_pSession->GetConnections().SendTo(address, message);
}

/**
 * snSendingGamerData::SendGamerToPeer @ 0x823F0F80 | size: 0x1F8
 * Sends the new gamer to the next guest.
 */
void snJoinMachine::snSendingGamerData::SendGamerToPeer() {
    const snSession::PeerMap& peers = m_pSession->GetPeers();
    if (m_index >= peers.GetCount()) {
        FinishPhase();
        return;
    }
    const snPeer* peer = peers.First();
    for (int i = 0; i <= m_index && peer != nullptr; ++i) {
        if (i >= m_index && !m_pMachine->m_address.IsSameConsole(peer->GetAddress()) &&
            m_pSession->GetConnections().IsConnected(peer->GetAddress(), m_pSession)) {
            SendJoinInfo(*m_pMachine->m_pGamer, peer->GetAddress());
        }
        peer = snSession::PeerMap::Next(peer);
    }
    ++m_index;
}

/**
 * snSendingGamerData::SendMemberToPeer @ 0x823F1178 | size: 0x220
 * Sends the next member to the new guest.
 */
bool snJoinMachine::snSendingGamerData::SendMemberToPeer() {
    const snSession::MemberMap& members = m_pSession->GetMembers();
    if (m_pSession->GetGamerCount(m_pMachine->m_address) > 1) {   // it knows them already
        FinishPhase();
        return true;
    }
    if (m_index >= members.GetCount()) {
        FinishPhase();
        return true;
    }
    bool isConnected = true;
    const snMember* member = members.First();
    for (int i = 0; i <= m_index && member != nullptr; ++i) {
        if (i >= m_index && !member->m_pGamer->GetAddress().IsSameConsole(m_pMachine->m_address)) {
            if (!m_pSession->GetConnections().IsConnected(m_pMachine->m_address, m_pSession)) {
                isConnected = false;
                break;
            }
            SendJoinInfo(*member->m_pGamer, m_pMachine->m_address);
        }
        member = snSession::MemberMap::Next(member);
    }
    ++m_index;
    return isConnected;
}

} // namespace rage
