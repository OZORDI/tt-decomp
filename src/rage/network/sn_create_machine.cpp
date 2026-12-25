/**
 * sn_create_machine.cpp — part of the state machine of a session that creates the session
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage/debug_log.h"
#include "rage/network/sn_create_machine.hpp"

#include "rage/network/sn_session.hpp"

namespace rage {

rlSession& snCreateMachine::GetOnlineSession() const { return m_pSession->GetOnlineSession(); }

// ── machine ─────────────────────────────────────────────────────────────────

/** snCreateMachine::AddChildren [vtable slot 5] @ 0x823DEBC0 | size: 0x78 */
void snCreateMachine::AddChildren() {
    AddChild(m_creatingHost);
    AddChild(m_creatingGuest);
    AddChild(m_creatingOffline);
    AddChild(m_requestingConfig);
    AddChild(m_applyingConfig);
    AddChild(m_startingSession);
    AddChild(m_destroyingSession);
}

/** snCreateMachine::ResetChildren [vtable slot 6] @ 0x823DEC38 | size: 0x130 */
void snCreateMachine::ResetChildren() {
    ResetChild(m_creatingHost);
    ResetChild(m_creatingGuest);
    ResetChild(m_creatingOffline);
    ResetChild(m_requestingConfig);
    ResetChild(m_applyingConfig);
    ResetChild(m_startingSession);
    ResetChild(m_destroyingSession);
}

/** snCreateMachine::OnEnter [vtable slot 14] @ 0x823DDA70 | size: 0x3C */
void snCreateMachine::OnEnter() {
    m_sessionHandler.Unbind();
    m_pGamer = nullptr;
    m_nonce = 0;
    m_attempts = 0;
    m_requestId = 0;
    m_isInProgress = 0;
    GetOnlineSession().AddHandler(&m_sessionHandler);
}

/** snCreateMachine::OnInitialEntry [vtable slot 13] @ 0x823DDAB0 | size: 0x198 */
void snCreateMachine::OnInitialEntry() {
    if (IsEvent<EvtHostCreate>()) {
        GoTo(m_creatingHost);
    } else if (IsEvent<EvtGuestCreate>()) {
        GoTo(m_creatingGuest);
    } else if (IsEvent<EvtOfflineCreate>()) {
        GoTo(m_creatingOffline);
    } else {
        Post(EvtCreateFailed());
    }
}

bool snCreateMachine::HostOnline() {
    const auto& event = GetEvent<EvtHostCreate>();
    return GetOnlineSession().HostOnline(event.m_pGamer, event.m_type, event.m_publicSlots, event.m_privateSlots,
                                         &event.m_attributes, event.m_flags);
}

bool snCreateMachine::GuestOnline() {
    const auto& event = GetEvent<EvtGuestCreate>();
    return GetOnlineSession().GuestOnline(event.m_pGamer, event.m_type, &event.m_info, event.m_flags,
                                          event.m_isRanked);
}

bool snCreateMachine::HostOffline() {
    const auto& event = GetEvent<EvtOfflineCreate>();
    return GetOnlineSession().HostOffline(event.m_pGamer, &event.m_attributes, event.m_flags);
}

/** Takes the settings that the host has sent. */
bool snCreateMachine::ApplyConfig() {
    const snConfigReply& reply = GetEvent<EvtReceivedConfig>().m_reply;
    m_nonce = reply.m_nonce;
    m_isInProgress = reply.m_isInProgress;
    return GetOnlineSession().Resolve(&reply.m_config);
}

/** snCreateMachine::Operation::OnExit [vtable slot 15] @ 0x823DDD58 | size: 0x18 */
void snCreateMachine::Operation::OnExit() { m_pMachine->m_sessionHandler.Unbind(); }

// ── host ────────────────────────────────────────────────────────────────────

/** snHsmCreatingHost::OnEnter [vtable slot 14] @ 0x823DDC58 | size: 0x100 */
void snCreateMachine::snHsmCreatingHost::OnEnter() {
    m_pMachine->m_pGamer = GetEvent<EvtHostCreate>().m_pGamer;
    m_pMachine->m_nonce = CreateNonce();
    if (!m_pMachine->HostOnline()) {
        Post(EvtCreateFailed());
    }
    m_pMachine->SetOperation(*this);
}

/** snHsmCreatingHost::OnNotify @ 0x823DDD70 | size: 0x88, called by 0x823EB0C0 */
void snCreateMachine::snHsmCreatingHost::OnNotify(rlSession*, rlSession::NotifyCode code, void*) {
    if (code == rlSession::kHostCreated) {
        Post(m_pMachine->CreateSucceededEvent());
    } else if (code == rlSession::kHostCreateFailed) {
        Post(EvtCreateFailed());
    }
}

// ── guest ───────────────────────────────────────────────────────────────────

