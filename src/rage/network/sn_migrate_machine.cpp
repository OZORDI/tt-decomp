/**
 * sn_migrate_machine.cpp — part of the state machine of a session that changes its host
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "platform/platform.h"
#include "rage/network/sn_migrate_machine.hpp"

#include "rage/network/sn_session.hpp"

namespace rage {

// ── machine ─────────────────────────────────────────────────────────────────

/** snMigrateMachine::AddChildren [vtable slot 5] @ 0x823E2448 | size: 0x40 */
void snMigrateMachine::AddChildren() {
    AddChild(m_acquiringHost);
    AddChild(m_migratingAsGuest);
}

/** snMigrateMachine::ResetChildren [vtable slot 6] @ 0x823E2488 | size: 0x80 */
void snMigrateMachine::ResetChildren() {
    ResetChild(m_acquiringHost);
    ResetChild(m_migratingAsGuest);
}

/** snMigrateMachine::OnEnter [vtable slot 14] @ 0x823F2788 | size: 0x60 */
void snMigrateMachine::OnEnter() {
    m_pSession->Notify(snSession::kMigrating);
    Listen<snMigrateMachine, &snMigrateMachine::OnNotify>(this);
}

/** snMigrateMachine::OnInitialEntry [vtable slot 13] @ 0x823E18F8 | size: 0x110 */
void snMigrateMachine::OnInitialEntry() {
    m_newHost = GetEvent<EvtMigrateSession>().m_newHost;
    if (m_newHost.IsSameConsole(m_pSession->GetFirstGamer()->GetAddress())) {
        GoTo(m_acquiringHost);
    } else {
        GoTo(m_migratingAsGuest);
    }
}

/** snMigrateMachine::OnNotify @ 0x823F25E8 | size: 0x138, called by 0x823F3190 */
void snMigrateMachine::OnNotify(rlSession*, rlSession::NotifyCode code, void*) {
    if (code == rlSession::kMigrated) {
        Post(EvtSessionMigrateSucceeded());
    } else if (code == rlSession::kMigrateFailed) {
        Post(EvtSessionMigrateFailed());
    }
}

/** snMigrateMachine::FinishMigration @ 0x823F2720 | size: 0x68 */
void snMigrateMachine::FinishMigration() {
    if (!m_pSession->IsHost()) {
        m_pSession->GetConnections().UpdateAddresses(netChannel::kAllQueues);
    }
    m_pSession->UpdateHostAddress();
    m_pSession->Notify(snSession::kMigrated);
}

/** snMigrateMachine::OnEvent [vtable slot 12] @ 0x823E1A08 | size: 0x1F0 */
void snMigrateMachine::OnEvent(const hsmEvent&, bool& isHandled) {
    isHandled = true;
    if (IsEvent<EvtAcquireHostSucceeded>()) {
        FinishMigration();
        Post(EvtMigrateSucceeded());
    } else if (IsEvent<EvtAcquireHostFailed>()) {
        m_pSession->Notify(snSession::kMigrateFailed);
        Post(EvtMigrateFailed());
    } else if (IsEvent<EvtMigrateAsGuestSucceeded>()) {
        FinishMigration();
        Post(EvtMigrateSucceeded());
    } else if (IsEvent<EvtMigrateAsGuestFailed>()) {
        m_pSession->Notify(snSession::kMigrateFailed);
        Post(EvtMigrateFailed());
    } else {
        isHandled = false;
    }
}

// ── as the new host ─────────────────────────────────────────────────────────

/** snAcquiringHost::AddChildren [vtable slot 5] @ 0x823E1F40 | size: 0x40 */
void snMigrateMachine::snAcquiringHost::AddChildren() {
    AddChild(m_migrating);
    AddChild(m_notifyingGuests);
}

/** snAcquiringHost::ResetChildren [vtable slot 6] @ 0x823E1F80 | size: 0x80 */
void snMigrateMachine::snAcquiringHost::ResetChildren() {
    ResetChild(m_migrating);
    ResetChild(m_notifyingGuests);
}

/** snAcquiringHost::OnEnter [vtable slot 14] @ 0x823F2828 | size: 0x108 */
void snMigrateMachine::snAcquiringHost::OnEnter() {
    m_attempts = 0;
    m_guestCount = 0;
    for (const snPeer* peer = m_pSession->GetPeers().First(); peer != nullptr;
         peer = snSession::PeerMap::Next(peer)) {
        m_guests[m_guestCount] = peer->GetAddress();
        ++m_guestCount;
    }
}

/**
 * snAcquiringHost::OnExit [vtable slot 15] @ 0x823F2A08 | size: 0xE8
 * The guests that have not answered must leave.
 */
