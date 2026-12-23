/**
 * pong_network.hpp — the network code of the game
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Includes every part of it. New code should include the part it needs.
 */
#pragma once

#include <cstdint>

#include "game/network/pong_net_ack.hpp"
#include "game/network/pong_net_averager.hpp"
#include "game/network/pong_net_client.hpp"
#include "game/network/pong_net_events.hpp"
#include "game/network/pong_net_messages_match.hpp"
#include "game/network/pong_net_messages_rally.hpp"
#include "game/network/pong_net_messages_session.hpp"
#include "game/network/pong_net_messages_timing.hpp"
#include "game/network/pong_net_state_machine.hpp"
#include "game/network/pong_network_clients.hpp"

bool UpdateSessionPings(void* self);                                          // @ 0x822FDDC0
void SetMemberPolicies(void* manager);                                         // @ 0x823B2FD8

namespace pongLiveManagerInner {

// ── pongLiveManager::SessionManager  [vtable @ 0x8206E65C] ───
struct SessionManager {
    // ── virtual methods ──
    virtual ~SessionManager();                  // [0] @ 0x823aa048
    virtual void ScalarDtor(int flags); // [1] @ 0x823a9e88
    virtual void vfn_2();  // [2] @ 0x823a9f80
};

} // namespace pongLiveManagerInner

struct vec3;
struct lfs_vec4 { float x, y, z, w; };

extern void*    g_pNetMsgSingleton;   // @ 0x825D11D0 — type id of ServeStartedMessage
extern uint8_t* g_pPlayerLerpTable;   // @ 0x8261A3D0 — hit records of the players
