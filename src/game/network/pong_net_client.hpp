/**
 * pong_net_client.hpp — the connection to the other machine of a network game
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * NetworkClient and LogicNetworkClient are abstract in the original as well.
 * SinglesNetworkClient (vtable @ 0x8206C32C) and SpectatorNetworkClient
 * (0x82070D14) derive from LogicNetworkClient; most of their code is not
 * decompiled yet, see pong_network.cpp.
 */
#pragma once

#include <cstdint>

#include "game/network/net_io_bit_buffer.hpp"
#include "game/network/pong_net_ack.hpp"
#include "game/network/pong_net_averager.hpp"
#include "game/network/pong_net_ball_owner.hpp"
#include "game/network/pong_net_events.hpp"
#include "game/network/pong_net_message_data.hpp"
#include "game/network/pong_net_state_machine.hpp"

class PongNetMessage;

/**
 * Registration with the connection manager that delivers the messages.
 * rage::snConnectionManager::MessageHandler — vtable @ 0x8205C750
 */
class snMessageHandler {
public:
    snMessageHandler() = default;          // @ 0x822EDA08
    virtual ~snMessageHandler();           // [0] @ 0x822EDA60

    void*             m_pObject = nullptr;    // +0x04  first argument of the function
    void*             m_pFunction = nullptr;  // +0x08
    snMessageHandler* m_pPrevious = nullptr;  // +0x0C
    snMessageHandler* m_pNext = nullptr;      // +0x10
    void*             m_pManager = nullptr;   // +0x14  null while not registered
};

/**
 * Node of the list of a session's event handlers — vtable @ 0x8205C7A4
 * NotifyHandler of rage::rlNotifier<rage::snSession, rage::snNotifyBase> in the RTTI.
 */
class snSessionEventHandler {
public:
    using Function = void (*)(void* object, void* session, int notifyCode, void* notification);

    snSessionEventHandler() = default;        // @ 0x822F9760
    virtual ~snSessionEventHandler();         // [0] @ 0x822F9888
    /** A function of the session in the original. @ 0x822EDAD8 */
    static void Register(void* session, snSessionEventHandler* handler);
    void Unregister(void* session);           // inlined in the original

    void*                  m_pObject = nullptr;    // +0x04  first argument of the function
    Function               m_pFunction = nullptr;  // +0x08
    snSessionEventHandler* m_pPrevious = nullptr;  // +0x0C
    snSessionEventHandler* m_pNext = nullptr;      // +0x10
    void*                  m_pList = nullptr;      // +0x14  null while not registered
};

/** NetworkClient — vtable @ 0x8206C3F4 */
class NetworkClient {
public:
    static constexpr int kNoConnection = -1;

    // Only what follows from the code of LogicNetworkClient is known.
    enum State : int32_t {
        kNone = 0,
        kHost = 1,      // has the right time from the start; the name is a conclusion from that
        kClient = 2,    // asks the host for the time with MatchTimeSyncRequestMessageEx
        kState3 = 3,    // asks for the time with MatchTimeSyncRequestMessage
    };

    /** Result of OnMessage. */
    enum MessageResult : int { kNotHandled = 0, kHandled = 2 };

    virtual ~NetworkClient();                                  // [0] @ 0x8239A650, 0x8239A6A0
    virtual bool SetState(int state) = 0;                      // [1]
    virtual void Update() = 0;                                 // [2]
    virtual void Reset() = 0;                                  // [3]
    virtual uint32_t GetEventGroups() const = 0;               // [4] bits as in g_messageSinkGroups
    virtual bool OnEvent(const pongGameEvent& event) = 0;      // [5]
    virtual int  OnMessage(void* unk, int connection, rage::netBitBuffer& buffer) = 0;   // [6]
    virtual void OnMatchTimeSync(rage::netBitBuffer& /*buffer*/, int /*connection*/) {}        // [7]
    virtual void OnForceMatchTimeSync(rage::netBitBuffer& /*buffer*/, int /*connection*/) {}   // [8]

    /** Calls OnMessage. Its address is in m_messageHandler. @ 0x823A8408, body @ 0x823A9B10 */
    static int DispatchMessage(NetworkClient* client, void* unk, int connection, rage::netBitBuffer* buffer);

    bool IsHost() const { return m_state == kHost; }           // @ 0x8239A8B8

