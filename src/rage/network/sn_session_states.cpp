/**
 * sn_session_states.cpp — states of a session
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage/network/sn_session.hpp"

namespace rage {

// ── root ────────────────────────────────────────────────────────────────────

/** snSession::snRoot::AddChildren [vtable slot 5] @ 0x823E49E0 | size: 0x88 */
void snSession::snRoot::AddChildren() {
    AddChild(m_dormant);
    AddChild(m_creating);
    AddChild(m_destroying);
    AddChild(m_active);
    AddChild(m_joining);
    AddChild(m_leaving);
    AddChild(m_migrating);
    AddChild(m_changingPresence);
}

/** snSession::snRoot::ResetChildren [vtable slot 6] @ 0x823E4A68 | size: 0x158 */
void snSession::snRoot::ResetChildren() {
    ResetChild(m_dormant);
    ResetChild(m_creating);
    ResetChild(m_destroying);
    ResetChild(m_active);
    ResetChild(m_joining);
    ResetChild(m_leaving);
    ResetChild(m_migrating);
    ResetChild(m_changingPresence);
}

/** snSession::snRoot::OnEvent [vtable slot 12] @ 0x823E2590 | size: 0xC0 */
void snSession::snRoot::OnEvent(const hsmEvent&, bool& isHandled) {
    isHandled = true;
    if (IsEvent<EvtDroppedConnection>() || IsEvent<EvtClosedConnection>()) {
        OnConnectionLost();
    } else {
        isHandled = false;
    }
}

/** snSession::snRoot::OnConnectionLost @ 0x823E8BB0 | size: 0x150 */
void snSession::snRoot::OnConnectionLost() {
    const EvtKillConnection& event = GetEvent<EvtKillConnection>();
    if (m_pSession->IsHost()) {
        m_pSession->KickAll(event.m_address);
    }
    snNotifyPeerDropped argument(event.m_connection, event.m_address);
    m_pSession->Notify(kPeerDropped, &argument);
}

// ── creation and destruction ────────────────────────────────────────────────

/** snDormant::OnEnter [vtable slot 14] @ 0x823E2970 | size: 0x10 */
void snSession::snRoot::snDormant::OnEnter() { m_pSession->SetFirstGamer(nullptr); }

/** snDormant::OnEvent [vtable slot 12] @ 0x823E2980 | size: 0x198 */
void snSession::snRoot::snDormant::OnEvent(const hsmEvent&, bool& isHandled) {
    isHandled = true;
    if (IsEvent<EvtHostCreate>() || IsEvent<EvtGuestCreate>() || IsEvent<EvtOfflineCreate>()) {
        GoTo(m_pMachine->m_creating);
    } else {
        isHandled = false;
    }
}

/** snCreating::OnEvent [vtable slot 12] @ 0x823E2B28 | size: 0x210 */
void snSession::snRoot::snCreating::OnEvent(const hsmEvent&, bool& isHandled) {
    isHandled = true;
    if (IsEvent<EvtCreateSucceeded>()) {
        const auto& created = GetEvent<EvtCreateSucceeded>();
        m_pSession->OnCreated(created.m_pGamer, created.m_nonce);
        snActive& active = m_pMachine->m_active;
        if (m_pSession->GetOnlineSession().IsInProgress()) {
            GoTo(active.m_inProgress, [this] { m_pSession->Notify(kCreated); });
        } else {
            GoTo(active.m_idle, [this] { m_pSession->Notify(kCreated); });
        }
    } else if (IsEvent<EvtCreateFailed>()) {
        GoTo(m_pMachine->m_dormant, [this] { m_pSession->Notify(kCreateFailed); });
    } else {
        isHandled = false;
    }
}

/** snSession::snRoot::BusyOperation::OnExit [vtable slot 15] @ 0x823E4728 | size: 0x50 */
void snSession::snRoot::BusyOperation::OnExit() {
    m_pSession->EndCommand();
    StopListening();
}

