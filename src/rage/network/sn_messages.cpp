/**
 * sn_messages.cpp — messages that the sessions of different consoles send to each other
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage/network/sn_messages.hpp"

namespace rage {

// The functions that link these records are 0x40 bytes long and start at 0x82582C68.
netMessageType g_snNetMsgConfigRequestType{"snNetMsgConfigRequest"};
netMessageType g_snNetMsgConfigReplyType{"snNetMsgConfigReply"};
netMessageType g_snNetMsgAddGamerType{"snNetMsgAddGamer"};
netMessageType g_snNetMsgJoinRequestType{"snNetMsgJoinRequest"};
netMessageType g_snNetMsgJoinReplyType{"snNetMsgJoinReply"};
netMessageType g_snNetMsgRemoveGamerType{"snNetMsgRemoveGamer"};
netMessageType g_snNetMsgLeaveRequestType{"snNetMsgLeaveRequest"};
netMessageType g_snNetMsgLeaveReplyType{"snNetMsgLeaveReply"};
netMessageType g_snNetMsgStartSessionType{"snNetMsgStartSession"};
netMessageType g_snNetMsgEndSessionType{"snNetMsgEndSession"};
netMessageType g_snNetMsgChangePresenceType{"snNetMsgChangePresence"};
netMessageType g_snNetMsgChangePresenceReplyType{"snNetMsgChangePresenceReply"};
netMessageType g_snNetMsgMigrateSessionType{"snNetMsgMigrateSession"};
netMessageType g_snNetMsgMigrateAckType{"snNetMsgMigrateAck"};
netMessageType g_snNetMsgSyslinkRequestType{"snNetMsgSyslinkRequest"};
netMessageType g_snNetMsgSyslinkReplyType{"snNetMsgSyslinkReply"};
netMessageType g_snNetMsgArbRegisterRequestType{"snNetMsgArbRegisterRequest"};
netMessageType g_snNetMsgArbRegisterReplyType{"snNetMsgArbRegisterReply"};

// ── data ────────────────────────────────────────────────────────────────────

bool snConfigReply::Read(netBitBuffer& message) {
    uint32_t isInProgress;
    if (!message.ReadU64(&m_requestId) || !message.ReadU64(&m_nonce) || !ReadConfig(message, m_config)) {
        return false;
    }
    const bool isRead = message.ReadU32(&isInProgress, 1);
    m_isInProgress = isInProgress != 0;
    return isRead;
}

bool snJoinRequest::Read(netBitBuffer& message) {
    uint32_t includesPrivate;
    if (!m_info.Read(message) || !ReadGamerData(message, m_info.m_data)) {
        return false;
    }
    const bool isRead = message.ReadU32(&includesPrivate, 1);
    m_includesPrivate = includesPrivate != 0;
    return isRead;
}

void snSyslinkRequest::Read(netBitBuffer& message) {
    if (message.ReadU64(&m_nonce)) {
        ReadGamerData(message, m_data);
    }
}

void snSyslinkReply::Read(netBitBuffer& message) {
    if (message.ReadU64(&m_nonce) && ReadDetail(message, m_detail)) {
        ReadGamerData(message, m_data);
    }
}

/** snSyslinkReply::AppendDetail @ 0x823EDE60 | size: 0x138 */
bool snSyslinkReply::AppendDetail(netBitBuffer& message, const rlSessionDetail& detail) const {
    if (!message.AppendSigned(detail.m_publicSlots, 32) || !message.AppendSigned(detail.m_filledPublicSlots, 32) ||
        !message.AppendSigned(detail.m_privateSlots, 32) || !message.AppendSigned(detail.m_filledPrivateSlots, 32) ||
        message.AppendString(detail.m_name) == 0 ||
        message.AppendBytes(&detail.m_info, sizeof(detail.m_info)) != static_cast<int>(sizeof(detail.m_info))) {
        return false;
    }
    const int size = detail.m_attributes.GetSize();
    return message.AppendUnsigned(static_cast<uint32_t>(size), 32) &&
           (size == 0 || message.AppendBytes(&detail.m_attributes, size) == size);
}

/** snSyslinkReply::ReadDetail @ 0x823EDF98 | size: 0x198 */
bool snSyslinkReply::ReadDetail(netBitBuffer& message, rlSessionDetail& detail) const {
    detail.Clear();
    if (!message.ReadS32(&detail.m_publicSlots, 32) || !message.ReadS32(&detail.m_filledPublicSlots, 32) ||
        !message.ReadS32(&detail.m_privateSlots, 32) || !message.ReadS32(&detail.m_filledPrivateSlots, 32) ||
        message.ReadString(detail.m_name) == 0 ||
        message.ReadBytes(&detail.m_info, sizeof(detail.m_info)) != static_cast<int>(sizeof(detail.m_info))) {
        return false;
    }
    uint32_t size;
    if (!message.ReadU32(&size, 32)) {
        return false;
    }
    return size == 0 || (size <= sizeof(detail.m_attributes) &&
                         message.ReadBytes(&detail.m_attributes, static_cast<int>(size)) == static_cast<int>(size));
}

bool snLeaveInfo::Write(netBitBuffer& message) const {
    return AppendGamerId(message, m_gamerId) && message.AppendU64(m_nonce);
}