/** snHsmCreatingGuest::OnEnter [vtable slot 14] @ 0x823DDE08 | size: 0x100 */
void snCreateMachine::snHsmCreatingGuest::OnEnter() {
    m_pMachine->m_pGamer = GetEvent<EvtGuestCreate>().m_pGamer;
    m_pMachine->m_nonce = 0;   // the host has the right one
    if (!m_pMachine->GuestOnline()) {
        Post(EvtCreateFailed());
    }
    m_pMachine->SetOperation(*this);
}

/** snHsmCreatingGuest::OnNotify @ 0x823DDF08 | size: 0xE4, called by 0x823EB0C8 */
void snCreateMachine::snHsmCreatingGuest::OnNotify(rlSession*, rlSession::NotifyCode code, void*) {
    if (code == rlSession::kGuestCreated) {
        Post(EvtGuestCreateSucceeded());
    } else if (code == rlSession::kGuestCreateFailed) {
        Post(EvtCreateFailed());
    }
}

/** snHsmCreatingGuest::OnEvent [vtable slot 12] @ 0x823DDFF0 | size: 0xA4 */
void snCreateMachine::snHsmCreatingGuest::OnEvent(const hsmEvent&, bool& isHandled) {
    isHandled = true;
    if (IsEvent<EvtGuestCreateSucceeded>()) {
        GoTo(m_pMachine->m_requestingConfig);
    } else {
        isHandled = false;
    }
}

bool snCreateMachine::IsConnectedToHost() const {
    const snConnection* connection = m_pSession->GetConnections().Find(m_hostAddress);
    return connection != nullptr && connection->GetId() >= 0;
}

bool snCreateMachine::HasGivenUp() const {
    constexpr int kMaxAttempts = 10, kMaxAttemptsIfConnected = 20;
    return (IsConnectedToHost() && m_attempts >= kMaxAttemptsIfConnected) ||
           (!IsConnectedToHost() && m_attempts >= kMaxAttempts);
}

/** snHsmRequestingConfig::OnEnter [vtable slot 14] @ 0x823DE238 | size: 0x1D0 */
void snCreateMachine::snHsmRequestingConfig::OnEnter() {
    constexpr int kRetryMs = 500;
    m_messageHandler.Bind<snHsmRequestingConfig, &snHsmRequestingConfig::OnMessage>(this);
    m_pMachine->m_pSession->GetConnections().AddHandler(&m_messageHandler);
    if (!m_pMachine->HasGivenUp() && m_pMachine->SendConfigRequest()) {
        rage_DebugLog("Attempt:%d to request session config from host", m_pMachine->m_attempts);
        ++m_pMachine->m_attempts;
        SetTimeout(kRetryMs);
    } else {
        Post(EvtRequestConfigFailed());
    }
}

/** snHsmRequestingConfig::OnExit [vtable slot 15] @ 0x823DE408 | size: 0x48 */
void snCreateMachine::snHsmRequestingConfig::OnExit() {
    m_pMachine->m_pSession->GetConnections().RemoveHandler(&m_messageHandler);
}

/** snHsmRequestingConfig::OnEvent [vtable slot 12] @ 0x823DE450 | size: 0x190 */
void snCreateMachine::snHsmRequestingConfig::OnEvent(const hsmEvent&, bool& isHandled) {
    isHandled = true;
    if (IsEvent<EvtReceivedConfig>()) {
        GoTo(m_pMachine->m_applyingConfig);
    } else if (IsEvent<EvtRequestConfigFailed>()) {
        GoTo(m_pMachine->m_destroyingSession);
    } else if (IsTimeout()) {
        GoTo(m_pMachine->m_requestingConfig);   // tries again
    } else {
        isHandled = false;
    }
}

/** snCreateMachine::SendConfigRequest @ 0x823F2178 | size: 0x270 */
bool snCreateMachine::SendConfigRequest() {
    m_requestId = CreateNonce();
    const rlSessionInfo& info = m_pSession->GetInfo();
    m_hostAddress.m_address = info.m_session.hostAddress;

    netAddress target;
    if (!m_pSession->GetConnections().Resolve(m_hostAddress, *m_pSession, target)) {
        rage_DebugLog("Error retrieving host network address");
        return false;
    }
    snMessage message(g_snNetMsgConfigRequestType);
    if (message.AppendU64(m_requestId)) {
        message.AppendBytes(&info, sizeof(info));
    }
    if (!m_pSession->GetConnections().SendUnconnected(target, message)) {
        rage_DebugLog("Error sending config request message");
        return false;
    }
    return true;
}

/** snHsmRequestingConfig::OnMessage @ 0x823F23E8 | size: 0x19C, called by 0x823EB0D8 */
uint32_t snCreateMachine::snHsmRequestingConfig::OnMessage(const rlPeerDescriptor& from, int /*connection*/,
                                                           datBitBuffer& message) {
    if (!from.IsSameConsole(m_pMachine->m_hostAddress) || !IsMessage(message, g_snNetMsgConfigReplyType)) {
        return kMessageIgnored;
    }
    EvtReceivedConfig event;
    event.m_reply.Read(message);
    if (event.m_reply.m_requestId != m_pMachine->m_requestId) {
        return kMessageIgnored;
    }
    m_pSession->DispatchNow(event);
    return kMessageHandled;
}

