/**
 * pong_net_singles_client.hpp — the client of a match between two players
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "game/network/pong_net_client.hpp"
#include "game/network/pong_net_connections.hpp"
#include "game/network/pong_net_message_queue.hpp"
#include "game/network/pong_net_messages_rally.hpp"
#include "game/network/pong_net_spectators.hpp"
#include "game/network/pong_net_state_machine.hpp"

class Gamer;

class ReplayEmoteMessage;

/**
 * SinglesNetworkClient — vtable @ 0x8206C32C, 0x11E0 bytes
 *
 * Sends what the local player does to the other machine and uses what comes from
 * there. Both kinds of messages also go to the spectators.
 */
class SinglesNetworkClient : public LogicNetworkClient {
public:
    /** Answer to msgNet::kScoreDataQuery. The defaults are those of the states that ask for it. */
    struct ScoreData {
        int32_t m_pointWinner = -1;     // +0x00  for the machine that gets it
        int32_t m_isOwner = -1;         // +0x04  of the ball
        float   m_ownerSince = 0.0f;    // +0x08
        float   m_timeLeft = 0.0f;      // +0x0C  see g_pointEndTimeLeft
        uint8_t m_isLet = 0;            // +0x10
    };
    /** Answer to msgNet::kReplayStateQuery. */
    struct ReplayData {
        float  m_requestTime = -1.0f;   // +0x00  FLT_MAX without a request
        bool   m_hasRequest = false;    // +0x04
        int8_t m_logicState = -1;       // +0x05
    };

    SinglesNetworkClient();                                    // @ 0x82391D80
    ~SinglesNetworkClient() override;                          // [0] @ 0x82391F98, body @ 0x82391FE8

    bool SetState(int state) override { return SetStateBase(state); }   // [1] @ 0x823CA528
    void Update() override;                                    // [2] @ 0x823920E8
    void Reset() override;                                     // [3] @ 0x82392270
    uint32_t GetEventGroups() const override { return 0x97; }  // [4] @ 0x82392310
    bool OnEvent(const pongGameEvent& event) override;         // [5] @ 0x82392318
    int  OnMessage(const rage::rlPeerDescriptor* from, int connection, rage::datBitBuffer& buffer) override;   // [6] @ 0x82394268
    void QueryLoadingState() override;                         // [9] @ 0x823941D0, the next Update sends the query
    /** Connects the client with the running match and gives it a state. NetStateSync and NetDataQuery start again. */
    virtual bool Start(gmLogic* logic, int state);             // [22] @ 0x82392070
    /** Events between the two that send and request data. [23] @ 0x82393B58 */
    virtual bool OnDataEvent(const pongGameEvent& event);

    /** Starts to use a connection. @ 0x82393E48 */
    void Connect(int connection, bool isHost);
    void AddSpectatorConnection(Gamer* gamer);                  // @ 0x82393F10
    void ResetPeerConnection(bool sendDisconnect, bool resetOwner, bool viaForfeit);   // @ 0x82394060
    void ResetSpectatorConnections(bool viaForfeit);           // @ 0x82396308

    /** Owner of the ball: true without a hit of its own. Otherwise true with a received hit. @ 0x823941F8 */
    bool IsHitMissing() const;
    /** Stores where the players stand and sends the match data to new spectators. @ 0x82395D90 */
    void SendMatchData();
    /**
     * Brings the other machine to `state`, which this one is in, and stays there `extraTime` seconds longer. Does
     * nothing while the machines are being synchronised. @ 0x823961F0
     */
    void SyncState(int state, float extraTime, const char* stateName);
    bool IsSyncing() const { return m_stateSync.m_syncMode != 0; }
    /** Shows what the message with the emote and the replay has told, see m_pPendingEmote. @ 0x82395F78 */
    void UsePendingEmote();
    /** Tells the clients when it is too late to watch a match that takes so many seconds. @ 0x82396420 */
    void SetSpectatorCutoff(float matchSeconds);
    /** Whether it is a ranked match of a session. @ 0x82396530 */
    static bool IsRankedSession();
    /** Whether messages for this connection are possible: the other player or a spectator. @ 0x82399998 */
    static bool IsConnected(SinglesNetworkClient* client, int connection);

    alignas(16) int32_t           m_connection = kNoConnection;   // +0x03E0  to the other player
    NetSpectators<4>     m_spectators;                // +0x03E4
    NetStateSync                  m_stateSync;                 // +0x0408
    NetDataQuery                  m_dataQuery;                 // +0x0450
    alignas(16) NetDataRequestQueue  m_dataRequests;  // +0x0690
    alignas(16) NetSpectatorSyncList m_spectatorSyncs;   // +0x0D60
    netDataBlock                  m_playerPositions;           // +0x0E10  see StorePlayerPositions
    bool                          m_isLoadingQueried = false;  // +0x100E
    bool                          m_isLoadingQuerySent = false;   // +0x100F  an answer is missing
    float                         m_loadingQueryTimer = 1.0f;  // +0x1010
    uint16_t                      m_lastMovement = 0;          // +0x1014  number of the last movement message
    SwingStartedMessage*          m_pPendingSwing = nullptr;   // +0x1018  of a hit that is not known yet
    ReplayEmoteMessage*           m_pPendingEmote = nullptr;   // +0x101C
    alignas(16) HitDataMessage    m_sentHit;                   // +0x1020
    alignas(16) HitDataMessage    m_receivedHit;               // +0x1100

private:
    static constexpr int kNoPlayer = -1;

