/**
 * pong_net_message_requester.hpp — asks the members of a session for a message
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "game/network/pong_net_client.hpp"
#include "game/network/pong_net_state_machine.hpp"

/**
 * SessionMessageRequester — vtable @ 0x82070AB4, 0x40 bytes
 *
 * Sends a RequestDataMessage to one member after the other until one of them answers
 * with a message of the class asked for, or until five seconds have passed. The
 * names of the class and its states come from the RTTI.
 */
class SessionMessageRequester final : public pongnet::StateMachine {
public:
    enum StateIndex : int {
        kIdle = 0,
        kRequestingMessage = 1,
        kAwaitingMessage = 2,
        kStateCount = 3,
    };

    enum Status : int32_t {
        kNoRequest = 0,
        kWaiting = 1,
        kReceived = 2,
        kTimedOut = 3,
    };

    /** Function that gets the answer. Without one, `connection` is -1 and `buffer` null. */
    struct Callback {
        using Function = void (*)(void* object, bool isReceived, int connection,
                                  rage::netBitBuffer* buffer);
        void*    m_object = nullptr;      // +0x00
        Function m_function = nullptr;    // +0x04
    };

    SessionMessageRequester();                    // @ 0x823C9900
    ~SessionMessageRequester() override = default;   // [0] @ 0x823C9980

    void Update() override;                       // [4]  @ 0x823C9BA0
    void CreateStates(void* argument) override;                 // [8]  @ 0x823C9C40
    void onReset() override {}                    // [10] @ 0x8234A1C0
    bool onIsStateChangeOK(int state) override;   // [13] @ 0x823C9D80

    /** Asks the members of a session, always the one with the spectators. @ 0x823C99F8 */
    void StartRequest(int32_t messageType, int session, const Callback& callback);

    /** Does not wait for the answer any more. Inlined in the original. */
    void Cancel() {
        if (m_status == kWaiting) {
            m_status = kNoRequest;
            Finish();
        }
    }

    int32_t          m_messageType;               // +0x14  not initialised
    Callback         m_callback;                  // +0x18
    Status           m_status = kNoRequest;       // +0x20
    uint32_t         m_deadline;                  // +0x24  in ticks, not initialised
    rage::snConnectionManager::MessageHandler m_messageHandler;   // +0x28

private:
    class stateBase;
    class stateIdle;
    class stateRequestingMessage;
    class stateAwaitingMessage;

    void Complete(Status status, int connection, rage::netBitBuffer* buffer);   // inlined in the original
    void Finish();                                // @ 0x823C9AA8
    stateBase* GetState(int state) const;         // @ 0x823C9E18

    /** Takes the messages of the network. @ 0x823CA1B0, body @ 0x823C9B18 */
    static uint32_t DispatchMessage(void* requester, const rage::rlPeerAddress* from, int connection,
                                    rage::netBitBuffer* buffer);
};