/** snDestroying::OnEnter [vtable slot 14] @ 0x823E2E30 | size: 0x90 */
void snSession::snRoot::snDestroying::OnEnter() {
    m_pSession->BeginCommand();
    Listen<snDestroying, &snDestroying::OnNotify>(this);
    if (!DestroySession()) {
        Post(EvtDestroyFailed());
    }
}

/** snDestroying::OnNotify @ 0x823E2D48 | size: 0xE8, called by 0x823EB108 */
void snSession::snRoot::snDestroying::OnNotify(rlSession*, rlSession::NotifyCode code, void*) {
    if (code == rlSession::kDestroyed) {
        Post(EvtDestroySucceeded());
    } else if (code == rlSession::kDestroyFailed) {
        Post(EvtDestroyFailed());
    }
}

/** snDestroying::DestroySession @ 0x823E8558 | size: 0x108 */
bool snSession::snRoot::snDestroying::DestroySession() {
    m_pSession->RemoveAllMembers();
    if (!m_pSession->IsHost() && m_pSession->GetPeers().Find(m_pSession->GetHostAddress()) != nullptr) {
        m_pSession->RemovePeer(m_pSession->GetHostAddress());
    }
    return m_pSession->GetOnlineSession().Destroy();
}

void snSession::snRoot::snDestroying::Finish(NotifyCode code) {
    GoTo(m_pMachine->m_dormant, [this, code] {
        m_pSession->UpdateHostAddress();
        m_pSession->SetFirstGamer(nullptr);
        m_pSession->Notify(code);
    });
}

/** snDestroying::OnEvent [vtable slot 12] @ 0x823E2EC0 | size: 0x170 */
void snSession::snRoot::snDestroying::OnEvent(const hsmEvent&, bool& isHandled) {
    isHandled = true;
    if (IsEvent<EvtDestroySucceeded>()) {
        Finish(kDestroyed);
    } else if (IsEvent<EvtDestroyFailed>()) {
        Finish(kDestroyFailed);
    } else {
        isHandled = false;
    }
}

// ── gamers and host ─────────────────────────────────────────────────────────

/** snJoining::OnEvent [vtable slot 12] @ 0x823E26E0 | size: 0x120 */
void snSession::snRoot::snJoining::OnEvent(const hsmEvent&, bool& isHandled) {
    isHandled = true;
    if (IsEvent<EvtJoinSucceeded>() || IsEvent<EvtJoinFailed>()) {
        GoTo(m_pMachine->m_active);
    } else {
        isHandled = false;
    }
}

/** snLeaving::OnEvent [vtable slot 12] @ 0x823E2810 | size: 0x120 */
void snSession::snRoot::snLeaving::OnEvent(const hsmEvent&, bool& isHandled) {
    isHandled = true;
    if (IsEvent<EvtLeaveSucceeded>() || IsEvent<EvtLeaveFailed>()) {
        GoTo(m_pMachine->m_active);
    } else {
        isHandled = false;
    }
}

/** snMigrating::OnEvent [vtable slot 12] @ 0x823E3728 | size: 0x128 */
void snSession::snRoot::snMigrating::OnEvent(const hsmEvent&, bool& isHandled) {
    isHandled = true;
    if (IsEvent<EvtMigrateSucceeded>()) {
        GoTo(m_pMachine->m_active, [this] { KickLostPeers(); });
    } else if (IsEvent<EvtMigrateFailed>()) {
        GoTo(m_pMachine->m_active);
    } else {
        isHandled = false;
    }
}

/** snMigrating::KickLostPeers @ 0x823E8A38 | size: 0x178 */
void snSession::snRoot::snMigrating::KickLostPeers() {
    if (!m_pSession->IsHost()) {
        return;
    }
    for (const snPeer* peer = m_pSession->GetPeers().First(); peer != nullptr;
         peer = snSession::PeerMap::Next(peer)) {
        if (!m_pSession->GetConnections().IsConnected(peer->GetAddress(), m_pSession)) {
            m_pSession->KickAll(peer->GetAddress());
        }
    }
}

