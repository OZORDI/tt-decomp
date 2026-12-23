/**
 * pong_net_spectator_client.hpp — the client of a gamer who watches a match
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cfloat>
#include <cstdint>

#include "game/network/pong_net_averager.hpp"
#include "game/network/pong_net_client.hpp"
#include "game/network/pong_net_message_queue.hpp"
#include "game/network/pong_net_state_machine.hpp"

/** Time since a start. Both times are FLT_MAX while it is stopped. */
struct netStopwatch {
    enum State : int32_t { kStopped = 0, kRunning = 1 };

    void Update();                    // @ 0x823CCEF8

    State m_state = kStopped;         // +0x00
    float m_startTime = FLT_MAX;      // +0x04
    float m_currentTime = FLT_MAX;    // +0x08
};

/** SpectatorNetworkClient — vtable @ 0x82070D14, 0x11C0 bytes */
class SpectatorNetworkClient : public LogicNetworkClient {
public:
    /** Not decompiled yet; as SinglesNetworkClient uses two hits, this keeps the last ones. */
    struct UnkSlot {
        void* m_unk00 = nullptr;      // +0x00
        bool  m_unk04 = false;        // +0x04
    };

    SpectatorNetworkClient();                                  // @ 0x823CA2A0
    // TODO: decompile the functions below; they are declared to complete the class.
    ~SpectatorNetworkClient() override;                        // [0] @ 0x823CA408
    bool SetState(int state) override { return SetStateBase(state); }   // [1] @ 0x823CA528
    void Update() override;                                    // [2] @ 0x823CA530
    void Reset() override;                                     // [3] @ 0x823CA5E8
    uint32_t GetEventGroups() const override { return 0x86; }  // [4] @ 0x823CA628
    bool OnEvent(const pongGameEvent& event) override;         // [5] @ 0x823CA630
    int  OnMessage(void* unk, int connection, rage::netBitBuffer& buffer) override;   // [6] @ 0x823CAA48
    void OnMatchTimeSync(rage::netBitBuffer& buffer, int connection) override;        // [7] @ 0x823CC3C8
    bool Start(netGameLogic* logic, int state) override;       // [22] @ 0x823CA4C8

    alignas(16) int32_t m_connection = kNoConnection;   // +0x03E0
    bool        m_unk3E4 = false;                 // +0x03E4
    UnkSlot     m_unk3E8[2];                      // +0x03E8
    int32_t     m_unk3F8 = 0;                     // +0x03F8  number of the elements before
    uint8_t     m_unk3FC[0x168] = {};             // +0x03FC
    int32_t     m_unk564 = 0;                     // +0x0564
    float       m_unk568 = 0.0f;                  // +0x0568
    bool        m_unk56C = false;                 // +0x056C
    FloatAverager<10> m_unk570;                   // +0x0570
    NetDataQuery      m_dataQuery;                // +0x05E4
    alignas(16) pongnet::NetDataRequestQueue m_dataRequests;   // +0x0830
    int32_t      m_unkF00 = 0;                    // +0x0F00
    netDataBlock m_unkF04;                        // +0x0F04
    int32_t      m_unk1104 = 0;                   // +0x1104
    int32_t      m_unk1108 = -1;                  // +0x1108
    pongnet::NetTimedMessageSortedQueue m_queue;  // +0x110C
    alignas(8) netGamerId m_gamers[2];            // +0x1170  the players of the match
    netCallback  m_unk11A0;                       // +0x11A0
    bool         m_unk11B0 = false;               // +0x11B0
    bool         m_unk11B1 = false;               // +0x11B1
    netStopwatch m_stopwatch;                     // +0x11B4
};
