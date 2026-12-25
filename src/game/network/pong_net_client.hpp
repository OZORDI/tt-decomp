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
#include "game/network/pong_net_connections.hpp"
#include "game/network/pong_net_events.hpp"
#include "game/network/pong_net_message_data.hpp"
#include "game/network/pong_net_state_machine.hpp"
#include "rage/data/dat_base.hpp"
#include "rage/network/sn_connection_manager.hpp"

class gmLogic;

/** NetworkClient — vtable @ 0x8206C3F4 */
class NetworkClient : public rage::datBase {
public:
    static constexpr int kNoConnection = -1;

    // Only what follows from the code of LogicNetworkClient is known.
    enum State : int32_t {
        kNone = 0,
        kHost = 1,      // has the right time from the start; the name is a conclusion from that
        kClient = 2,    // asks the host for the time with MatchTimeSyncRequestMessageEx
        kSpectator = 3, // asks for the time with MatchTimeSyncRequestMessage; named by its use
    };

    /** Result of OnMessage. */
    enum MessageResult : int { kNotHandled = 0, kHandled = 2 };

    ~NetworkClient() override;                                 // [0] @ 0x8239A650, 0x8239A6A0
    /** A state that is set stays until Reset. The body is shared by the derived classes. */
    virtual bool SetState(int state) = 0;                      // [1]
    virtual void Update() = 0;                                 // [2]
    virtual void Reset() = 0;                                  // [3]
    virtual uint32_t GetEventGroups() const = 0;               // [4] bits as in g_messageSinkGroups
    virtual bool OnEvent(const pongGameEvent& event) = 0;      // [5]
    virtual int  OnMessage(const rage::rlPeerDescriptor* from, int connection, rage::datBitBuffer& buffer) = 0;   // [6]
    virtual void OnMatchTimeSync(rage::datBitBuffer& /*buffer*/, int /*connection*/) {}        // [7]
    virtual void OnForceMatchTimeSync(rage::datBitBuffer& /*buffer*/, int /*connection*/) {}   // [8]

    /** Calls OnMessage. Its address is in m_messageHandler. @ 0x823A8408 and 0x823A83F8, body @ 0x823A9B10 */
    static uint32_t DispatchMessage(void* client, const rage::rlPeerDescriptor& from, int connection,
                                    rage::datBitBuffer& buffer);

    bool IsHost() const { return m_state == kHost; }           // @ 0x8239A8B8
    /** Round trip time of a connection in milliseconds, 0xFFFF if it is not open. @ 0x8239A868 */
    uint16_t GetPing(int connection) const;

    /**
     * NetworkClient::SendMessage<HitDataMessage> @ 0x82397130 | size: 0x118
     *
     * Sends a message. `sequence` gets the number that the acknowledgement will have. The original has a
     * copy for every message class; `flags` and `sequence` are parameters only of those copies that get
     * different values. Called by LogicNetworkClient:
     *   0x8239B6F0  StateSyncRequestMessage         0x8239BA20  MatchTimeSyncRequestMessageEx
     *   0x8239B800  StateSyncMessage                0x8239BB30  MatchTimeSyncRequestMessage
     *   0x8239B910  ForceMatchTimeSyncMessage       0x8239BC40  MatchTimeSyncMessage
     * by SinglesNetworkClient and SpectatorNetworkClient:
     *   0x82397248  ServeReadyMessage               0x82398F78  DisconnectingSinglesClientMessage
     *   0x82397410  ServeAbortMessage               0x82399088  ServeUnlockMessage
     *   0x823975E0  PlayerUpdateMessage             0x82399250  DataRequestFailedMessage
     *   0x823977B8  PlayerMovementMessage           0x82399558  AcceptSpectatorMessage
     *   0x82397988  PlayerStopMessage               0x82399668  DenySpectatorMessage
     *   0x82397B58  ServeStartedMessage             0x82399778  MatchDataSyncResponseMessage
     *   0x82397D28  SwingStartedMessage             0x82399888  LoadingStateRequestMessage
     *   0x82397EF0  JunkSwingStartedMessage         0x82399A88  SpectatorBallHitMessage
     *   0x823980B8  SignalReadyToServeMessage       0x82399B98  ScoreMessage
     *   0x82398280  DataRequestMessage              0x82399CA8  LoadDataQueryResponse
     *   0x82398390  RemoteServeReadyMessage         0x82399DB8  DropSpectatorConnection
     *   0x823984A0  SkipReplayMessage               0x82399EC8  ServeFaultMessage
     *   0x823986D0  PointDeclaredMessage            0x82399FD8  ServeLetMessage
     *   0x82398B88  BallHitMessage                  0x8239A0E8  ExitPostGameMessage
     *   0x82398C98  ReplayEmoteMessage              0x8239A1F8  PostPointExitMessage
     *   0x82398E68  DataSendMessage                 0x8239A310  TwoMinuteWarningMessage
     *   0x8239A428  EnteringReplayMessage           0x8239A540  MatchStatsMessage
     *   0x823CE680  MatchDataSyncMessage
     * by PongNetGameModeCoordinator:
     *   0x823A7590  SessionTimeSyncMessage          0x823A7898  SessionTimeSyncRequestMessage
     *   0x823A7788  ForceSessionTimeSyncMessage
     */
    template <class Message>
    void SendMessage(int connection, Message& message, int flags, uint16_t* sequence = nullptr);
    /**
     * NetworkClient::Send<InternalMessageRelay> @ 0x823987E0 | size: 0x11C
     *
     * Like SendMessage, but does nothing without a connection. The other copies that are not inlined:
     *   0x823989B8  UserRequestReplayMessage        0x82399360  LoadingStateResponseMessage
     */
    template <class Message>
    void Send(int connection, Message& message, int flags, uint16_t* sequence = nullptr);

