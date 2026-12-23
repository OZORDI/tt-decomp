/**
 * pong_net_game_modes.hpp — coordinators of the kinds of network games
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "game/network/pong_net_client.hpp"

namespace pongnet {

class PongNetExhibitionCoordinator;
class PongNetRoundRobinCoordinator;
class PongNetProxyCoordinator;
class PongNetGameModeCoordinator;

/** Receives the events of the game — msgMsgSink, vtable @ 0x82027B34 */
class netEventSink {
public:
    virtual ~netEventSink() = default;                         // [0]
    virtual bool OnEvent(const pongGameEvent& event) = 0;      // [1]
};

/**
 * PongNetGameModeManager — vtables @ 0x8206D450 and 0x8206D47C (at +0x24)
 * Passes events and messages to the coordinator of the present kind of game.
 */
class PongNetGameModeManager : public NetworkClient, public netEventSink {
public:
    PongNetGameModeManager();                                  // @ 0x8239DB00
    ~PongNetGameModeManager() override;                        // [0] @ 0x8239DD80, 0x823A6588
    bool SetState(int state) override;                         // [1] @ 0x8239DEF0
    void Update() override;                                    // [2] @ 0x8239DF30
    void Reset() override;                                     // [3] @ 0x8239DF80
    uint32_t GetEventGroups() const override;                  // [4] @ 0x8239E008
    bool OnEvent(const pongGameEvent& event) override;         // [5] @ 0x8239E2A0, 0x8239E288
    int  OnMessage(void* unk, int connection, rage::netBitBuffer& buffer) override;   // [6] @ 0x8239E260

    PongNetExhibitionCoordinator* m_pExhibition;               // +0x28
    PongNetRoundRobinCoordinator* m_pRoundRobin;               // +0x2C
    PongNetProxyCoordinator*      m_pProxy;                    // +0x30
    PongNetGameModeCoordinator*   m_pCoordinator = nullptr;    // +0x34  the one in use
    int32_t                       m_unk38 = -1;                // +0x38
};

} // namespace pongnet
