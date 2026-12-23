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
#include "game/network/pong_net_state_machine.hpp"

class ReplayEmoteMessage;

namespace pongnet {

/** Connection to a gamer, kNoConnection if there is no gamer. Inlined in the original. */
int GetGamerConnection(void* gamer);

/** Spectators that this machine sends the match to. Part of SinglesNetworkClient. */
class NetSpectators {
public:
    static constexpr int kMaxSpectators = 4;
    static constexpr int kNotFound = -1;

    struct Entry {
        void* m_pGamer = nullptr;        // +0x00
        bool  m_hasMatchData = false;    // +0x04  gets the messages of the match
    };

    int  Find(int connection) const;     // @ 0x82397038
    /** Connection to a spectator, kNoConnection unless it has the match data. Inlined in the original. */
    int  GetReadyConnection(int index) const;
    /** The last entry takes the place of the removed one. False if there is none. @ 0x823970A8 */
    bool Remove(int connection);
    /** Does nothing without a connection to the gamer. Inlined in the original. */
    void Add(void* gamer);

    Entry   m_entries[kMaxSpectators];   // +0x00
    int32_t m_count = 0;                 // +0x20
};

} // namespace pongnet

/**
 * SinglesNetworkClient — vtable @ 0x8206C32C, 0x11E0 bytes
 *
 * Sends what the local player does to the other machine and uses what comes from
 * there. Both kinds of messages also go to the spectators.
 */
class SinglesNetworkClient : public LogicNetworkClient {
public:
    SinglesNetworkClient();                                    // @ 0x82391D80
    ~SinglesNetworkClient() override;                          // [0] @ 0x82391F98, body @ 0x82391FE8

    bool SetState(int state) override { return SetStateBase(state); }   // [1] @ 0x823CA528
    void Update() override;                                    // [2] @ 0x823920E8
    void Reset() override;                                     // [3] @ 0x82392270
    uint32_t GetEventGroups() const override { return 0x97; }  // [4] @ 0x82392310
    bool OnEvent(const pongGameEvent& event) override;         // [5] @ 0x82392318
    int  OnMessage(void* unk, int connection, rage::netBitBuffer& buffer) override;   // [6] @ 0x82394268
    void vfn_9() override;                                     // [9] @ 0x823941D0, asks for the loading state
    bool Start(netGameLogic* logic, int state) override;       // [22] @ 0x82392070
    /** Events between the two that send and request data. [23] @ 0x82393B58 */
    virtual bool OnDataEvent(const pongGameEvent& event);

    /** Starts to use a connection. @ 0x82393E48 */
    void Connect(int connection, bool isHost);
    void AddSpectatorConnection(void* gamer);                  // @ 0x82393F10
    void ResetPeerConnection(bool sendDisconnect, bool resetOwner, bool viaForfeit);   // @ 0x82394060
    void ResetSpectatorConnections(bool viaForfeit);           // @ 0x82396308

    /** Owner of the ball: true without a hit of its own. Otherwise true with a received hit. @ 0x823941F8 */
    bool IsHitMissing() const;
    /** Stores where the players stand and sends the match data to new spectators. @ 0x82395D90 */
    void SendMatchData();
    /** Whether messages for this connection are possible: the other player or a spectator. @ 0x82399998 */
    static bool IsConnected(SinglesNetworkClient* client, int connection);

    alignas(16) int32_t           m_connection = kNoConnection;   // +0x03E0  to the other player
    pongnet::NetSpectators        m_spectators;                // +0x03E4
    NetStateSync                  m_stateSync;                 // +0x0408
    NetDataQuery                  m_dataQuery;                 // +0x0450
    alignas(16) pongnet::NetDataRequestQueue  m_dataRequests;  // +0x0690
    alignas(16) pongnet::NetSpectatorSyncList m_spectatorSyncs;   // +0x0D60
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
    void SendToSpectators(PongNetMessage& message, int flags); // those that have the match data
    void SendToPeer(PongNetMessage& message, int flags);       // if there is a connection
    /** Sends a message and calls the function when the other machine has it. */
    void SendWithAcknowledgement(PongNetMessage& message, void* onAcknowledged);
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
    void SendReplayScore(const ReplayEmoteMessage& emote);     // inlined in the original
    void EndRallyLater();
    /** Events that only spectators need. True if it is one of them. @ 0x82396828 */
    bool OnSpectatorEvent(const pongGameEvent& event);
    template <class Block>
    void AnswerDataRequest(const Block& block);                // inlined in the original
    void SendRequestedData();

