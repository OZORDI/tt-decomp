/**
 * sn_events.hpp — events for the state machine of a session and for that of the session search
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The names of the events are those in the original. An event type is a record like that of a
 * message, but in a registry of its own; the numbers follow from the alphabetical order of the
 * names. The addresses are listed in sn_events.cpp.
 */
#pragma once

#include <cstdint>

#include "rage/network/hsm.hpp"
#include "rage/network/net_message_type.hpp"
#include "rage/network/rl_gamer.hpp"
#include "rage/network/rl_session.hpp"
#include "rage/network/sn_messages.hpp"

namespace rage {

class snGamer;

/** The events are numbered apart from the messages, by a copy of the function of their own. */
class snEventTypeRegistry : public netMessageTypeRegistry {
public:
    static void AssignIds();   // @ 0x823EF9A0
};

/** The types of all events. @ 0x823EFAE0 */
snEventTypeRegistry& GetEventTypes();

/** rage::snEvent, vtable @ 0x82072878, size 0xC. Constructor @ 0x823DDA08 */
class snEvent : public hsmEvent {};

/** Number and name of an event. */
template <class Event, class Base = snEvent> class snEventType : public Base {
public:
    using Base::Base;
    int GetType() const override { return s_type.m_id; }            // [1]
    const char* GetName() const override { return s_type.m_name; }   // [2]

    static netMessageType s_type;
};

template <class Event, class Base>
netMessageType snEventType<Event, Base>::s_type{Event::kName, GetEventTypes()};

/** True if an event is of the type `Event`. Inlined in the original. */
template <class Event> bool Is(const hsmEvent& event) { return event.GetType() == Event::s_type.m_id; }

/**
 * The event that has led to the current state. The original uses dynamic_cast, but only events of
 * the right type lead to the states that call this.
 */
template <class Event> const Event& GetEvent(hsmStateBase& state) {
    return static_cast<const Event&>(*state.GetContext()->GetEvent());
}

// Creating a session
struct EvtCreateFailed final : snEventType<EvtCreateFailed> {
    static constexpr const char* kName = "EvtCreateFailed";
};
struct EvtGuestCreateSucceeded final : snEventType<EvtGuestCreateSucceeded> {
    static constexpr const char* kName = "EvtGuestCreateSucceeded";
};
struct EvtRequestConfigFailed final : snEventType<EvtRequestConfigFailed> {
    static constexpr const char* kName = "EvtRequestConfigFailed";
};
struct EvtApplyConfigFailed final : snEventType<EvtApplyConfigFailed> {
    static constexpr const char* kName = "EvtApplyConfigFailed";
};
struct EvtStartInProgressSession final : snEventType<EvtStartInProgressSession> {
    static constexpr const char* kName = "EvtStartInProgressSession";
};
struct EvtStartSessionFailed final : snEventType<EvtStartSessionFailed> {
    static constexpr const char* kName = "EvtStartSessionFailed";
};

// Joining a session
struct EvtJoinSucceeded final : snEventType<EvtJoinSucceeded> {
    static constexpr const char* kName = "EvtJoinSucceeded";
};
struct EvtJoinFailed final : snEventType<EvtJoinFailed> {
    static constexpr const char* kName = "EvtJoinFailed";
};
struct EvtLocalJoinSucceeded final : snEventType<EvtLocalJoinSucceeded> {
    static constexpr const char* kName = "EvtLocalJoinSucceeded";
};
struct EvtLocalJoinFailed final : snEventType<EvtLocalJoinFailed> {
    static constexpr const char* kName = "EvtLocalJoinFailed";
};
struct EvtRemoteJoinSucceeded final : snEventType<EvtRemoteJoinSucceeded> {
    static constexpr const char* kName = "EvtRemoteJoinSucceeded";
};
struct EvtRemoteJoinFailed final : snEventType<EvtRemoteJoinFailed> {
    static constexpr const char* kName = "EvtRemoteJoinFailed";
};
struct EvtRequestJoinSucceeded final : snEventType<EvtRequestJoinSucceeded> {
    static constexpr const char* kName = "EvtRequestJoinSucceeded";
};
struct EvtRequestJoinFailed final : snEventType<EvtRequestJoinFailed> {
    static constexpr const char* kName = "EvtRequestJoinFailed";
};
struct EvtAcceptJoinRequestSucceeded final : snEventType<EvtAcceptJoinRequestSucceeded> {
    static constexpr const char* kName = "EvtAcceptJoinRequestSucceeded";
};
struct EvtAcceptJoinRequestFailed final : snEventType<EvtAcceptJoinRequestFailed> {
    static constexpr const char* kName = "EvtAcceptJoinRequestFailed";
};
struct EvtSessionJoinSucceeded final : snEventType<EvtSessionJoinSucceeded> {
    static constexpr const char* kName = "EvtSessionJoinSucceeded";
};
struct EvtSessionJoinFailed final : snEventType<EvtSessionJoinFailed> {
    static constexpr const char* kName = "EvtSessionJoinFailed";
};

// Leaving a session
struct EvtLeaveSucceeded final : snEventType<EvtLeaveSucceeded> {
    static constexpr const char* kName = "EvtLeaveSucceeded";
};
struct EvtLeaveFailed final : snEventType<EvtLeaveFailed> {
    static constexpr const char* kName = "EvtLeaveFailed";
};
struct EvtLocalLeaveSucceeded final : snEventType<EvtLocalLeaveSucceeded> {
    static constexpr const char* kName = "EvtLocalLeaveSucceeded";
};
struct EvtLocalLeaveFailed final : snEventType<EvtLocalLeaveFailed> {
    static constexpr const char* kName = "EvtLocalLeaveFailed";
};
struct EvtRemoteLeaveSucceeded final : snEventType<EvtRemoteLeaveSucceeded> {
    static constexpr const char* kName = "EvtRemoteLeaveSucceeded";
};
struct EvtRemoteLeaveFailed final : snEventType<EvtRemoteLeaveFailed> {
    static constexpr const char* kName = "EvtRemoteLeaveFailed";
};
struct EvtRequestLeaveSucceeded final : snEventType<EvtRequestLeaveSucceeded> {
    static constexpr const char* kName = "EvtRequestLeaveSucceeded";
};
struct EvtRequestLeaveFailed final : snEventType<EvtRequestLeaveFailed> {
    static constexpr const char* kName = "EvtRequestLeaveFailed";
};
struct EvtAcceptLeaveRequestSucceeded final : snEventType<EvtAcceptLeaveRequestSucceeded> {
    static constexpr const char* kName = "EvtAcceptLeaveRequestSucceeded";
};
struct EvtAcceptLeaveRequestFailed final : snEventType<EvtAcceptLeaveRequestFailed> {
    static constexpr const char* kName = "EvtAcceptLeaveRequestFailed";
};
struct EvtSessionLeaveSucceeded final : snEventType<EvtSessionLeaveSucceeded> {
    static constexpr const char* kName = "EvtSessionLeaveSucceeded";
};
struct EvtSessionLeaveFailed final : snEventType<EvtSessionLeaveFailed> {
    static constexpr const char* kName = "EvtSessionLeaveFailed";
};

// Start, end and destruction
struct EvtStart final : snEventType<EvtStart> {
    static constexpr const char* kName = "EvtStart";
};
struct EvtStartSucceeded final : snEventType<EvtStartSucceeded> {
    static constexpr const char* kName = "EvtStartSucceeded";
};
struct EvtStartFailed final : snEventType<EvtStartFailed> {
    static constexpr const char* kName = "EvtStartFailed";
};
struct EvtEnd final : snEventType<EvtEnd> {
    static constexpr const char* kName = "EvtEnd";
};
struct EvtEndSucceeded final : snEventType<EvtEndSucceeded> {
    static constexpr const char* kName = "EvtEndSucceeded";
};
struct EvtEndFailed final : snEventType<EvtEndFailed> {
    static constexpr const char* kName = "EvtEndFailed";
};
struct EvtDestroy final : snEventType<EvtDestroy> {
    static constexpr const char* kName = "EvtDestroy";
};
struct EvtDestroySucceeded final : snEventType<EvtDestroySucceeded> {
    static constexpr const char* kName = "EvtDestroySucceeded";
};
struct EvtDestroyFailed final : snEventType<EvtDestroyFailed> {
    static constexpr const char* kName = "EvtDestroyFailed";
};

// Changes of the flags of a session
struct EvtHostChangePresenceSucceeded final : snEventType<EvtHostChangePresenceSucceeded> {
    static constexpr const char* kName = "EvtHostChangePresenceSucceeded";
};
struct EvtChangePresenceSucceeded final : snEventType<EvtChangePresenceSucceeded> {
    static constexpr const char* kName = "EvtChangePresenceSucceeded";
};
struct EvtChangePresenceFailed final : snEventType<EvtChangePresenceFailed> {
    static constexpr const char* kName = "EvtChangePresenceFailed";
};

// Migration to another host
struct EvtMigrateSucceeded final : snEventType<EvtMigrateSucceeded> {
    static constexpr const char* kName = "EvtMigrateSucceeded";
};
struct EvtMigrateFailed final : snEventType<EvtMigrateFailed> {
    static constexpr const char* kName = "EvtMigrateFailed";
};
struct EvtAcquireHostSucceeded final : snEventType<EvtAcquireHostSucceeded> {
    static constexpr const char* kName = "EvtAcquireHostSucceeded";
};
struct EvtAcquireHostFailed final : snEventType<EvtAcquireHostFailed> {
    static constexpr const char* kName = "EvtAcquireHostFailed";
};
struct EvtMigrateAsGuestSucceeded final : snEventType<EvtMigrateAsGuestSucceeded> {
    static constexpr const char* kName = "EvtMigrateAsGuestSucceeded";
};
struct EvtMigrateAsGuestFailed final : snEventType<EvtMigrateAsGuestFailed> {
    static constexpr const char* kName = "EvtMigrateAsGuestFailed";
};
struct EvtSessionMigrateSucceeded final : snEventType<EvtSessionMigrateSucceeded> {
    static constexpr const char* kName = "EvtSessionMigrateSucceeded";
};
struct EvtSessionMigrateFailed final : snEventType<EvtSessionMigrateFailed> {
    static constexpr const char* kName = "EvtSessionMigrateFailed";
};

// Registration for arbitration
struct EvtArbRegisterSucceeded final : snEventType<EvtArbRegisterSucceeded> {
    static constexpr const char* kName = "EvtArbRegisterSucceeded";
};
struct EvtArbRegisterFailed final : snEventType<EvtArbRegisterFailed> {
    static constexpr const char* kName = "EvtArbRegisterFailed";
};

// Search for sessions
struct EvtFindSessionCancel final : snEventType<EvtFindSessionCancel> {
    static constexpr const char* kName = "EvtFindSessionCancel";
};

struct EvtFindSessionSyslink final : snEventType<EvtFindSessionSyslink, hsmEvent> {
    static constexpr const char* kName = "EvtFindSessionSyslink";
    EvtFindSessionSyslink(int32_t interval, int32_t attempts, const datBitBuffer* data)
        : m_interval(interval), m_attempts(attempts) { m_data.Set(data); }