/** snLeaveInfo::Read @ 0x823DD4A0 | size: 0x68 */
bool snLeaveInfo::Read(netBitBuffer& message) {
    if (!ReadGamerId(message, m_gamerId)) {
        return false;
    }
    uint64_t nonce;
    const bool isRead = message.ReadU64(&nonce);
    m_nonce = nonce;
    return isRead;
}

bool snLeaveReply::Read(netBitBuffer& message) {
    uint32_t isAccepted;
    if (!m_info.Read(message)) {
        return false;
    }
    const bool isRead = message.ReadU32(&isAccepted, 1);
    m_isAccepted = isAccepted != 0;
    return isRead;
}

bool snPresenceChange::Read(netBitBuffer& message) {
    return message.ReadU64(&m_nonce) && message.ReadU32(&m_flags, 32) && message.ReadU64(&m_arbitrationNonce) &&
           message.ReadBytes(&m_info, sizeof(m_info)) == sizeof(m_info);
}

bool snMigration::Read(netBitBuffer& message) {
    return message.ReadU64(&m_nonce) && message.ReadU64(&m_arbitrationNonce) &&
           message.ReadBytes(&m_info, sizeof(m_info)) == sizeof(m_info);
}

// ── messages ────────────────────────────────────────────────────────────────

/** snNetMsgConfigReply::snNetMsgConfigReply @ 0x823EAE20 | size: 0xEC */
snNetMsgConfigReply::snNetMsgConfigReply(const snConfigReply& reply) : snMessage(g_snNetMsgConfigReplyType) {
    if (AppendU64(reply.m_requestId) && AppendU64(reply.m_nonce) && AppendConfig(*this, reply.m_config)) {
        AppendBool(reply.m_isInProgress);
    }
}

/** snNetMsgAddGamer::snNetMsgAddGamer @ 0x823EAD68 | size: 0xB4 */
snNetMsgAddGamer::snNetMsgAddGamer(const snJoinInfo& info) : snMessage(g_snNetMsgAddGamerType) {
    if (AppendJoinInfo(*this, info)) {
        AppendGamerData(*this, info.m_data);
    }
}

/** snNetMsgJoinRequest::snNetMsgJoinRequest @ 0x823F1398 | size: 0xCC */
snNetMsgJoinRequest::snNetMsgJoinRequest(const snJoinRequest& request)
    : snMessage(g_snNetMsgJoinRequestType) {
    if (AppendJoinInfo(*this, request.m_info) && AppendGamerData(*this, request.m_info.m_data)) {
        AppendBool(request.m_includesPrivate);
    }
}

/** snNetMsgJoinReply::snNetMsgJoinReply @ 0x823F1468 | size: 0x9C */
snNetMsgJoinReply::snNetMsgJoinReply(const snJoinReply& reply) : snMessage(g_snNetMsgJoinReplyType) {
    reply.Write(*this);
}

/** snNetMsgLeaveReply::snNetMsgLeaveReply @ 0x823F2080 | size: 0xCC */
snNetMsgLeaveReply::snNetMsgLeaveReply(const snLeaveReply& reply) : snMessage(g_snNetMsgLeaveReplyType) {
    if (reply.m_info.Write(*this)) {
        AppendBool(reply.m_isAccepted);
    }
}

/** snNetMsgMigrateSession::snNetMsgMigrateSession @ 0x823F30B8 | size: 0xD8 */
snNetMsgMigrateSession::snNetMsgMigrateSession(const snMigration& migration)
    : snMessage(g_snNetMsgMigrateSessionType) {
    if (AppendU64(migration.m_nonce) && AppendU64(migration.m_arbitrationNonce)) {
        AppendBytes(&migration.m_info, sizeof(migration.m_info));
    }
}

/** snNetMsgChangePresence::snNetMsgChangePresence @ 0x823EAFC8 | size: 0xF4 */
snNetMsgChangePresence::snNetMsgChangePresence(const snPresenceChange& change)
    : snMessage(g_snNetMsgChangePresenceType) {
    if (AppendU64(change.m_nonce) && AppendUnsigned(change.m_flags, 32) &&
        AppendU64(change.m_arbitrationNonce)) {
        AppendBytes(&change.m_info, sizeof(change.m_info));
    }
}

/** snNetMsgChangePresenceReply::snNetMsgChangePresenceReply @ 0x823EAF10 | size: 0xB8 */
snNetMsgChangePresenceReply::snNetMsgChangePresenceReply(const snPresenceReply& reply)
    : snMessage(g_snNetMsgChangePresenceReplyType) {
    if (AppendU64(reply.m_nonce)) {
        AppendBool(reply.m_hasSucceeded);
    }
}

/** The message of a host that has got a snNetMsgSyslinkRequest. @ 0x823EF8B0 | size: 0xD8 */
snNetMsgSyslinkReply::snNetMsgSyslinkReply(const snSyslinkReply& reply) : snMessage(g_snNetMsgSyslinkReplyType) {
    if (AppendU64(reply.m_nonce) && reply.AppendDetail(*this, reply.m_detail)) {
        AppendGamerData(*this, reply.m_data);
    }
}

} // namespace rage