// ── flags ───────────────────────────────────────────────────────────────────

/** snChangingPresence::AddChildren [vtable slot 5] @ 0x823E3668 | size: 0x40 */
void snSession::snRoot::snChangingPresence::AddChildren() {
    AddChild(m_changing);
    AddChild(m_waitingForReplies);
}

/** snChangingPresence::ResetChildren [vtable slot 6] @ 0x823E36A8 | size: 0x80 */
void snSession::snRoot::snChangingPresence::ResetChildren() {
    ResetChild(m_changing);
    ResetChild(m_waitingForReplies);
}

void snSession::snRoot::snChangingPresence::OnEnter() { m_pSession->BeginCommand(); }
void snSession::snRoot::snChangingPresence::OnExit() { m_pSession->EndCommand(); }

/** snChangingPresence::OnInitialEntry [vtable slot 13] @ 0x823E3040 | size: 0x50 */
void snSession::snRoot::snChangingPresence::OnInitialEntry() { GoTo(m_pMachine->m_changingPresence.m_changing); }

/** snChangingPresence::OnEvent [vtable slot 12] @ 0x823E3090 | size: 0x1C8 */
void snSession::snRoot::snChangingPresence::OnEvent(const hsmEvent&, bool& isHandled) {
    isHandled = true;
    if (IsEvent<EvtChangePresenceSucceeded>()) {
        GoTo(m_pMachine->m_active, [this] { OnSucceeded(); });
    } else if (IsEvent<EvtChangePresenceFailed>()) {
        GoTo(m_pMachine->m_active, [this] { OnFailed(); });
    } else {
        isHandled = false;
    }
}

void snSession::snRoot::snChangingPresence::AnswerHost(bool hasSucceeded) {
    snPresenceReply reply;
    reply.m_nonce = m_pSession->GetNonce();
    reply.m_hasSucceeded = hasSucceeded;
    snNetMsgChangePresenceReply message(reply);
    m_pSession->GetConnections().SendTo(m_pSession->GetHostAddress(), message);
}

/** snChangingPresence::OnSucceeded @ 0x823E8730 | size: 0xC8 */
void snSession::snRoot::snChangingPresence::OnSucceeded() {
    if (!m_pSession->IsHost()) {
        AnswerHost(true);
        m_pSession->GetConnections().UpdateAddresses(netChannel::kAllQueues);
    }
    m_pSession->Notify(kPresenceChanged);
}

void snSession::snRoot::snChangingPresence::OnFailed() {
    if (!m_pSession->IsHost()) {
        AnswerHost(false);
    }
    m_pSession->Notify(kChangePresenceFailed);
}

/** snChanging::OnEnter [vtable slot 14] @ 0x823E3390 | size: 0xE0 */
void snSession::snRoot::snChangingPresence::snChanging::OnEnter() {
    Listen<snChanging, &snChanging::OnNotify>(this);
    const EvtChangePresence& event = GetEvent<EvtChangePresence>();
    const rlSessionInfo* info = m_pSession->IsHost() ? nullptr : &event.m_info;
    m_pSession->Notify(kChangingPresence);
    if (!m_pSession->GetOnlineSession().ChangeFlags(event.m_flags, info, event.m_nonce)) {
        Post(EvtChangePresenceFailed());
    }
}

/** snChanging::OnNotify @ 0x823E3268 | size: 0x128, called by 0x823EB110 */
void snSession::snRoot::snChangingPresence::snChanging::OnNotify(rlSession*, rlSession::NotifyCode code, void*) {
    if (code == rlSession::kFlagsChanged) {
        if (m_pSession->IsHost() && !m_pSession->GetPeers().IsEmpty()) {
            Post(EvtHostChangePresenceSucceeded());
        } else {
            Post(EvtChangePresenceSucceeded());
        }
    } else if (code == rlSession::kChangeFlagsFailed) {
        Post(EvtChangePresenceFailed());
    }
}

