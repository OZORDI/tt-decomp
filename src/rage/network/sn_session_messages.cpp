/**
 * sn_session_messages.cpp — a session of a network game: messages to and from other consoles
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include <cstring>

#include "platform/platform.h"
#include "rage/network/sn_session.hpp"

namespace rage {

// ── sent messages ───────────────────────────────────────────────────────────

/** To all other consoles, but not to the one of a remote gamer. */
void snSession::BroadcastAbout(const snGamer& gamer, datBitBuffer& message) {
    const rlPeerDescriptor address = gamer.GetAddress();
    const bool isRemote = gamer.IsRemote();
    m_pConnections->Broadcast(message, isRemote ? &address : nullptr, isRemote ? 1 : 0,
                              snConnectionManager::kReliable);
}

/** snSession::SendAddGamer @ 0x823E7310 | size: 0x148 */
void snSession::SendAddGamer(const snGamer& gamer) {
    snJoinInfo info;
    const datBitBuffer* data = gamer.GetData();
    info.Set(gamer.GetId(), m_nonce, gamer.GetAddress(), m_session.GetSlotType(gamer.GetId()), data);
    snNetMsgAddGamer message(info);
    BroadcastAbout(gamer, message);
}

/** snSession::SendRemoveGamer @ 0x823E7458 | size: 0x190 */
void snSession::SendRemoveGamer(const snGamer& gamer) {
    snLeaveInfo info;
    info.m_gamerId = gamer.GetId();
    info.m_nonce = m_nonce;
    snMessage message(g_snNetMsgRemoveGamerType);
    info.Write(message);
    BroadcastAbout(gamer, message);
}

/** snSession::SendArbRegisterReply @ 0x823E75E8 | size: 0xF8 */
void snSession::SendArbRegisterReply(bool hasSucceeded) {
    snMessage message(g_snNetMsgArbRegisterReplyType);
    if (message.AppendBool(hasSucceeded)) {
        message.AppendU64(m_nonce);
    }
    m_pConnections->SendTo(GetHostAddress(), message);
}

// ── received messages ───────────────────────────────────────────────────────

/** snSession::HandleMessage @ 0x823E76E0 | size: 0x808, called by 0x823EB130 */
uint32_t snSession::HandleMessage(const rlPeerDescriptor& from, int connection, datBitBuffer& message) {
    const uint32_t id = message.GetMessageType();
    if (IsMessage(id, g_netNotifyDropMessageType)) {
        if (m_pConnections->IsConnected(from, this)) {
            m_commands.Post(EvtDroppedConnection(connection, from));
        }
        return kMessageHandled;
    }
    if (IsMessage(id, g_netNotifyCloseMessageType)) {
        if (m_pConnections->IsConnected(from, this)) {
            m_commands.Post(EvtClosedConnection(connection, from));
        }
        return kMessageHandled;
    }
    if (!Exists()) {
        return kMessageIgnored;
    }
    if (IsHost()) {
        return HandleGuestMessage(id, from, message);
    }
    if (connection >= 0 && m_hostAddress.IsSameConsole(from)) {
        return HandleHostMessage(id, message);
    }
    return kMessageIgnored;
}

/** Messages that the host gets. */
uint32_t snSession::HandleGuestMessage(uint32_t id, const rlPeerDescriptor& from, datBitBuffer& message) {
    if (IsMessage(id, g_snNetMsgConfigRequestType)) {
        return HandleConfigRequest(from, message);
    }
    if (IsMessage(id, g_snNetMsgJoinRequestType)) {
        EvtJoinRequest event;
        event.m_request.Read(message);
        if (event.m_request.m_info.m_nonce == m_nonce) {
            m_commands.Post(event);
            return kMessageHandled;
        }
    } else if (IsMessage(id, g_snNetMsgLeaveRequestType)) {
        EvtLeaveRequest event;
        event.m_info.Read(message);
        if (event.m_info.m_nonce == m_nonce) {
            m_commands.Post(event);
            return kMessageHandled;
        }
    }
    return kMessageIgnored;
}

/** Another console wants to know more about the session. It has no connection yet. */
uint32_t snSession::HandleConfigRequest(const rlPeerDescriptor& from, datBitBuffer& message) {
    uint64_t requestId = 0;   // the original does not initialise it
    rlSessionInfo info;
    if (message.ReadU64(&requestId)) {
        message.ReadBytes(&info, sizeof(info));
    }
    if (std::memcmp(&info.m_session, &GetInfo().m_session, sizeof(info.m_session)) != 0) {
        return kMessageIgnored;
    }
    snConfigReply reply;
    reply.m_requestId = requestId;
    reply.m_nonce = m_nonce;
    reply.m_config = m_session.GetConfig();
    reply.m_isInProgress = m_session.IsInProgress();
    netAddress target;
    if (m_pConnections->Resolve(from, *this, target)) {
        snNetMsgConfigReply answer(reply);
        m_pConnections->SendUnconnected(target, answer);
    }
    return kMessageHandled;
}

/** True if a message without other data is about this session. */
bool snSession::HasNonce(datBitBuffer& message) const {
    uint64_t nonce = 0;   // the original does not initialise it
    message.ReadU64(&nonce);
    return nonce == m_nonce;
}

/** Messages that a guest gets. */
uint32_t snSession::HandleHostMessage(uint32_t id, datBitBuffer& message) {
    if (IsMessage(id, g_snNetMsgChangePresenceType)) {
        snPresenceChange change;
        change.Read(message);
        if (change.m_nonce == m_nonce) {
#if !TT_PLATFORM_XBOX360
            if (!snIsSameKind(change.m_info, GetInfo())) {
                return kMessageHandled;
            }
#endif
            EvtChangePresence event;
            event.m_flags = change.m_flags;
            event.m_info = change.m_info;
            event.m_nonce = change.m_arbitrationNonce;
            m_commands.Post(event);
            return kMessageHandled;
        }
    } else if (IsMessage(id, g_snNetMsgAddGamerType)) {
        EvtRemoteJoin event;
        if (event.m_info.Read(message)) {
            ReadGamerData(message, event.m_info.m_data);
        }
        if (event.m_info.m_nonce == m_nonce) {
            if (!HasMember(event.m_info.m_gamerId)) {
                m_commands.Post(event);
            }
            return kMessageHandled;
        }
    } else if (IsMessage(id, g_snNetMsgRemoveGamerType)) {
        EvtRemoteLeave event;
        event.m_info.Read(message);
        if (event.m_info.m_nonce == m_nonce) {
            m_commands.Post(event);
            return kMessageHandled;
        }
    } else if (IsMessage(id, g_snNetMsgArbRegisterRequestType)) {
        if (HasNonce(message)) {
            m_commands.Post(EvtArbGuestRegister(m_nonce));
        }
        return kMessageIgnored;   // sic
    } else if (IsMessage(id, g_snNetMsgStartSessionType)) {
        if (HasNonce(message)) {
            Start();
            return kMessageHandled;
        }
    } else if (IsMessage(id, g_snNetMsgEndSessionType)) {
        if (HasNonce(message)) {
            End();
            return kMessageHandled;
        }
    }
    return kMessageIgnored;
}

} // namespace rage