    // Messages. A result is a player index or kNoPlayer.
    template <class Message>
    void UseAndRelay(rage::netBitBuffer& buffer, int flags);
    template <class Message>
    void RelayAndUseMovement(rage::netBitBuffer& buffer);
    int  OnHitData(rage::netBitBuffer& buffer);                // @ 0x82395590
    void HandleBallHitMessage(rage::netBitBuffer& buffer);     // @ 0x82395750
    int  OnSwingStarted(rage::netBitBuffer& buffer);           // @ 0x82395918
    void OnSpectatorConnectRequest(void* unk, int connection, rage::netBitBuffer& buffer);   // @ 0x82395B40
    bool CanAddSpectator(void* gamer, int connection) const;
    bool OnPlayerMessage(int32_t type, rage::netBitBuffer& buffer, int* hitPlayer);
    bool OnSyncMessage(int32_t type, int connection, rage::netBitBuffer& buffer, int* result);
    bool OnMatchMessage(int32_t type, void* unk, int connection, rage::netBitBuffer& buffer);
    void OnPlayerUpdate(rage::netBitBuffer& buffer);
    void OnServeStarted(rage::netBitBuffer& buffer);
    void OnRemoteServeReady(rage::netBitBuffer& buffer);
    void OnServeUnlock(rage::netBitBuffer& buffer);
    bool OnStateSyncRequest(int connection, rage::netBitBuffer& buffer);
    void OnDataRequest(int connection, rage::netBitBuffer& buffer);
    void OnDataSend(rage::netBitBuffer& buffer);
    void OnLoadingStateRequest(int connection);
    void OnLoadingStateResponse(rage::netBitBuffer& buffer);
    void OnLoadDataQuery();
    void OnGameEventRelay(rage::netBitBuffer& buffer);
    void OnConnectionClosed(int connection);

    void UsePendingSwing();                                    // @ 0x82395A50
    void UsePendingEmote();                                    // @ 0x82395F78
    void AddHitMessage(bool isHomePlayer, float hitTime);      // @ 0x823960C0
    void RequestLoadingState();                                // @ 0x82396598
    void StorePlayerPositions();                               // @ 0x823966F0

    // Functions for callbacks
    static void OnServeAcknowledged(SinglesNetworkClient* client);   // @ 0x823966B8
    static void OnHitAcknowledged(SinglesNetworkClient* client);     // @ 0x823966C8
    static void OnEmoteAcknowledged(SinglesNetworkClient* client);   // @ 0x823966D8
    static void GetLogicState(SinglesNetworkClient* client, int32_t* state);     // @ 0x82396690
    static void GetConnection(SinglesNetworkClient* client, int32_t* connection);   // @ 0x823966A0
};

namespace pongnet {

/** A message of the pool that goes back at the end of the scope. */
template <class Message>
class PooledMessage {
public:
    PooledMessage() : m_pMessage(Message::Allocate()) {}
    ~PooledMessage() {
        if (m_pMessage != nullptr) {
            m_pMessage->ReturnToPool();
        }
    }
    PooledMessage(const PooledMessage&) = delete;
    PooledMessage& operator=(const PooledMessage&) = delete;

    Message* operator->() const { return m_pMessage; }
    Message& operator*() const { return *m_pMessage; }

private:
    Message* m_pMessage;
};

/** Number of the player that an index of the player manager stands for, see FindPlayer. */
uint8_t NetworkIndex(int playerIndex);

/** Removes the first message of its type that waits in the clock, after using it if asked to. */
void RemovePendingReadyToServe(NetTimedMessageSortedQueue* clock, bool use);   // @ 0x823999F8

} // namespace pongnet
