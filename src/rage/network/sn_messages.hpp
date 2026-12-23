/**
 * sn_messages.hpp — messages that the sessions of different consoles send to each other
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "game/network/net_io_bit_buffer.hpp"
#include "rage/network/net_message_type.hpp"
#include "rage/network/rl_session.hpp"
#include "rage/network/rl_session_finder.hpp"
#include "rage/network/sn_gamer_data.hpp"

namespace rage {

extern netMessageType g_snNetMsgConfigRequestType;         // @ 0x825D1B4C
extern netMessageType g_snNetMsgConfigReplyType;           // @ 0x825D1B58
extern netMessageType g_snNetMsgAddGamerType;              // @ 0x825D1B64
extern netMessageType g_snNetMsgJoinRequestType;           // @ 0x825D1B70
extern netMessageType g_snNetMsgJoinReplyType;             // @ 0x825D1B7C
extern netMessageType g_snNetMsgRemoveGamerType;           // @ 0x825D1B88
extern netMessageType g_snNetMsgLeaveRequestType;          // @ 0x825D1B94
extern netMessageType g_snNetMsgLeaveReplyType;            // @ 0x825D1BA0
extern netMessageType g_snNetMsgStartSessionType;          // @ 0x825D1BAC
extern netMessageType g_snNetMsgEndSessionType;            // @ 0x825D1BB8
extern netMessageType g_snNetMsgChangePresenceType;        // @ 0x825D1BC4
extern netMessageType g_snNetMsgChangePresenceReplyType;   // @ 0x825D1BD0
extern netMessageType g_snNetMsgMigrateSessionType;        // @ 0x825D1BDC
extern netMessageType g_snNetMsgMigrateAckType;            // @ 0x825D1BE8
extern netMessageType g_snNetMsgSyslinkRequestType;        // @ 0x825D1BF4
extern netMessageType g_snNetMsgSyslinkReplyType;          // @ 0x825D1C00
extern netMessageType g_snNetMsgArbRegisterRequestType;    // @ 0x825D1C0C
extern netMessageType g_snNetMsgArbRegisterReplyType;      // @ 0x825D1C18

/** A buffer with the header of a message. The name is ours. */
class snMessage : public netBitBuffer {
public:
    explicit snMessage(const netMessageType& type) {
        InitForMessage();
        SetHeaderValue14(static_cast<uint16_t>(type.m_id));
    }
    /** For the many messages that say something about a session. */
    snMessage(const netMessageType& type, uint64_t nonce) : snMessage(type) { AppendU64(nonce); }
    snMessage(const snMessage&) = delete;
    snMessage& operator=(const snMessage&) = delete;
    ~snMessage() { Clear(); }
};

inline bool IsMessage(uint32_t id, const netMessageType& type) { return id == static_cast<uint32_t>(type.m_id); }
inline bool IsMessage(netBitBuffer& message, const netMessageType& type) {
    return IsMessage(message.GetHeaderValue14(), type);
}

/** What the host tells a guest about the session, size 0x130 */
struct snConfigReply {
    bool Read(netBitBuffer& message);   // inlined in the original

    uint64_t m_requestId = 0;           // +0x000  from the request
    uint64_t m_nonce = 0;               // +0x008  that of the session
    rlSession::Config m_config;         // +0x010
    bool m_isInProgress = false;        // +0x128
};

/** A guest asks the host to let a gamer join, size 0xB8 */
struct snJoinRequest {
    bool Read(netBitBuffer& message);   // inlined in the original

    snJoinInfo m_info;                  // +0x00
    bool m_unkB0 = false;               // +0xB0
};

/** A gamer that leaves, size 0x20 */
struct snLeaveInfo {
    bool Write(netBitBuffer& message) const;   // inlined in the original
    bool Read(netBitBuffer& message);          // @ 0x823DD4A0

    netGamerId m_gamerId;               // +0x00
    uint64_t m_nonce = 0;               // +0x18  that of the session
};

struct snLeaveReply {
    bool Read(netBitBuffer& message);   // inlined in the original

    snLeaveInfo m_info;                 // +0x00
    bool m_isAccepted = false;          // +0x20
};

/** The host has changed the flags of the session, size 0x78 */
struct snPresenceChange {
    bool Read(netBitBuffer& message);   // inlined in the original

    uint64_t m_nonce;                   // +0x00  that of the session
    uint32_t m_flags;                   // +0x08
    uint64_t m_arbitrationNonce;        // +0x10
    rlSessionInfo m_info;               // +0x18
};

/** What a guest answers to that */
struct snPresenceReply {
    uint64_t m_nonce;                   // +0x00
    bool m_hasSucceeded;                // +0x08
};

/** What a guest needs to follow the session to its new host, size 0x70 */
struct snMigration {
    bool Read(netBitBuffer& message);   // inlined in the original

    uint64_t m_nonce;                   // +0x00  that of the session
    uint64_t m_arbitrationNonce = 0;    // +0x08
    rlSessionInfo m_info;               // +0x10
};

/** Who is there? Sent to all consoles in the local network. Size 0x70 */
struct snSyslinkRequest {
    void Read(netBitBuffer& message);   // inlined in the original

    uint64_t m_nonce;                   // +0x00  of this search
    snGamerData m_data;                 // +0x08  from the game
};

/** The answer of a host, size 0x1F0 */
struct snSyslinkReply {
    void Read(netBitBuffer& message);   // inlined in the original
    bool AppendDetail(netBitBuffer& message, const rlSessionDetail& detail) const;   // @ 0x823EDE60
    bool ReadDetail(netBitBuffer& message, rlSessionDetail& detail) const;           // @ 0x823EDF98

    uint64_t m_nonce;                   // +0x000  from the request
    rlSessionDetail m_detail;           // +0x008
    snGamerData m_data;                 // +0x188  from the game
};

struct snNetMsgConfigReply : snMessage {
    explicit snNetMsgConfigReply(const snConfigReply& reply);              // @ 0x823EAE20
};
struct snNetMsgSyslinkReply : snMessage {
    explicit snNetMsgSyslinkReply(const snSyslinkReply& reply);            // @ 0x823EF8B0
};
struct snNetMsgAddGamer : snMessage {
    explicit snNetMsgAddGamer(const snJoinInfo& info);                     // @ 0x823EAD68
};
struct snNetMsgJoinRequest : snMessage {
    explicit snNetMsgJoinRequest(const snJoinRequest& request);            // @ 0x823F1398
};
struct snNetMsgJoinReply : snMessage {
    explicit snNetMsgJoinReply(const snJoinReply& reply);                  // @ 0x823F1468
};
struct snNetMsgLeaveReply : snMessage {
    explicit snNetMsgLeaveReply(const snLeaveReply& reply);                // @ 0x823F2080
};
struct snNetMsgMigrateSession : snMessage {
    explicit snNetMsgMigrateSession(const snMigration& migration);         // @ 0x823F30B8
};
struct snNetMsgChangePresence : snMessage {
    explicit snNetMsgChangePresence(const snPresenceChange& change);       // @ 0x823EAFC8
};
struct snNetMsgChangePresenceReply : snMessage {
    explicit snNetMsgChangePresenceReply(const snPresenceReply& reply);    // @ 0x823EAF10
};

} // namespace rage