/** snChanging::OnEvent [vtable slot 12] @ 0x823E3470 | size: 0xB0 */
void snSession::snRoot::snChangingPresence::snChanging::OnEvent(const hsmEvent&, bool& isHandled) {
    isHandled = true;
    if (IsEvent<EvtHostChangePresenceSucceeded>()) {
        GoTo(m_pMachine->m_changingPresence.m_waitingForReplies, [this] { TellGuests(); });
    } else {
        isHandled = false;
    }
}

/** snChanging::TellGuests @ 0x823E87F8 | size: 0x100 */
void snSession::snRoot::snChangingPresence::snChanging::TellGuests() {
    const rlSession& session = m_pSession->GetOnlineSession();
    snPresenceChange change;
    change.m_nonce = m_pSession->GetNonce();
    change.m_flags = session.GetConfig().m_flags & rlSession::kChangeableFlags;
    change.m_info = session.GetInfo();
    change.m_arbitrationNonce = session.GetConfig().m_arbitrationNonce;
    snNetMsgChangePresence message(change);
    m_pSession->GetConnections().Broadcast(message, nullptr, 0,
                                           snConnectionManager::kReliable | snConnectionManager::kSendNow);
    m_pSession->GetConnections().UpdateAddresses(0);
}

/** snWaitingForReplies::OnEnter [vtable slot 14] @ 0x823E3530 | size: 0x58 */
void snSession::snRoot::snChangingPresence::snWaitingForReplies::OnEnter() {
    constexpr int kTimeoutMs = 10000;
    m_replyCount = 0;
    SetTimeout(kTimeoutMs);
    Listen<snWaitingForReplies, &snWaitingForReplies::OnMessage>(this);
}

/** snWaitingForReplies::OnEvent [vtable slot 12] @ 0x823E35D0 | size: 0x98 */
void snSession::snRoot::snChangingPresence::snWaitingForReplies::OnEvent(const hsmEvent&, bool& isHandled) {
    isHandled = true;
    if (IsTimeout()) {
        Post(EvtChangePresenceFailed());
    } else {
        isHandled = false;
    }
}

/** snWaitingForReplies::OnMessage @ 0x823E88F8 | size: 0x140, called by 0x823EB118 */
uint32_t snSession::snRoot::snChangingPresence::snWaitingForReplies::OnMessage(const rlPeerDescriptor& from,
                                                                    int /*connection*/,
                                                                    datBitBuffer& message) {
    if (!IsMessage(message, g_snNetMsgChangePresenceReplyType)) {
        return kMessageIgnored;
    }
    uint64_t nonce = 0;           // the original does not initialise these two
    uint32_t hasSucceeded = 0;
    if (message.ReadU64(&nonce)) {
        message.ReadU32(&hasSucceeded, 1);
    }
    if (nonce != m_pSession->GetNonce() || m_pSession->GetPeers().Find(from) == nullptr) {
        return kMessageIgnored;
    }
    if (!hasSucceeded) {
        Post(EvtChangePresenceFailed());
    } else if (++m_replyCount == m_pSession->GetPeers().GetCount()) {
        Post(EvtChangePresenceSucceeded());
    }
    return kMessageHandled;
}

// ── active ──────────────────────────────────────────────────────────────────

/** snActive::AddChildren [vtable slot 5] @ 0x823E48C0 | size: 0x58 */
void snSession::snRoot::snActive::AddChildren() {
    AddChild(m_idle);
    AddChild(m_inProgress);
    AddChild(m_starting);
    AddChild(m_ending);
}

/** snActive::ResetChildren [vtable slot 6] @ 0x823E4918 | size: 0xC8 */
void snSession::snRoot::snActive::ResetChildren() {
    ResetChild(m_idle);
    ResetChild(m_inProgress);
    ResetChild(m_starting);
    ResetChild(m_ending);
}

