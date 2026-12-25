/**
 * pong_net_session_gamers.hpp — the members of the sessions, and messages to all of them
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * There are up to two sessions. The players of the match are in the first one, the
 * gamers who watch them in the second one. A gamer may be in both.
 */
#pragma once

#include "game/network/pong_gamer.hpp"
#include "game/network/pong_net_connections.hpp"
#include "game/network/pong_net_game_access.hpp"
#include "rage/network/sn_session.hpp"

class Gamer;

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
        const rage::snGamer& GetMember() const { return *m_pMember->m_pGamer; }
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

/**
 * SendToMatchMembers<ForfeitMatchMessage> @ 0x823A8428 | size: 0x138
 *
 * Sends to all members of the first session. The original has a copy for every message class:
 *   0x823A79A8  JoinSpectatorSessionMessage     0x823A8938  GamerUpdateMessage
 *   0x823A7AE0  StartLobbyCountdownMessage      0x823A8BC0  LevelConfigMessage
 *   0x823A7CC8  CancelLobbyCountdownMessage     0x823A8F98  GamerReadyMessage
 *   0x823A86B0  LeaveSpectatorSessionMessage    0x823A9220  MatchScoreMessage
 */
template <class Message>
void SendToMatchMembers(Message& message);
/**
 * SendToSpectatorMembers<SpectatorQuitMessage> @ 0x823A7EB0 | size: 0x13C
 *
 * Sends to all members of the second session.
 */
template <class Message>
void SendToSpectatorMembers(Message& message);
/**
 * SendToOtherSessionMembers<LeaveSpectatorSessionMessage> @ 0x823A87E8 | size: 0x150
 *
 * Sends to the members of the second session that are not in the first one, too. The other copies:
 *   0x823A7FF0  TournamentCompleteMessage       0x823A8CF8  LevelConfigMessage
 *   0x823A8560  ForfeitMatchMessage             0x823A90D0  GamerReadyMessage
 *   0x823A8A70  GamerUpdateMessage              0x823A9358  MatchScoreMessage
 */
template <class Message>
void SendToOtherSessionMembers(Message& message);

/** Sends to all members of a session. Inlined in the original. */
template <class Message>
void SendToMembers(const rage::snSession* session, Message& message) {
    for (Gamer* const gamer : SessionGamers(session)) {
        SendReliableMessage(FindGamerConnection(gamer), message);
    }
}

template <class Message>
void SendToMatchMembers(Message& message) {
    SendToMembers(GetSession(0), message);
}

template <class Message>
void SendToSpectatorMembers(Message& message) {
    SendToMembers(GetSession(1), message);
}

template <class Message>
void SendToOtherSessionMembers(Message& message) {
    const rage::snSession* const match = GetSession(0);
    for (Gamer* const gamer : SessionGamers(GetSession(1))) {
        if (!match->HasMember(gamer->GetId())) {
            SendReliableMessage(FindGamerConnection(gamer), message);
        }
    }
}

/** Sends to all members of both sessions, to everybody once. */
template <class Message>
void SendToAllMembers(Message& message) {
    SendToMatchMembers(message);
    SendToOtherSessionMembers(message);
}
