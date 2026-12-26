/**
 * sn_leave_machine.cpp — part of the state machine of a session that removes a gamer
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage/debug_log.h"
#include "rage/network/sn_leave_machine.hpp"

#include "rage/network/sn_session.hpp"

namespace rage {

// ── machine ─────────────────────────────────────────────────────────────────

/** snLeaveMachine::AddChildren [vtable slot 5] @ 0x823E16F8 | size: 0x58 */
void snLeaveMachine::AddChildren() {
    AddChild(m_localLeavePending);
    AddChild(m_requestingLeave);
    AddChild(m_remoteLeavePending);
    AddChild(m_acceptingLeaveRequest);
}

/** snLeaveMachine::ResetChildren [vtable slot 6] @ 0x823E1750 | size: 0xC8 */
void snLeaveMachine::ResetChildren() {
    ResetChild(m_localLeavePending);
    ResetChild(m_requestingLeave);
    ResetChild(m_remoteLeavePending);
    ResetChild(m_acceptingLeaveRequest);
}

/** snLeaveMachine::OnEnter [vtable slot 14] @ 0x823E08A0 | size: 0x28 */
void snLeaveMachine::OnEnter() {
    m_pGamer = nullptr;
    Listen<snLeaveMachine, &snLeaveMachine::OnNotify>(this);
}

/** snLeaveMachine::OnInitialEntry [vtable slot 13] @ 0x823F1BA8 | size: 0x2F8 */
void snLeaveMachine::OnInitialEntry() {
    const hsmEvent* const event = GetCurrentEvent();
    if (IsEvent<EvtLeave>()) {
        if (m_pSession->IsHost()) {
            GoTo(m_localLeavePending);
        } else {
            GoTo(m_requestingLeave);
        }
    } else if (IsEvent<EvtRemoteLeave>()) {
        if (m_pSession->HasMember(dynamic_cast<const EvtRemoteLeave*>(event)->m_info.m_gamerId)) {
            GoTo(m_remoteLeavePending);
        } else {
            Post(EvtLeaveFailed());
        }
    } else if (IsEvent<EvtLeaveRequest>()) {
        if (m_pSession->HasMember(dynamic_cast<const EvtLeaveRequest*>(event)->m_info.m_gamerId)) {
            GoTo(m_acceptingLeaveRequest);
        } else {
            Post(EvtLeaveFailed());
        }
    } else {
        Post(EvtLeaveFailed());
    }
}

/** snLeaveMachine::OnNotify @ 0x823E0758 | size: 0x138, called by 0x823EB100 */
void snLeaveMachine::OnNotify(rlSession*, rlSession::NotifyCode code, void*) {
    if (code == rlSession::kGamerLeft) {
        Post(EvtSessionLeaveSucceeded());
    } else if (code == rlSession::kLeaveFailed) {
        Post(EvtSessionLeaveFailed());
    }
}

void snLeaveMachine::NotifyLeave(bool hasSucceeded, snGamer* gamer) const {
    snNotifyLeave argument(gamer);
    m_pSession->Notify(hasSucceeded ? snSession::kLeft : snSession::kLeaveFailed, &argument);
}

void snLeaveMachine::NotifyGamerRemoved(snGamer* gamer) const {
    snNotifyGamerRemoved argument(gamer);
    m_pSession->Notify(snSession::kGamerRemoved, &argument);
}