    int32_t m_interval;     // +0x0C  between two requests, in milliseconds
    int32_t m_attempts;     // +0x10
    snGamerData m_data;     // +0x14  from the game, for the hosts
};
struct EvtFindSessionOnline final : snEventType<EvtFindSessionOnline, hsmEvent> {
    static constexpr const char* kName = "EvtFindSessionOnline";
    EvtFindSessionOnline(const rlGamer* gamer, int32_t userCount, int32_t maxResults, const rlSchema& schema,
                         uint32_t procedure)
        : m_pGamer(gamer), m_userCount(userCount), m_maxResults(maxResults), m_schema(schema),
          m_procedure(procedure) {}

    const rlGamer* m_pGamer;    // +0x0C
    int32_t m_userCount;        // +0x10
    int32_t m_maxResults;       // +0x14
    rlSchema m_schema;          // +0x18
    uint32_t m_procedure;       // +0x118
};

// Events with data

struct EvtHostCreate final : snEventType<EvtHostCreate, hsmEvent> {
    static constexpr const char* kName = "EvtHostCreate";
    EvtHostCreate(snGamer* gamer, int32_t type, int32_t publicSlots, int32_t privateSlots,
                  const rlSchema& attributes, uint32_t flags)
        : m_pGamer(gamer), m_type(type), m_publicSlots(publicSlots), m_privateSlots(privateSlots),
          m_attributes(attributes), m_flags(flags) {}