/** snActive::OnEvent [vtable slot 12] @ 0x823E3860 | size: 0x468 */
void snSession::snRoot::snActive::OnEvent(const hsmEvent&, bool& isHandled) {
    isHandled = true;
    if (IsEvent<EvtJoin>() || IsEvent<EvtRemoteJoin>() || IsEvent<EvtJoinRequest>()) {
        GoTo(m_pMachine->m_joining);
    } else if (IsEvent<EvtLeave>() || IsEvent<EvtRemoteLeave>() || IsEvent<EvtLeaveRequest>()) {
        GoTo(m_pMachine->m_leaving);
    } else if (IsEvent<EvtMigrateSession>()) {
        GoTo(m_pMachine->m_migrating);
    } else if (IsEvent<EvtDestroy>()) {
        GoTo(m_pMachine->m_destroying);
    } else if (IsEvent<EvtChangePresence>()) {
        GoTo(m_pMachine->m_changingPresence);
    } else {
        isHandled = false;
    }
}

/** snIdle::OnEvent [vtable slot 12] @ 0x823E3CC8 | size: 0x118 */
void snSession::snRoot::snActive::snIdle::OnEvent(const hsmEvent&, bool& isHandled) {
    isHandled = true;
    if (IsEvent<EvtArbGuestRegister>()) {
        GoTo(m_arbGuestRegistering);
    } else if (IsEvent<EvtStart>()) {
        GoTo(m_pMachine->m_active.m_starting);
    } else {
        isHandled = false;
    }
}

/** snArbGuestRegistering::OnEvent [vtable slot 12] @ 0x823E3DF0 | size: 0x160 */
void snSession::snRoot::snActive::snIdle::snArbGuestRegistering::OnEvent(const hsmEvent&, bool& isHandled) {
    isHandled = true;
    if (IsEvent<EvtArbRegisterSucceeded>()) {
        m_pSession->Notify(kArbitrationRegistered);
        GoTo(m_pMachine->m_active, [this] { m_pSession->SendArbRegisterReply(true); });
    } else if (IsEvent<EvtArbRegisterFailed>()) {
        m_pSession->Notify(kArbitrationFailed);
        GoTo(m_pMachine->m_active, [this] { m_pSession->SendArbRegisterReply(false); });
    } else {
        isHandled = false;
    }
}

/** snInProgress::OnEvent [vtable slot 12] @ 0x823E3FC0 | size: 0xA8 */
void snSession::snRoot::snActive::snInProgress::OnEvent(const hsmEvent&, bool& isHandled) {
    isHandled = true;
    if (IsEvent<EvtEnd>()) {
        GoTo(m_pMachine->m_active.m_ending);
    } else {
        isHandled = false;
    }
}

// ── start ───────────────────────────────────────────────────────────────────

/** snStarting::AddChildren [vtable slot 5] @ 0x823E44E0 | size: 0x40 */
void snSession::snRoot::snActive::snStarting::AddChildren() {
    AddChild(m_arbHostRegistering);
    AddChild(m_startingSession);
}

/** snStarting::ResetChildren [vtable slot 6] @ 0x823E4520 | size: 0x80 */
void snSession::snRoot::snActive::snStarting::ResetChildren() {
    ResetChild(m_arbHostRegistering);
    ResetChild(m_startingSession);
}

void snSession::snRoot::snActive::snStarting::OnEnter() { m_pSession->BeginCommand(); }
void snSession::snRoot::snActive::snStarting::OnExit() { m_pSession->EndCommand(); }

/** snStarting::OnInitialEntry [vtable slot 13] @ 0x823E4078 | size: 0x88 */
void snSession::snRoot::snActive::snStarting::OnInitialEntry() {
    const rlSession& session = m_pSession->GetOnlineSession();
    if (session.IsArbitrated() && session.IsHost()) {
        GoTo(m_arbHostRegistering);
    } else {
        GoTo(m_startingSession);
    }
}