/** snLeaveMachine::OnEvent [vtable slot 12] @ 0x823E08C8 | size: 0x478 */
void snLeaveMachine::OnEvent(const hsmEvent&, bool& isHandled) {
    isHandled = true;
    if (IsEvent<EvtLocalLeaveSucceeded>()) {
        FinishLocalLeave();
        Post(EvtLeaveSucceeded());
    } else if (IsEvent<EvtLocalLeaveFailed>()) {
        FinishLocalLeave();
        Post(EvtLeaveFailed());
    } else if (IsEvent<EvtRemoteLeaveSucceeded>()) {
        FinishRemoteLeave();
        Post(EvtLeaveSucceeded());
    } else if (IsEvent<EvtRemoteLeaveFailed>()) {
        FinishRemoteLeave();
        Post(EvtLeaveFailed());
    } else if (IsEvent<EvtRequestLeaveSucceeded>()) {
        FinishRequestedLeave();
        Post(EvtLeaveSucceeded());
    } else if (IsEvent<EvtRequestLeaveFailed>()) {
        NotifyLeave(false, m_pGamer);
        Post(EvtLeaveFailed());
    } else if (IsEvent<EvtAcceptLeaveRequestSucceeded>()) {
        AcceptLeave();
        Post(EvtLeaveSucceeded());
    } else if (IsEvent<EvtAcceptLeaveRequestFailed>()) {
        if (m_pGamer != nullptr) {
            SendReply(false);
        }
        Post(EvtLeaveFailed());
    } else {
        isHandled = false;
    }
}

/** snLeaveMachine::LeaveSession @ 0x823F1550 | size: 0x78 */
bool snLeaveMachine::LeaveSession() {
    const rlGamer* const gamer = m_pGamer;
    return m_pSession->Exists() && m_pSession->GetOnlineSession().Leave(&gamer);
}

bool snLeaveMachine::FindGamer(const netGamerId& id) {
    snGamer* gamer = m_pSession->FindMember(id);
    if (gamer == nullptr) {
        return false;
    }
    m_pGamer = gamer;
    return true;
}

void snLeaveMachine::RemoveAndNotify() {
    snGamer* gamer = m_pGamer;
    gamer->Retain();   // the last session deletes it
    m_pSession->RemoveMember(gamer->GetId());
    NotifyGamerRemoved(gamer);
    gamer->Release();
}

// ── the host and its own gamer ──────────────────────────────────────────────

bool snLeaveMachine::PrepareLocalLeave() {
    if (!m_pSession->Exists() || !m_pSession->IsHost()) {
        return false;
    }
    m_pGamer = GetEvent<EvtLeave>().m_pGamer;
    return true;
}

/** snLeaveMachine::FinishLocalLeave @ 0x823F15C8 | size: 0x98 */
void snLeaveMachine::FinishLocalLeave() {
    snGamer* gamer = m_pGamer;
    m_pSession->SendRemoveGamer(*gamer);
    m_pSession->RemoveMember(gamer->GetId());
    NotifyLeave(true, gamer);
    NotifyGamerRemoved(gamer);
}

/** snHsmLocalLeavePending::OnEnter [vtable slot 14] @ 0x823E0D50 | size: 0xF0 */
void snLeaveMachine::snHsmLocalLeavePending::OnEnter() {
    if (!m_pMachine->PrepareLocalLeave() || !m_pMachine->LeaveSession()) {
        Post(EvtLocalLeaveFailed());
    }
}

/** snHsmLocalLeavePending::OnEvent [vtable slot 12] @ 0x823E0E40 | size: 0x158 */
void snLeaveMachine::snHsmLocalLeavePending::OnEvent(const hsmEvent&, bool& isHandled) {
    isHandled = true;
    if (IsEvent<EvtSessionLeaveSucceeded>()) {
        Post(EvtLocalLeaveSucceeded());
    } else if (IsEvent<EvtSessionLeaveFailed>()) {
        Post(EvtLocalLeaveFailed());
    } else {
        isHandled = false;
    }
}

// ── a guest and its own gamer ───────────────────────────────────────────────

/** snHsmRequestingLeave::AddChildren [vtable slot 5] @ 0x823E3668 | size: 0x40 */
void snLeaveMachine::snHsmRequestingLeave::AddChildren() {
    AddChild(m_waitingForReply);
    AddChild(m_leavePending);
}

/** snHsmRequestingLeave::ResetChildren [vtable slot 6] @ 0x823E36A8 | size: 0x80 */
void snLeaveMachine::snHsmRequestingLeave::ResetChildren() {
    ResetChild(m_waitingForReply);
    ResetChild(m_leavePending);
}