    snGamer* m_pGamer;    // +0x0C
    int32_t  m_type;            // +0x10  rlSession::Type
    int32_t  m_publicSlots;     // +0x14
    int32_t  m_privateSlots;    // +0x18
    rlSchema m_attributes;      // +0x1C
    uint32_t m_flags;           // +0x11C  rlSession::Flags
};

struct EvtGuestCreate final : snEventType<EvtGuestCreate, hsmEvent> {
    static constexpr const char* kName = "EvtGuestCreate";
    EvtGuestCreate(snGamer* gamer, int32_t type, const rlSessionInfo& info, uint32_t flags, bool isRanked)
        : m_pGamer(gamer), m_type(type), m_info(info), m_flags(flags), m_isRanked(isRanked) {}

    snGamer* m_pGamer;    // +0x0C
    int32_t       m_type;       // +0x10
    rlSessionInfo m_info;       // +0x14
    uint32_t      m_flags;      // +0x74
    uint8_t       m_isRanked : 1;   // +0x78  bit 7
};

struct EvtOfflineCreate final : snEventType<EvtOfflineCreate> {
    static constexpr const char* kName = "EvtOfflineCreate";

    snGamer* m_pGamer;    // +0x0C
    rlSchema m_attributes;      // +0x10
    uint32_t m_flags;           // +0x110
};

/** What a guest gets from the host before it uses the session. */
struct EvtReceivedConfig final : snEventType<EvtReceivedConfig> {
    static constexpr const char* kName = "EvtReceivedConfig";

