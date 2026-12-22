/**
 * pong_net_gamer_data.hpp — the data that a gamer shows to the others
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A bit buffer at +0xA5C of every gamer of the session manager. The one of the
 * local gamer is sent to the other members when it has changed.
 */
#pragma once

#include <cstdint>

namespace pongnet {

/** Position and size of a value in the data. */
struct netGamerValue {
    int m_bit;
    int m_bitCount;
};

constexpr netGamerValue kSpectatorCount{31, 7};
/** 0 is a player of the match and 1 a spectator, see SetMatchPolicies. */
constexpr netGamerValue kGamerRole{38, 3};
constexpr netGamerValue kGamerUnk46{46, 2};
constexpr netGamerValue kGamerUnk48{48, 6};

int32_t GetGamerValue(void* gamer, const netGamerValue& value);   // inlined in the original
/** Also marks the data as changed. Inlined in the original. */
void SetGamerValue(void* gamer, const netGamerValue& value, int32_t newValue);

int  GetSpectatorCount(void* gamer);        // @ 0x823B4C30
void ClearSpectatorCount(void* gamer);      // @ 0x823B4BA0
/** Counts one spectator less for the local gamer. @ 0x8239B358 */
void RemoveOneSpectator();

// ── Gamers of the sessions ──────────────────────────────────────────────────

/** Gamer number `index` of a session, null without one. @ 0x823AD430 */
void* GetSessionGamer(int session, int index);
/** Gamer of a session that this machine has the connection to. @ 0x823AD498 */
void* FindSessionGamer(int session, int connection);
/** The same in all sessions, the second one first. Inlined in the original. */
void* FindGamerWithConnection(int connection);
/** The other player of the match, null without one. Inlined in the original. */
void* GetOpponentGamer();
/** Whether a gamer has a place in the first session. Inlined in the original. */
bool IsMatchSessionMember(void* gamer);

} // namespace pongnet
