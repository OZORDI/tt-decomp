/**
 * pong_net_session_gamers.hpp — the members of the sessions, and messages to all of them
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * There are up to two sessions. The players of the match are in the first one, the
 * gamers who watch them in the second one. A gamer may be in both.
 */
#pragma once

#include "game/network/pong_net_message.hpp"
#include "rage/network/sn_session.hpp"

class Gamer;

namespace pongnet {

/** The class of the game for a member of a session, null for null. Inlined in the original. */
Gamer* ToGamer(rage::snGamer* member);

/**
 * The members of a session, for range-based loops. Inlined in the original, which reads address 0xEAC
 * without a session; here there are no members then.
 */
class SessionGamers {
public:
    class Iterator {
    public:
        explicit Iterator(const rage::snMember* member) : m_pMember(member) {}
        Gamer* operator*() const;
        Iterator& operator++() {
            m_pMember = rage::snSession::MemberMap::Next(m_pMember);
            return *this;
        }
        bool operator!=(const Iterator& other) const { return m_pMember != other.m_pMember; }

    private:
        const rage::snMember* m_pMember;
    };

    explicit SessionGamers(const rage::snSession* session) : m_pSession(session) {}
    Iterator begin() const { return Iterator(m_pSession != nullptr ? m_pSession->GetMembers().First() : nullptr); }
    Iterator end() const { return Iterator(nullptr); }

private:
    const rage::snSession* m_pSession;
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