/** snStarting::OnEvent [vtable slot 12] @ 0x823E4278 | size: 0x268 */
void snSession::snRoot::snActive::snStarting::OnEvent(const hsmEvent&, bool& isHandled) {
    snActive& active = m_pMachine->m_active;
    isHandled = true;
    if (IsEvent<EvtArbRegisterSucceeded>()) {
        m_pSession->Notify(kArbitrationRegistered);
        GoTo(m_startingSession);
    } else if (IsEvent<EvtArbRegisterFailed>()) {
        m_pSession->Notify(kArbitrationFailed);
        GoTo(active.m_idle, [this] { m_pSession->Notify(kStartFailed); });
    } else if (IsEvent<EvtStartSucceeded>()) {
        GoTo(active.m_inProgress, [this] { OnStarted(); });
    } else if (IsEvent<EvtStartFailed>()) {
        GoTo(active.m_idle, [this] { m_pSession->Notify(kStartFailed); });
    } else {
        isHandled = false;
    }
}

/** snStarting::OnStarted @ 0x823E8660 | size: 0xD0 */
void snSession::snRoot::snActive::snStarting::OnStarted() {
    if (m_pSession->IsHost()) {
        snMessage message(g_snNetMsgStartSessionType, m_pSession->GetNonce());
        m_pSession->GetConnections().Broadcast(message, nullptr, 0, snConnectionManager::kReliable);
    }
    m_pSession->Notify(kStarted);
}

/** snStartingSession::OnEnter [vtable slot 14] @ 0x823E41F8 | size: 0x80 */
void snSession::snRoot::snActive::snStarting::snStartingSession::OnEnter() {
    Listen<snStartingSession, &snStartingSession::OnNotify>(this);
    if (!m_pSession->GetOnlineSession().Start()) {
        Post(EvtStartFailed());
    }
}

/** snStartingSession::OnNotify @ 0x823E4110 | size: 0xE8, called by 0x823EB120 */
void snSession::snRoot::snActive::snStarting::snStartingSession::OnNotify(rlSession*, rlSession::NotifyCode code, void*) {
    if (code == rlSession::kStarted) {
        Post(EvtStartSucceeded());
    } else if (code == rlSession::kStartFailed) {
        Post(EvtStartFailed());
    }
}

// ── end ─────────────────────────────────────────────────────────────────────

/** snEnding::OnEnter [vtable slot 14] @ 0x823E4698 | size: 0x90 */
void snSession::snRoot::snActive::snEnding::OnEnter() {
    m_pSession->BeginCommand();
    Listen<snEnding, &snEnding::OnNotify>(this);
    if (!m_pSession->GetOnlineSession().End()) {
        Post(EvtEndFailed());
    }
}

/** snEnding::OnNotify @ 0x823E45B0 | size: 0xE8, called by 0x823EB128 */
void snSession::snRoot::snActive::snEnding::OnNotify(rlSession*, rlSession::NotifyCode code, void*) {
    if (code == rlSession::kEnded) {
        Post(EvtEndSucceeded());
    } else if (code == rlSession::kEndFailed) {
        Post(EvtEndFailed());
    }
}

/** snEnding::OnEvent [vtable slot 12] @ 0x823E4778 | size: 0x148 */
void snSession::snRoot::snActive::snEnding::OnEvent(const hsmEvent&, bool& isHandled) {
    snActive& active = m_pMachine->m_active;
    isHandled = true;
    if (IsEvent<EvtEndSucceeded>()) {
        GoTo(active.m_idle, [this] { m_pSession->Notify(kEnded); });
    } else if (IsEvent<EvtEndFailed>()) {
        GoTo(active.m_inProgress, [this] { m_pSession->Notify(kEndFailed); });
    } else {
        isHandled = false;
    }
}

} // namespace rage