    snConfigReply m_reply;          // +0x10
};

struct EvtCreateSucceeded final : snEventType<EvtCreateSucceeded> {
    static constexpr const char* kName = "EvtCreateSucceeded";
    EvtCreateSucceeded(snGamer* gamer, uint64_t nonce) : m_pGamer(gamer), m_nonce(nonce) {}

    snGamer* m_pGamer;    // +0x0C
    uint64_t m_nonce;           // +0x10
};

struct EvtJoin final : snEventType<EvtJoin, hsmEvent> {
    static constexpr const char* kName = "EvtJoin";
    EvtJoin(snGamer* gamer, int32_t slotType, bool includesPrivate, const datBitBuffer* data)
        : m_pGamer(gamer), m_slotType(slotType), m_includesPrivate(includesPrivate) {
        m_data.Set(data);
    }

    snGamer*    m_pGamer;       // +0x0C
    int32_t     m_slotType;     // +0x10  rlSession::SlotType
    snGamerData m_data;         // +0x14
    uint8_t     m_includesPrivate : 1;  // +0x7C  bit 7
};

/** A gamer of another console joins. The host sends this to the guests. */
struct EvtRemoteJoin final : snEventType<EvtRemoteJoin, hsmEvent> {
    static constexpr const char* kName = "EvtRemoteJoin";
    snJoinInfo m_info;          // +0x10
};

/** A guest asks the host for a gamer to join. */
struct EvtJoinRequest final : snEventType<EvtJoinRequest, hsmEvent> {
    static constexpr const char* kName = "EvtJoinRequest";
    snJoinRequest m_request;    // +0x10
};

/** Base class of the next two, not sent itself. */
struct EvtJoinReply : snEventType<EvtJoinReply, hsmEvent> {
    static constexpr const char* kName = "EvtJoinReply";
    EvtJoinReply() {}   // @ 0x823E04A0  not "= default", which would clear a temporary object first
    explicit EvtJoinReply(const snJoinReply& reply) : m_reply(reply) {}