void snMigrateMachine::snAcquiringHost::OnExit() {
    for (int i = 0; i < m_guestCount; ++i) {
        snGamer* gamers[snPeer::kMaxGamers];
        const int count = m_pSession->GetGamers(m_guests[i], gamers, snPeer::kMaxGamers);
        for (int j = 0; j < count; ++j) {
            m_pSession->Kick(gamers[j]);
        }
    }
}

/** snAcquiringHost::RemoveGuest @ 0x823F2930 | size: 0xD8 */
void snMigrateMachine::snAcquiringHost::RemoveGuest(const rlPeerDescriptor& address) {
    for (int i = 0; i < m_guestCount; ++i) {
        if (address.IsSameConsole(m_guests[i])) {
            m_guests[i] = m_guests[m_guestCount - 1];
            --m_guestCount;
            return;
        }
    }
}

/** snMigrating::OnEnter [vtable slot 14] @ 0x823E1C78 | size: 0x70 */
void snMigrateMachine::snAcquiringHost::snMigrating::OnEnter() {
    if (!m_pMachine->m_pSession->GetOnlineSession().Migrate(nullptr, 0)) {
        Post(EvtAcquireHostFailed());
    }
}

/** snMigrating::OnEvent [vtable slot 12] @ 0x823E1CE8 | size: 0x100 */
void snMigrateMachine::snAcquiringHost::snMigrating::OnEvent(const hsmEvent&, bool& isHandled) {
    isHandled = true;
    if (IsEvent<EvtSessionMigrateSucceeded>()) {
        GoTo(m_pMachine->m_acquiringHost.m_notifyingGuests);
    } else if (IsEvent<EvtSessionMigrateFailed>()) {
        Post(EvtAcquireHostFailed());
    } else {
        isHandled = false;
    }
}

/** snNotifyingGuests::OnEnter [vtable slot 14] @ 0x823E1DF8 | size: 0xA8 */
void snMigrateMachine::snAcquiringHost::snNotifyingGuests::OnEnter() {
    constexpr int kMaxAttempts = 10, kRetryMs = 500;
    Listen<snNotifyingGuests, &snNotifyingGuests::OnMessage>(this);
    if (m_pMachine->m_acquiringHost.m_attempts++ >= kMaxAttempts) {
        Post(EvtAcquireHostSucceeded());
        return;
    }
    NotifyGuests();
    SetTimeout(kRetryMs);
}

/** snNotifyingGuests::OnEvent [vtable slot 12] @ 0x823E1EA0 | size: 0xA0 */
void snMigrateMachine::snAcquiringHost::snNotifyingGuests::OnEvent(const hsmEvent&, bool& isHandled) {
    isHandled = true;
    if (IsTimeout()) {
        GoTo(m_pMachine->m_acquiringHost.m_notifyingGuests);   // tries again
    } else {
        isHandled = false;
    }
}

/** snNotifyingGuests::NotifyGuests @ 0x823F2AF0 | size: 0x1A8 */
void snMigrateMachine::snAcquiringHost::snNotifyingGuests::NotifyGuests() {
    snAcquiringHost& host = m_pMachine->m_acquiringHost;
    snConnectionManager& connections = m_pSession->GetConnections();
    snMigration migration;
    migration.m_nonce = m_pSession->GetNonce();
    migration.m_info = m_pSession->GetInfo();
    migration.m_arbitrationNonce = m_pSession->GetOnlineSession().GetConfig().m_arbitrationNonce;

    for (int i = 0; i < host.m_guestCount; ++i) {
        const rlPeerDescriptor& guest = host.m_guests[i];
        if (!connections.IsConnected(guest, m_pSession)) {
            host.RemoveGuest(guest);
            --i;
            continue;
        }
        snNetMsgMigrateSession message(migration);
        connections.SendTo(guest, message);
    }
    if (host.m_guestCount <= 0) {
        Post(EvtAcquireHostSucceeded());
    }
}

/** snNotifyingGuests::OnMessage @ 0x823F2C98 | size: 0x178, called by 0x823F3198 */
uint32_t snMigrateMachine::snAcquiringHost::snNotifyingGuests::OnMessage(const rlPeerDescriptor& from,
                                                                         int /*connection*/,
                                                                         datBitBuffer& message) {
    if (!IsMessage(message, g_snNetMsgMigrateAckType)) {
        return kMessageIgnored;
    }
    uint64_t nonce = 0;   // the original does not initialise it
    message.ReadU64(&nonce);
    if (nonce != m_pSession->GetNonce()) {
        return kMessageHandled;
    }
    snAcquiringHost& host = m_pMachine->m_acquiringHost;
    snConnectionManager& connections = m_pSession->GetConnections();
    for (int i = 0; i < host.m_guestCount; ++i) {
        if (from.IsSameConsole(host.m_guests[i])) {
            host.RemoveGuest(from);
            --i;
            connections.UpdateAddress(from, netChannel::kAllQueues);
        } else if (!connections.IsConnected(host.m_guests[i], m_pSession)) {
            host.RemoveGuest(from);   // sic: not the guest without a connection
            --i;
        }
    }
    if (host.m_guestCount <= 0) {
        Post(EvtAcquireHostSucceeded());
    }
    return kMessageHandled;
}

