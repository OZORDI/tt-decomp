/**
 * sn_notify.hpp — what a session tells the game
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The class names are those of the original, the names of the codes are ours.
 */
#pragma once

#include "rage/network/rl_gamer_id.hpp"
#include "rage/network/sn_gamer_data.hpp"

namespace rage {

class snGamer;

enum snNotifyCode {
    kSnCreated                  = 0x00,
    kSnCreateFailed             = 0x01,
    kSnChangingPresence         = 0x02,
    kSnPresenceChanged          = 0x03,
    kSnChangePresenceFailed     = 0x04,
    kSnJoinRequested            = 0x05,   // with snNotifyJoinRequest
    kSnJoined                   = 0x06,   // with snNotifyJoin
    kSnJoinFailed               = 0x07,   // with snNotifyJoin
    kSnLeft                     = 0x08,   // with snNotifyLeave
    kSnLeaveFailed              = 0x09,   // with snNotifyLeave
    kSnGamerAdded               = 0x0A,   // with snNotifyGamerAdded
    kSnGamerRemoved             = 0x0B,   // with snNotifyGamerRemoved
    kSnArbitrationRegistered    = 0x0C,   // with rlArbitrationResults
    kSnArbitrationFailed        = 0x0D,
    kSnStarted                  = 0x0E,
    kSnStartFailed              = 0x0F,
    kSnEnded                    = 0x10,
    kSnEndFailed                = 0x11,
    kSnDestroyed                = 0x12,
    kSnDestroyFailed            = 0x13,
    kSnPeerDropped              = 0x14,   // with snNotifyPeerDropped
    kSnMigrating                = 0x15,
    kSnMigrated                 = 0x16,
    kSnMigrateFailed            = 0x17,
};

/** vtable @ 0x82072A1C, destructor of all of these @ 0x823DD8E0 */
struct snNotifyBase {
    virtual ~snNotifyBase() = default;
};

/** The game decides whether the gamer of a guest can join. vtable @ 0x820743B0, destructor @ 0x823EFD88 */
struct snNotifyJoinRequest final : snNotifyBase {
    snGamer* m_pGamer = nullptr;                      // +0x04
    int32_t m_slotType = rlSession::kInvalidSlot;     // +0x08
    bool m_includesPrivate = false;                   // +0x0C  from the request
    snGamerData m_requestData;                        // +0x10
    snGamerData m_replyData;                          // +0x78  set by the game
    bool m_isAccepted = false;                        // +0xE0  set by the game
};

/** vtable @ 0x820743BC, destructor @ 0x823EFE58 */
struct snNotifyJoin final : snNotifyBase {
    /** `data` can be null. @ 0x823EFDF0 */
    void Set(snGamer* gamer, const datBitBuffer* data) {
        m_pGamer = gamer;
        m_data.Set(data);
    }

    snGamer* m_pGamer = nullptr;                      // +0x04
    snGamerData m_data;                               // +0x08  what the host has sent with its reply
};

/** vtable @ 0x820743C8 */
struct snNotifyGamerAdded final : snNotifyBase {
    explicit snNotifyGamerAdded(snGamer* gamer) : m_pGamer(gamer) {}
    snGamer* m_pGamer;                                // +0x04
};
/** vtable @ 0x82074468 */
struct snNotifyLeave final : snNotifyBase {
    explicit snNotifyLeave(snGamer* gamer) : m_pGamer(gamer) {}
    snGamer* m_pGamer;                                // +0x04
};
/** vtable @ 0x82074474 */
struct snNotifyGamerRemoved final : snNotifyBase {
    explicit snNotifyGamerRemoved(snGamer* gamer) : m_pGamer(gamer) {}
    snGamer* m_pGamer;                                // +0x04
};

/** vtable @ 0x820736A4 */
struct snNotifyPeerDropped final : snNotifyBase {
    snNotifyPeerDropped(int32_t connection, const rlPeerDescriptor& address)
        : m_connection(connection), m_address(address) {}

    int32_t m_connection;       // +0x04
    rlPeerDescriptor m_address;    // +0x08
};

} // namespace rage
