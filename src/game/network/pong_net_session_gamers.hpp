/**
 * pong_net_session_gamers.hpp — the members of the sessions, and messages to all of them
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * There are up to two sessions. The players of the match are in the first one, the
 * gamers who watch them in the second one. A gamer may be in both.
 */
#pragma once

#include <cstdint>

#include "game/network/pong_net_message.hpp"

namespace pongnet {

/** Turns a member of a session (rage::snGamer) into a Gamer. Inlined in the original. */
void* ToGamer(void* member);

/** Node of the red-black tree of a session's members. */
struct SessionGamerNode {
    /** Null if the session has no members. Inlined in the original. */
    static SessionGamerNode* First(void* session);
    SessionGamerNode* Next();             // @ 0x8236C838
    void* GetGamer() const;               // inlined in the original

    uint32_t m_pGamer;                    // +0x00
    uint32_t m_unk04;                     // +0x04
    uint32_t m_pLeft;                     // +0x08
    uint32_t m_pRight;                    // +0x0C
    uint32_t m_parentAndColor;            // +0x10  the color is in bit 0
};

/** Sends to all members of the first session. */
void SendToMatchMembers(PongNetMessage& message);
/** Sends to all members of the second session. */
void SendToSpectatorMembers(PongNetMessage& message);
/** Sends to the members of the second session that are not in the first one, too. */
void SendToOtherSessionMembers(PongNetMessage& message);
/** Sends to all members of both sessions, to everybody once. */
inline void SendToAllMembers(PongNetMessage& message) {
    SendToMatchMembers(message);
    SendToOtherSessionMembers(message);
}

} // namespace pongnet