// ── as a guest of the new host ──────────────────────────────────────────────

/** snMigratingAsGuest::AddChildren [vtable slot 5] @ 0x823E2388 | size: 0x40 */
void snMigrateMachine::snMigratingAsGuest::AddChildren() {
    AddChild(m_waitingForMessage);
    AddChild(m_migrating);
}

/** snMigratingAsGuest::ResetChildren [vtable slot 6] @ 0x823E23C8 | size: 0x80 */
void snMigrateMachine::snMigratingAsGuest::ResetChildren() {
    ResetChild(m_waitingForMessage);
    ResetChild(m_migrating);
}

/** snWaitingForMigrateMsg::OnEnter [vtable slot 14] @ 0x823E2020 | size: 0x58 */
void snMigrateMachine::snMigratingAsGuest::snWaitingForMigrateMsg::OnEnter() {
    constexpr int kTimeoutMs = 10000;
    m_hasMessage = 0;
    Listen<snWaitingForMigrateMsg, &snWaitingForMigrateMsg::OnMessage>(this);
    SetTimeout(kTimeoutMs);
}

/** snWaitingForMigrateMsg::OnMessage @ 0x823F2E10 | size: 0x1C0, called by 0x823F31A0 */
uint32_t snMigrateMachine::snMigratingAsGuest::snWaitingForMigrateMsg::OnMessage(const rlPeerDescriptor& from,
                                                                                 int /*connection*/,
                                                                                 datBitBuffer& message) {
    const bool isMigration = IsMessage(message, g_snNetMsgMigrateSessionType);
    if (m_hasMessage || !isMigration || !from.IsSameConsole(m_pMachine->m_newHost)) {
        return kMessageIgnored;
    }
    EvtDoGuestMigrate event;
    event.m_migration.Read(message);
    if (event.m_migration.m_nonce == m_pSession->GetNonce()) {
#if !TT_PLATFORM_XBOX360
        if (!snIsSameKind(event.m_migration.m_info, m_pSession->GetInfo())) {
            return kMessageHandled;
        }
#endif
        m_hasMessage = 1;
        Post(event);
    }
    return kMessageHandled;
}

/** snWaitingForMigrateMsg::OnEvent [vtable slot 12] @ 0x823E2078 | size: 0x100 */
void snMigrateMachine::snMigratingAsGuest::snWaitingForMigrateMsg::OnEvent(const hsmEvent&,
                                                                           bool& isHandled) {
    isHandled = true;
    if (IsTimeout()) {
        Post(EvtMigrateAsGuestFailed());
    } else if (IsEvent<EvtDoGuestMigrate>()) {
        GoTo(m_pMachine->m_migratingAsGuest.m_migrating);
    } else {
        isHandled = false;
    }
}

/** snMigrating::OnEnter [vtable slot 14] @ 0x823E2188 | size: 0xA0 */
void snMigrateMachine::snMigratingAsGuest::snMigrating::OnEnter() {
    const snMigration& migration = GetEvent<EvtDoGuestMigrate>().m_migration;
    if (!m_pMachine->m_pSession->GetOnlineSession().Migrate(&migration.m_info, migration.m_arbitrationNonce)) {
        Post(EvtMigrateAsGuestFailed());
    }
}

/** snMigrating::OnEvent [vtable slot 12] @ 0x823E2228 | size: 0x160 */
void snMigrateMachine::snMigratingAsGuest::snMigrating::OnEvent(const hsmEvent&, bool& isHandled) {
    isHandled = true;
    if (IsEvent<EvtSessionMigrateSucceeded>()) {
        AnswerHost();
        Post(EvtMigrateAsGuestSucceeded());
    } else if (IsEvent<EvtSessionMigrateFailed>()) {
        Post(EvtMigrateAsGuestFailed());
    } else {
        isHandled = false;
    }
}

/** snMigrating::AnswerHost @ 0x823F2FD0 | size: 0xE8 */
void snMigrateMachine::snMigratingAsGuest::snMigrating::AnswerHost() {
    snMessage message(g_snNetMsgMigrateAckType, m_pSession->GetNonce());
    m_pSession->GetConnections().SendTo(m_pMachine->m_newHost, message);
}

} // namespace rage
