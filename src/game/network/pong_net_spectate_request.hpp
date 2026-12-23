/**
 * pong_net_spectate_request.hpp — looking for a player to watch
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A spectator gets a match from one of its two players. The players are asked one
 * after the other, until one accepts.
 */
#pragma once

#include <cstdint>

#include "game/network/pong_net_round_robin_data.hpp"

class SpectatorNetworkClient;

namespace pongnet {

/** There is only one, at 0x825D1754. A coordinator points to it while it needs an answer. */
struct SpectateRequest {
    enum State : int32_t {
        kNotAsked = 0,
        kAsked = 1,
        kAccepted = 2,
        kDenied = 3,
    };
    static constexpr int kPlayerCount = 2;
    static constexpr uint8_t kIsTimedOut = 0x80;   // bit of m_flags

    /** Starts anew. The number of the match is -1 outside of tournaments. */
    static SpectateRequest* Begin(int32_t match);
    /** Clears the pointer. */
    static void End(SpectateRequest*& request);

    /** Stores the answer of the player that was asked. False if none was. */
    bool Answer(State answer, const char* text);
    bool IsTimedOut(uint32_t now);

    int32_t  m_states[kPlayerCount];   // +0x00  a State
    int32_t  m_match;                  // +0x08  in a tournament
    uint32_t m_deadline;               // +0x0C  in ticks
    uint8_t  m_flags;                  // +0x10
};

/** Where the players are looked for, and as what the local gamer watches. */
enum class SpectateKind {
    kExternal,   // in the second session, as kRoleSpectatorOnly
    kInternal,   // in the first session, as kRoleSpectator
};

/**
 * Asks the next player, or acts on the answer: with the first yes the local gamer
 * becomes a spectator, with two noes he does not. Both end the request.
 * `match` is null outside of tournaments.
 */
void UpdateSpectateRequest(SpectateRequest*& request, SpectateKind kind,
                           const netRoundRobinData::Match* match, uint32_t now);

/** The client that watches, made the one in use. @ 0x82391410 with 0x82430978 */
SpectatorNetworkClient* UseSpectatorClient();

/** Whether the spectator client is in use and has found somebody to watch. Inlined in the original. */
bool IsWatchingPossible();

} // namespace pongnet
