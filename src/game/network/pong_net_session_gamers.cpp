/**
 * pong_net_session_gamers.cpp — the members of the sessions, and messages to all of them
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_net_session_gamers.hpp"

#include "game/network/pong_net_connections.hpp"
#include "game/network/pong_net_game_access.hpp"

extern "C" {
extern uint8_t lbl_825DEEB0[];        // type descriptor of rage::snGamer
extern uint8_t lbl_825DEECC[];        // type descriptor of Gamer
}

// @ 0x82430978 — __RTDynamicCast, see net_io_dynamic_cast.cpp
void* rlEvent_Init(void* object, int sourceOffset, void* sourceType, void* targetType,
                   int isReference);

namespace pongnet {

namespace {

SessionGamerNode* ToNode(uint32_t address) {
    return static_cast<SessionGamerNode*>(FromGuest(address));
}

SessionGamerNode* Leftmost(SessionGamerNode* node) {
    while (node != nullptr && node->m_pLeft != 0) {
        node = ToNode(node->m_pLeft);
    }
    return node;
}

SessionGamerNode* Parent(const SessionGamerNode* node) {
    return ToNode(node->m_parentAndColor & ~1u);
}

} // namespace

void* ToGamer(void* member) {
    return rlEvent_Init(member, 0, lbl_825DEEB0, lbl_825DEECC, 0);
}

SessionGamerNode* SessionGamerNode::First(void* session) {
    constexpr int kMembers = 0xEAC;
    return Leftmost(ToNode(Field<uint32_t>(session, kMembers)));
}

/** SessionGamerNode::Next @ 0x8236C838 | size: 0x68 */
SessionGamerNode* SessionGamerNode::Next() {
    if (m_pRight != 0) {
        return Leftmost(ToNode(m_pRight));
    }
    SessionGamerNode* node = this;
    SessionGamerNode* parent = Parent(node);
    while (parent != nullptr && ToNode(parent->m_pRight) == node) {
        node = parent;
        parent = Parent(node);
    }
    return parent;
}

void* SessionGamerNode::GetGamer() const {
    return ToGamer(FromGuest(m_pGamer));
}

// ── Messages ────────────────────────────────────────────────────────────────

namespace {

/** The original reads address 0xEAC without a session. */
void SendToMembers(void* session, PongNetMessage& message) {
    if (session == nullptr) {
        return;
    }
    for (SessionGamerNode* node = SessionGamerNode::First(session); node != nullptr; node = node->Next()) {
        SendReliableMessage(FindGamerConnection(node->GetGamer()), message);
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
    constexpr int kGamerId = 0x60;

    void* match = GetSession(0);
    void* session = GetSession(1);
    if (session == nullptr) {
        return;   // the original reads address 0xEAC
    }
    for (SessionGamerNode* node = SessionGamerNode::First(session); node != nullptr; node = node->Next()) {
        void* gamer = node->GetGamer();
        if (!IsGamerInSession(match, Field<netGamerId>(gamer, kGamerId))) {
            SendReliableMessage(FindGamerConnection(gamer), message);
        }
    }
}

void SendToAllMembers(PongNetMessage& message) {
    SendToMatchMembers(message);
    SendToOtherSessionMembers(message);
}

} // namespace pongnet