/** snHsmApplyingConfig::OnEnter [vtable slot 14] @ 0x823DE5F0 | size: 0xD8 */
void snCreateMachine::snHsmApplyingConfig::OnEnter() {
    if (!m_pMachine->ApplyConfig()) {
        Post(EvtApplyConfigFailed());
    }
    m_pMachine->SetOperation(*this);
}

/** snHsmApplyingConfig::OnNotify @ 0x823DE6C8 | size: 0x120, called by 0x823EB0E0 */
void snCreateMachine::snHsmApplyingConfig::OnNotify(rlSession*, rlSession::NotifyCode code, void*) {
    if (code == rlSession::kResolved) {
        if (m_pMachine->m_isInProgress) {
            Post(EvtStartInProgressSession());
        } else {
            Post(m_pMachine->CreateSucceededEvent());
        }
    } else if (code == rlSession::kResolveFailed) {
        Post(EvtApplyConfigFailed());
    }
}

/** snHsmApplyingConfig::OnEvent [vtable slot 12] @ 0x823DE7E8 | size: 0x120 */
void snCreateMachine::snHsmApplyingConfig::OnEvent(const hsmEvent&, bool& isHandled) {
    isHandled = true;
    if (IsEvent<EvtStartInProgressSession>()) {
        GoTo(m_pMachine->m_startingSession);
    } else if (IsEvent<EvtApplyConfigFailed>()) {
        GoTo(m_pMachine->m_destroyingSession);
    } else {
        isHandled = false;
    }
}

/** snHsmStartingSession::OnEnter [vtable slot 14] @ 0x823DE918 | size: 0x78 */
void snCreateMachine::snHsmStartingSession::OnEnter() {
    if (!m_pMachine->GetOnlineSession().Start()) {
        Post(EvtStartSessionFailed());
    }
    m_pMachine->SetOperation(*this);
}

/** snHsmStartingSession::OnNotify @ 0x823DE990 | size: 0x88, called by 0x823EB0E8 */
void snCreateMachine::snHsmStartingSession::OnNotify(rlSession*, rlSession::NotifyCode code, void*) {
    if (code == rlSession::kStarted) {
        Post(m_pMachine->CreateSucceededEvent());
    } else if (code == rlSession::kStartFailed) {
        Post(EvtStartSessionFailed());
    }
}

/** snHsmStartingSession::OnEvent [vtable slot 12] @ 0x823DEA18 | size: 0xA4 */
void snCreateMachine::snHsmStartingSession::OnEvent(const hsmEvent&, bool& isHandled) {
    isHandled = true;
    if (IsEvent<EvtStartSessionFailed>()) {
        GoTo(m_pMachine->m_destroyingSession);
    } else {
        isHandled = false;
    }
}

/** snHsmDestroyingSession::OnEnter [vtable slot 14] @ 0x823DEAD0 | size: 0x78 */
void snCreateMachine::snHsmDestroyingSession::OnEnter() {
    if (!m_pMachine->GetOnlineSession().Destroy()) {
        Post(EvtCreateFailed());
    }
    m_pMachine->SetOperation(*this);
}

/** snHsmDestroyingSession::OnNotify @ 0x823DEB48 | size: 0x78, called by 0x823EB0F0 */
void snCreateMachine::snHsmDestroyingSession::OnNotify(rlSession*, rlSession::NotifyCode code, void*) {
    if (code == rlSession::kDestroyed || code == rlSession::kDestroyFailed) {
        Post(EvtCreateFailed());
    }
}

// ── offline ─────────────────────────────────────────────────────────────────

/** snHsmCreatingOffline::OnEnter [vtable slot 14] @ 0x823DE0A8 | size: 0xF8 */
void snCreateMachine::snHsmCreatingOffline::OnEnter() {
    m_pMachine->m_pGamer = GetEvent<EvtOfflineCreate>().m_pGamer;
    m_pMachine->m_nonce = CreateNonce();
    if (!m_pMachine->HostOffline()) {
        Post(EvtCreateFailed());
    }
    m_pMachine->SetOperation(*this);
}

/** snHsmCreatingOffline::OnNotify @ 0x823DE1A0 | size: 0x88, called by 0x823EB0D0 */
void snCreateMachine::snHsmCreatingOffline::OnNotify(rlSession*, rlSession::NotifyCode code, void*) {
    if (code == rlSession::kOfflineCreated) {
        Post(m_pMachine->CreateSucceededEvent());
    } else if (code == rlSession::kOfflineCreateFailed) {
        Post(EvtCreateFailed());
    }
}

} // namespace rage