    snJoinReply m_reply;        // +0x10
};
struct EvtJoinAccepted final : snEventType<EvtJoinAccepted, EvtJoinReply> {
    static constexpr const char* kName = "EvtJoinAccepted";
    using snEventType::snEventType;
};
struct EvtJoinDenied final : snEventType<EvtJoinDenied, EvtJoinReply> {
    static constexpr const char* kName = "EvtJoinDenied";
    using snEventType::snEventType;
};

struct EvtLeave final : snEventType<EvtLeave, hsmEvent> {
    static constexpr const char* kName = "EvtLeave";
    explicit EvtLeave(snGamer* gamer) : m_pGamer(gamer) {}
    snGamer* m_pGamer;          // +0x0C
};
/** A gamer of another console has left. */
struct EvtRemoteLeave final : snEventType<EvtRemoteLeave, hsmEvent> {
    static constexpr const char* kName = "EvtRemoteLeave";
    snLeaveInfo m_info;         // +0x10
};
struct EvtLeaveRequest final : snEventType<EvtLeaveRequest, hsmEvent> {
    static constexpr const char* kName = "EvtLeaveRequest";
    EvtLeaveRequest() = default;   // @ 0x823E7068
    explicit EvtLeaveRequest(const snLeaveInfo& info) : m_info(info) {}
    snLeaveInfo m_info;         // +0x10
};

/** The host lets a gamer leave, or not. */
struct EvtLeaveAccepted final : snEventType<EvtLeaveAccepted> {
    static constexpr const char* kName = "EvtLeaveAccepted";
};
struct EvtLeaveDenied final : snEventType<EvtLeaveDenied> {
    static constexpr const char* kName = "EvtLeaveDenied";
};

/** Constructor @ 0x823DD770 */
struct EvtChangePresence final : snEventType<EvtChangePresence, hsmEvent> {
    static constexpr const char* kName = "EvtChangePresence";
    uint32_t m_flags = 0;       // +0x0C
    rlSessionInfo m_info;       // +0x10  only for a guest
    uint64_t m_nonce = 0;       // +0x70  that for arbitration
};

struct EvtMigrateSession final : snEventType<EvtMigrateSession, hsmEvent> {
    static constexpr const char* kName = "EvtMigrateSession";
    explicit EvtMigrateSession(const rlPeerDescriptor& newHost) : m_newHost(newHost) {}
    rlPeerDescriptor m_newHost;    // +0x0C
};

/** The new host has its session. */
struct EvtDoGuestMigrate final : snEventType<EvtDoGuestMigrate, hsmEvent> {
    static constexpr const char* kName = "EvtDoGuestMigrate";
    snMigration m_migration;    // +0x10
};

struct EvtArbGuestRegister final : snEventType<EvtArbGuestRegister, hsmEvent> {
    static constexpr const char* kName = "EvtArbGuestRegister";
    explicit EvtArbGuestRegister(uint64_t nonce) : m_nonce(nonce) {}
    uint64_t m_nonce;           // +0x10
};

/** A connection to another console does not exist any more. Size 0x34 */
struct EvtKillConnection : hsmEvent {
    EvtKillConnection(int32_t connection, const rlPeerDescriptor& address)
        : m_connection(connection), m_address(address) {}   // @ 0x823DD818
    int32_t m_connection;       // +0x0C
    rlPeerDescriptor m_address;    // +0x10
};
struct EvtDroppedConnection final : snEventType<EvtDroppedConnection, EvtKillConnection> {
    static constexpr const char* kName = "EvtDroppedConnection";
    using snEventType::snEventType;
};
struct EvtClosedConnection final : snEventType<EvtClosedConnection, EvtKillConnection> {
    static constexpr const char* kName = "EvtClosedConnection";
    using snEventType::snEventType;
};

} // namespace rage