    template <class Message>
    void SendToAll(Message& message, int flags);               // the other player and the spectators
    /**
     * SinglesNetworkClient::SendToSpectators<ServeReadyMessage> @ 0x82397358 | size: 0xB4
     *
     * Sends to the spectators that have the match data. The other copies:
     *   0x82397528  ServeAbortMessage           0x823985B0  SkipReplayMessage
     *   0x823976F8  PlayerUpdateMessage         0x82398900  InternalMessageRelay
     *   0x823978D0  PlayerMovementMessage       0x82398AD0  UserRequestReplayMessage
     *   0x82397AA0  PlayerStopMessage           0x82398DB0  ScoreMessage
     *   0x82397C70  ServeStartedMessage         0x82399198  ServeUnlockMessage
     *   0x82397E38  SwingStartedMessage         0x82398000  JunkSwingStartedMessage
     *   0x823981C8  SignalReadyToServeMessage
     */
    template <class Message>
    void SendToSpectators(Message& message, int flags);
    template <class Message>
    void SendToPeer(Message& message, int flags);              // if there is a connection
    /** Sends a message and calls the function when the other machine has it. */
    template <class Message>
    void SendWithAcknowledgement(Message& message, void* onAcknowledged);
    void ForgetStreams();                                      // inlined in the original
    void ResetHits();                                          // inlined in the original

    // Events, in the order of OnEvent
    void SendFinalHit(int playerIndex);
    void SendHitUpdate(int playerIndex);
    void SendPlayerState(int playerIndex);
    void SendPlayerStop(int playerIndex);
    void SendReadyToServe(int slot);
    void SendRemoteServeReady(int playerIndex);
    void UseReceivedHit(int playerIndex);
    void RelayGameEvent(const pongGameEvent& event);
    void ForgetPeer();
    bool OnPlayerEvent(const pongGameEvent& event);
    bool OnMatchEvent(const pongGameEvent& event);
    void SendBallHit(const pongGameEvent& event);
    void SendReplayEmote(const pongGameEvent& event);
    void SendReplayScore(int8_t emotePlayer, bool isEmoteChosen, bool isReplayChosen);  // inlined in the original
    void EndRallyLater();
    /** Events that only spectators need. True if it is one of them. @ 0x82396828 */
    bool OnSpectatorEvent(const pongGameEvent& event);
    template <class Block>
    void AnswerDataRequest(const Block& block);                // inlined in the original

    // Messages. A result is a player index or kNoPlayer.
    template <class Message>
    void UseAndRelay(rage::datBitBuffer& buffer, int flags);
    template <class Message>
    void RelayAndUseMovement(rage::datBitBuffer& buffer);
    int  OnHitData(rage::datBitBuffer& buffer);                // @ 0x82395590
    void HandleBallHitMessage(rage::datBitBuffer& buffer);     // @ 0x82395750
    int  OnSwingStarted(rage::datBitBuffer& buffer);           // @ 0x82395918
    void OnSpectatorConnectRequest(const rage::rlPeerDescriptor* from, int connection, rage::datBitBuffer& buffer);   // @ 0x82395B40
    bool CanAddSpectator(Gamer* gamer, int connection) const;
    bool OnPlayerMessage(int32_t type, rage::datBitBuffer& buffer, int* hitPlayer);
    bool OnSyncMessage(int32_t type, int connection, rage::datBitBuffer& buffer, int* result);
    bool OnMatchMessage(int32_t type, const rage::rlPeerDescriptor* from, int connection, rage::datBitBuffer& buffer);
    void OnPlayerUpdate(rage::datBitBuffer& buffer);
    void OnServeStarted(rage::datBitBuffer& buffer);
    void OnRemoteServeReady(rage::datBitBuffer& buffer);
    void OnServeUnlock(rage::datBitBuffer& buffer);
    bool OnStateSyncRequest(int connection, rage::datBitBuffer& buffer);
    void OnDataRequest(int connection, rage::datBitBuffer& buffer);
    void OnLoadingStateRequest(int connection);
    void OnLoadingStateResponse(rage::datBitBuffer& buffer);
    void OnLoadDataQuery();
    void OnGameEventRelay(rage::datBitBuffer& buffer);
    void OnConnectionClosed(int connection);

    void UsePendingSwing();                                    // @ 0x82395A50
    void AddHitMessage(bool isHomePlayer, float hitTime);      // @ 0x823960C0
    void RequestLoadingState();                                // @ 0x82396598
    void StorePlayerPositions();                               // @ 0x823966F0

    // Functions for callbacks
    static void OnServeAcknowledged(SinglesNetworkClient* client);   // @ 0x823966B8
    static void OnHitAcknowledged(SinglesNetworkClient* client);     // @ 0x823966C8
    static void OnEmoteAcknowledged(SinglesNetworkClient* client);   // @ 0x823966D8
    static void OnSpectatorCutoff(void* client);               // @ 0x82396518
    static void GetLogicState(SinglesNetworkClient* client, int32_t* state);     // @ 0x82396690
    static void GetConnection(SinglesNetworkClient* client, int32_t* connection);   // @ 0x823966A0
};

/** Number of the player that an index of the player manager stands for, see FindPlayer. */
uint8_t NetworkIndex(int playerIndex);

/** Removes the first message of its type that waits in the clock, after using it if asked to. */
void RemovePendingReadyToServe(NetTimedMessageSortedQueue* clock, bool use);   // @ 0x823999F8

template <class Message>
void SinglesNetworkClient::SendToPeer(Message& message, int flags) {
    Send(m_connection, message, flags);
}

template <class Message>
void SinglesNetworkClient::SendToSpectators(Message& message, int flags) {
    for (int i = 0; i < m_spectators.m_count; ++i) {
        const int connection = GetGamerConnection(m_spectators.m_entries[i].m_pGamer);
        if (m_spectators.IsReady(connection)) {
            Send(connection, message, flags);
        }
    }
}