/** snLeaveMachine::SendLeaveRequest @ 0x823F17C0 | size: 0x220 */
bool snLeaveMachine::SendLeaveRequest() {
    constexpr int kTimeoutMs = 5000;
    if (!m_pSession->Exists() || m_pSession->IsHost()) {
        return false;
    }
    m_pGamer = GetEvent<EvtLeave>().m_pGamer;
    snLeaveInfo info;
    info.m_gamerId = m_pGamer->GetId();
    info.m_nonce = m_pSession->GetNonce();

    snConnectionManager& connections = m_pSession->GetConnections();
    const rlPeerDescriptor& host = m_pSession->GetHostAddress();
    if (!connections.IsConnected(host, m_pSession)) {
        rage_DebugLog("Cannot request leave - no connection to host");
        return false;
    }
    bool isSent;
    {
        snMessage message(g_snNetMsgLeaveRequestType);
        info.Write(message);
        isSent = connections.SendTo(host, message);
    }
    if (!isSent) {
        rage_DebugLog("Error sending message");
        return false;
    }
    SetTimeout(kTimeoutMs);
    return true;
}

/** Inlined in the original. */
void snLeaveMachine::FinishRequestedLeave() {
    snGamer* gamer = m_pGamer;
    m_pSession->RemoveMember(gamer->GetId());
    NotifyLeave(true, gamer);
    NotifyGamerRemoved(gamer);
}

/** snHsmWaitingForReply::OnEnter [vtable slot 14] @ 0x823E0FA8 | size: 0x80 */
void snLeaveMachine::snHsmRequestingLeave::snHsmWaitingForReply::OnEnter() {
    Listen<snHsmWaitingForReply, &snHsmWaitingForReply::OnMessage>(this);
    if (!m_pMachine->SendLeaveRequest()) {
        Post(EvtRequestLeaveFailed());
    }
}

/** snHsmWaitingForReply::OnMessage @ 0x823F1EA0 | size: 0x1E0, called by 0x823F2150 */
uint32_t snLeaveMachine::snHsmRequestingLeave::snHsmWaitingForReply::OnMessage(const rlPeerDescriptor& from,
                                                                               int connection,
                                                                               datBitBuffer& message) {
    if (connection < 0 || !from.IsSameConsole(m_pSession->GetHostAddress()) ||
        !IsMessage(message, g_snNetMsgLeaveReplyType)) {
        return kMessageIgnored;
    }
    snLeaveReply reply;
    reply.Read(message);
    if (reply.m_info.m_nonce != m_pSession->GetNonce()) {
        return kMessageIgnored;
    }
    if (reply.m_isAccepted) {
        m_pSession->DispatchNow(EvtLeaveAccepted());
    } else {
        m_pSession->DispatchNow(EvtLeaveDenied());
    }
    return kMessageHandled;
}

/** snHsmWaitingForReply::OnEvent [vtable slot 12] @ 0x823E1028 | size: 0x158 */
void snLeaveMachine::snHsmRequestingLeave::snHsmWaitingForReply::OnEvent(const hsmEvent&, bool& isHandled) {
    isHandled = true;
    if (IsEvent<EvtLeaveAccepted>()) {
        GoTo(m_pMachine->m_requestingLeave.m_leavePending);
    } else if (IsEvent<EvtLeaveDenied>()) {
        Post(EvtRequestLeaveFailed());
    } else if (IsTimeout()) {
        Post(EvtRequestLeaveFailed());
    } else {
        isHandled = false;
    }
}

/** snHsmLeavePending::OnEnter [vtable slot 14] @ 0x823E1190 | size: 0x60 */
void snLeaveMachine::snHsmRequestingLeave::snHsmLeavePending::OnEnter() {
    if (!m_pMachine->LeaveSession()) {
        Post(EvtRequestLeaveFailed());
    }
}

/** snHsmLeavePending::OnEvent [vtable slot 12] @ 0x823E11F0 | size: 0x158 */
void snLeaveMachine::snHsmRequestingLeave::snHsmLeavePending::OnEvent(const hsmEvent&, bool& isHandled) {
    isHandled = true;
    if (IsEvent<EvtSessionLeaveSucceeded>()) {
        Post(EvtRequestLeaveSucceeded());
    } else if (IsEvent<EvtSessionLeaveFailed>()) {
        Post(EvtRequestLeaveFailed());
    } else {
        isHandled = false;
    }
}

