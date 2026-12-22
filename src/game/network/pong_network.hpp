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

/**
 * SinglesNetworkClient — vtable @ 0x8206C32C
 *
 * The client of a match between two players. Only slot 9 is decompiled. Its own
 * functions are slots 0 (0x82391F98), 1 (0x823CA528), 2 (0x823920E8),
 * 3 (0x82392270), 4 (0x82392310), 5 (0x82392318), 6 (0x82394268), 9, and
 * 22 (0x82392070) and 23 (0x82393B58), which the base class does not have.
 */
class SinglesNetworkClient : public LogicNetworkClient {
public:
    void vfn_9() override;            // [9] @ 0x823941D0

protected:
    bool  m_unk100E = false;          // +0x100E  set by vfn_9
    bool  m_unk100F = false;          // +0x100F  cleared by vfn_9
    float m_unk1010 = 0.0f;           // +0x1010  a value of the tuning data
};

/** Time since a start. Both times are FLT_MAX while it is stopped. */
struct netStopwatch {
    enum State : int32_t { kStopped = 0, kRunning = 1 };

    State m_state;                    // +0x00
    float m_startTime;                // +0x04
    float m_currentTime;              // +0x08

    void Update();                    // @ 0x823CCEF8
};

/** Name and number that identify a gamer in the session data. */
struct netGamerName {
    char     m_name[16];              // +0x00
    uint64_t m_unk10;                 // +0x10
};

void ApplyConnectionPolicies(void* self);                                     // @ 0x82391C30
bool UpdateSessionPings(void* self);                                          // @ 0x822FDDC0
void SendToOtherSessionMembers(PongNetMessage& message);                      // @ 0x823A87E8
bool IsGamerValueSet(void* gamer);                                            // @ 0x823B4E18
bool ReadGamerName(rage::netBitBuffer& buffer, netGamerName& gamer);          // @ 0x823F3EE8

// ── pongLiveManager  [vtable @ 0x8206E64C] ───
// Confirmed methods: EndSession, GetAvailablePeerIndex, GetAvailableSpectatorIndex, SetSpectatorSlot, StatsReaderNotifyHandler
// Field hints: m_peerSlots:array, m_spectatorSlots:array
struct pongLiveManager {
    void**      vtable;           // +0x00

    // ── field access clusters ──
    uint32_t     m_pPeerArray;       // +0x0038  R:7 W:0  pointer to peer array
    uint32_t     m_numPeers;         // +0x003c  R:7 W:0  number of peers in array
    uint32_t     m_pSpectatorSlot0;  // +0x0044  R:0 W:1  spectator slot 0
    uint32_t     m_pSpectatorSlot1;  // +0x004c  R:0 W:1  spectator slot 1

    // ── virtual methods ──
    virtual ~pongLiveManager();                  // [0] @ 0x823aae40

    // ── non-virtual methods (from debug strings) ──
    void StartSession();
    int GetAvailablePeerIndex(int sessionType);
    void SetSpectatorSlot();
    int GetAvailableSpectatorIndex(void* coordinator);
    void EndSession();
    void InitSessionDescriptor(void* descriptor);
    void WriteSessionStats();
    void StatsReaderNotifyHandler(void* notifyEvent);
};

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