    rage::snConnectionManager::MessageHandler m_messageHandler;   // +0x04
    int32_t m_state = kNone;       // +0x1C
    bool    m_isHandlerRegistered = false;  // +0x20  m_messageHandler is registered
    bool    m_isActive = false;    // +0x21  a state was set
};

// These two are inlined wherever the original uses them.
inline bool NetworkClient::SetState(int state) {
    if (!m_isActive) {
        m_state = state;
        m_isActive = true;
    }
    return m_isActive;
}

inline void NetworkClient::Reset() {
    if (m_isActive) {
        m_state = kNone;
        m_isActive = false;
    }
}

template <class Message>
void NetworkClient::SendMessage(int connection, Message& message, int flags, uint16_t* sequence) {
    (void)message.GetTypeName();   // for a debug print that is not in the retail game
    rage::netMessage buffer = WriteMessage(message);
    QueueMessage(connection, buffer, flags, sequence);
}

template <class Message>
void NetworkClient::Send(int connection, Message& message, int flags, uint16_t* sequence) {
    if (connection != kNoConnection) {
        SendMessage(connection, message, flags, sequence);
    }
}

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

    void OnMatchTimeSync(rage::datBitBuffer& buffer, int connection) override;        // [7]  @ 0x8239B4F8
    void OnForceMatchTimeSync(rage::datBitBuffer& buffer, int connection) override;   // [8]  @ 0x8239B420
    virtual void QueryLoadingState() {}                        // [9]
    virtual void SendForceMatchTimeSync(int connection);       // [10] @ 0x8239AD40
    virtual void RequestMatchTimeSync(int connection);         // [11] @ 0x8239ADC0
    virtual void LockMatchTime();                              // [12] @ 0x8239AF80
    virtual void UnlockMatchTime();                            // [13] @ 0x8239AF98
    virtual float GetFrameMatchTime() const;                   // [14] @ 0x8239AFB0
    virtual float GetMatchTime() const;                        // [15] @ 0x8239AFE0
    virtual void SetDelayedMatchTime(bool force, const netClockTime& time, float delay);   // [16] @ 0x8239B030
    virtual void SetMatchTime(bool force, const netClockTime& time);                       // [17] @ 0x8239B000
    virtual void ResetMatchTime();                             // [18] @ 0x8239B080
    virtual void OnMatchTimeSyncRequest(rage::datBitBuffer& buffer, int connection);       // [19] @ 0x8239B0D0
    virtual void OnMatchTimeSyncRequestEx(rage::datBitBuffer& buffer, int connection);     // [20] @ 0x8239B1F0
    virtual void OnReservedAfterSyncRequest() {}               // [21] no caller found, purpose unknown

    /**
     * Connects the client with the running match and gives it a state. NetStateSync
     * and NetDataQuery start again. The original declares this in both derived
     * classes: [22] @ 0x82392070 and 0x823CA4C8.
     */
    virtual bool Start(gmLogic* logic, int state) = 0;

    /** Functions that get this client when it gets a state and when it loses it. */
    void SetCallbacks(const netCallback& onActive, const netCallback& onReset) {
        m_onActive = onActive;
        m_onReset = onReset;
    }

    NetBallOwner& GetBallOwner() { return m_ballOwner; }
    bool HasGameLogic() const { return m_pGameLogic != nullptr; }

protected:
    // The derived classes call these from the functions of the same slot.
    bool SetStateBase(int state);                              // @ 0x8239AAB0
    void ResetBase();                                          // @ 0x8239AB18
    bool OnEventBase(const pongGameEvent& event);              // @ 0x8239A718
    int  OnMessageBase(const rage::rlPeerDescriptor* from, int connection, rage::datBitBuffer& buffer);   // @ 0x8239ABD8

    NetBallOwner m_ballOwner;                // +0x24
    gmLogic*         m_pGameLogic = nullptr;     // +0x34
    netCallback           m_onActive;                 // +0x38  gets this client
    netCallback           m_onReset;                  // +0x48  gets this client
    AckHandling           m_acks;                     // +0x60
    TimeDifferenceHistory m_roundTripTimes;           // +0x310  of the match time requests
    bool                  m_hasMatchTime = false;     // +0x3D4  the clock was set at least once
};
