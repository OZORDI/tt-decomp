/**
 * pong_net_session_gamers.cpp — the members of the sessions, and messages to all of them
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_net_session_gamers.hpp"

#include "game/network/pong_live_manager.hpp"
#include "game/network/pong_net_connections.hpp"
#include "game/network/pong_net_game_access.hpp"

namespace pongnet {

Gamer* ToGamer(rage::snGamer* member) {
    return dynamic_cast<Gamer*>(member);
}

Gamer* SessionGamers::Iterator::operator*() const {
    return ToGamer(m_pMember->m_pGamer);
}

// ── Messages ────────────────────────────────────────────────────────────────

namespace {

void SendToMembers(const rage::snSession* session, PongNetMessage& message) {
    for (Gamer* const gamer : SessionGamers(session)) {
        SendReliableMessage(FindGamerConnection(gamer), message);
    }
}

} // namespace

/*
 * The original has a copy of these functions for every message class:
 *   0x823A79A8  JoinSpectatorSessionMessage     0x823A8938  GamerUpdateMessage
 *   0x823A7AE0  StartLobbyCountdownMessage      0x823A8BC0  LevelConfigMessage
 *   0x823A7CC8  CancelLobbyCountdownMessage     0x823A8F98  GamerReadyMessage
 *   0x823A8428  ForfeitMatchMessage             0x823A9220  MatchScoreMessage
 *   0x823A86B0  LeaveSpectatorSessionMessage
 */
void SendToMatchMembers(PongNetMessage& message) {
    SendToMembers(GetSession(0), message);
}

/** SendToSpectatorMembers @ 0x823A7EB0 | size: 0x13C — for SpectatorQuitMessage */
void SendToSpectatorMembers(PongNetMessage& message) {
    SendToMembers(GetSession(1), message);
}

/**
 * SendToOtherSessionMembers @ 0x823A87E8 | size: 0x150 — for LeaveSpectatorSessionMessage
 *
 * The other copies:
 *   0x823A7FF0  TournamentCompleteMessage       0x823A8CF8  LevelConfigMessage
 *   0x823A8560  ForfeitMatchMessage             0x823A90D0  GamerReadyMessage
 *   0x823A8A70  GamerUpdateMessage              0x823A9358  MatchScoreMessage
 */
void SendToOtherSessionMembers(PongNetMessage& message) {
    const rage::snSession* const match = GetSession(0);
    for (Gamer* const gamer : SessionGamers(GetSession(1))) {
        if (!match->HasMember(gamer->GetId())) {
            SendReliableMessage(FindGamerConnection(gamer), message);
        }
    }
}

} // namespace pongnet