    snMessageHandler m_messageHandler;      // +0x04
    int32_t          m_state = kNone;       // +0x1C
    bool             m_unk20 = false;       // +0x20
    bool             m_isActive = false;    // +0x21  a state was set
};

/**
 * What the clients use of gmLogic, the logic of the running match. Only two of its
 * virtual functions are used here; the 18 between the destructor and them are not
 * declared.
 */
class netGameLogic : public pongnet::StateMachine {
public:
    virtual void vfn_15() = 0;              // [15]
    virtual void vfn_16() = 0;              // [16]
    virtual void vfn_17() = 0;              // [17]
    virtual void vfn_18() = 0;              // [18]
    virtual int  GetUnk() = 0;              // [19]
    virtual void Release() = 0;             // [20]
};

/**
 * LogicNetworkClient — vtable @ 0x8206C394
 *
 * Keeps the match clocks of the two machines equal, handles acknowledgements
 * and sends the messages of NetStateSync.
 */
class LogicNetworkClient : public NetworkClient {
public:
    LogicNetworkClient();                                      // @ 0x8239A8D8
    ~LogicNetworkClient() override;                            // [0] @ 0x8239A9E8, 0x8239AA38

    void OnMatchTimeSync(rage::netBitBuffer& buffer, int connection) override;        // [7]  @ 0x8239B4F8
    void OnForceMatchTimeSync(rage::netBitBuffer& buffer, int connection) override;   // [8]  @ 0x8239B420
    virtual void vfn_9() {}                                    // [9]  SinglesNetworkClient: 0x823941D0
    virtual void SendForceMatchTimeSync(int connection);       // [10] @ 0x8239AD40
    virtual void RequestMatchTimeSync(int connection);         // [11] @ 0x8239ADC0
    virtual void LockMatchTime();                              // [12] @ 0x8239AF80
    virtual void UnlockMatchTime();                            // [13] @ 0x8239AF98
    virtual float GetFrameMatchTime() const;                   // [14] @ 0x8239AFB0
    virtual float GetMatchTime() const;                        // [15] @ 0x8239AFE0
    virtual void SetDelayedMatchTime(bool force, const netClockTime& time, float delay);   // [16] @ 0x8239B030
    virtual void SetMatchTime(bool force, const netClockTime& time);                       // [17] @ 0x8239B000
    virtual void ResetMatchTime();                             // [18] @ 0x8239B080
    virtual void OnMatchTimeSyncRequest(rage::netBitBuffer& buffer, int connection);       // [19] @ 0x8239B0D0
    virtual void OnMatchTimeSyncRequestEx(rage::netBitBuffer& buffer, int connection);     // [20] @ 0x8239B1F0
    virtual void vfn_21() {}                                   // [21]

    /**
     * Connects the client with the running match and gives it a state. NetStateSync
     * and NetDataQuery start again. The original declares this in both derived
     * classes: [22] @ 0x82392070 and 0x823CA4C8.
     */
    virtual bool Start(netGameLogic* logic, int state) = 0;

    /** Functions that get this client when it gets a state and when it loses it. */
    void SetCallbacks(const netCallback& onActive, const netCallback& onReset) {
        m_onActive = onActive;
        m_onReset = onReset;
    }

    pongnet::NetBallOwner& GetBallOwner() { return m_ballOwner; }
    bool HasGameLogic() const { return m_pGameLogic != nullptr; }

    /** Round trip time of a connection in milliseconds, 0xFFFF if it is not open. @ 0x8239A868 */
    static uint16_t GetPing(int connection);

protected:
    // The derived classes call these from the functions of the same slot.
    bool SetStateBase(int state);                              // @ 0x8239AAB0
    void ResetBase();                                          // @ 0x8239AB18
    bool OnEventBase(const pongGameEvent& event);              // @ 0x8239A718
    int  OnMessageBase(void* unk, int connection, rage::netBitBuffer& buffer);   // @ 0x8239ABD8

    pongnet::NetBallOwner m_ballOwner;                // +0x24
    netGameLogic*         m_pGameLogic = nullptr;     // +0x34
    netCallback           m_onActive;                 // +0x38  gets this client
    netCallback           m_onReset;                  // +0x48  gets this client
    AckHandling           m_acks;                     // +0x60
    TimeDifferenceHistory m_roundTripTimes;           // +0x310  of the match time requests
    bool                  m_hasMatchTime = false;     // +0x3D4  the clock was set at least once
};