// ── a guest and the gamer of another console ────────────────────────────────

/** snLeaveMachine::PrepareRemoteLeave @ 0x823F1660 | size: 0xC8 */
bool snLeaveMachine::PrepareRemoteLeave() {
    return m_pSession->Exists() && FindGamer(GetEvent<EvtRemoteLeave>().m_info.m_gamerId);
}

/** snLeaveMachine::FinishRemoteLeave @ 0x823F1728 | size: 0x98 */
void snLeaveMachine::FinishRemoteLeave() {
    if (m_pSession->IsHost()) {
        m_pSession->SendRemoveGamer(*m_pGamer);
    }
    RemoveAndNotify();
}

/** snHsmRemoteLeavePending::OnEnter [vtable slot 14] @ 0x823E1358 | size: 0x70 */
void snLeaveMachine::snHsmRemoteLeavePending::OnEnter() {
    if (!m_pMachine->PrepareRemoteLeave() || !m_pMachine->LeaveSession()) {
        Post(EvtRemoteLeaveFailed());
    }
}

/** snHsmRemoteLeavePending::OnEvent [vtable slot 12] @ 0x823E13C8 | size: 0x158 */
void snLeaveMachine::snHsmRemoteLeavePending::OnEvent(const hsmEvent&, bool& isHandled) {
    isHandled = true;
    if (IsEvent<EvtSessionLeaveSucceeded>()) {
        Post(EvtRemoteLeaveSucceeded());
    } else if (IsEvent<EvtSessionLeaveFailed>()) {
        Post(EvtRemoteLeaveFailed());
    } else {
        isHandled = false;
    }
}

// ── the host and the gamer of a guest ───────────────────────────────────────

/** snLeaveMachine::PrepareAccept @ 0x823F19E0 | size: 0xD8 */
bool snLeaveMachine::PrepareAccept() {
    return m_pSession->Exists() && m_pSession->IsHost() &&
           FindGamer(GetEvent<EvtLeaveRequest>().m_info.m_gamerId);
}

/** Tells the console of the gamer, if there is a connection. */
void snLeaveMachine::SendReply(bool isAccepted) {
    snConnectionManager& connections = m_pSession->GetConnections();
    const rlPeerDescriptor& address = m_pGamer->GetAddress();
    if (connections.IsConnected(address, m_pSession)) {
        snLeaveReply reply;
        reply.m_info.m_gamerId = m_pGamer->GetId();
        reply.m_info.m_nonce = m_pSession->GetNonce();
        reply.m_isAccepted = isAccepted;
        snNetMsgLeaveReply message(reply);
        connections.SendTo(address, message);
    }
}

/** snLeaveMachine::AcceptLeave @ 0x823F1AB8 | size: 0xF0 */
void snLeaveMachine::AcceptLeave() {
    SendReply(true);
    m_pSession->SendRemoveGamer(*m_pGamer);
    RemoveAndNotify();
}

/** snHsmAcceptingLeaveRequest::OnEnter [vtable slot 14] @ 0x823E1530 | size: 0x70 */
void snLeaveMachine::snHsmAcceptingLeaveRequest::OnEnter() {
    if (!m_pMachine->PrepareAccept() || !m_pMachine->LeaveSession()) {
        Post(EvtAcceptLeaveRequestFailed());
    }
}

/** snHsmAcceptingLeaveRequest::OnEvent [vtable slot 12] @ 0x823E15A0 | size: 0x158 */
void snLeaveMachine::snHsmAcceptingLeaveRequest::OnEvent(const hsmEvent&, bool& isHandled) {
    isHandled = true;
    if (IsEvent<EvtSessionLeaveSucceeded>()) {
        Post(EvtAcceptLeaveRequestSucceeded());
    } else if (IsEvent<EvtSessionLeaveFailed>()) {
        Post(EvtAcceptLeaveRequestFailed());
    } else {
        isHandled = false;
    }
}

} // namespace rage
