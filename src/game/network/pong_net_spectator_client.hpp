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
#include "game/network/pong_net_spectators.hpp"
#include "game/network/pong_net_state_machine.hpp"

/** Exchange of the match data with the machine that sends the match. */
struct netMatchDataSync {
    enum State : int32_t {
        kNone = 0,
        kRequested = 1,    // MatchDataSyncMessage was sent
        kReceived = 2,     // the messages of the match can be used
        kResetting = 3,    // only inside of Connect and ResetPeerConnection
    };

    void Reset(State state) {
        m_requestTime = FLT_MAX;
        m_acknowledgeTime = FLT_MAX;
        m_state = state;
    }

    State m_state = kNone;               // +0x00
    float m_requestTime = FLT_MAX;       // +0x04
    float m_acknowledgeTime = FLT_MAX;   // +0x08
};

/** Where a player stands. SinglesNetworkClient::StorePlayerPositions fills two of them. */
struct netPlayerPlace {
    float   m_x;           // +0x00
    float   m_z;           // +0x04
    int32_t m_playMode;    // +0x08
};

/**
 * SpectatorNetworkClient — vtable @ 0x82070D14, 0x11C0 bytes
 *
 * Gets the messages of a match from a player or from another spectator and passes
 * them on to its own spectators. They are used later than they arrive, see m_delay.
 */
class SpectatorNetworkClient : public LogicNetworkClient {
public:
    SpectatorNetworkClient();                                  // @ 0x823CA2A0
    ~SpectatorNetworkClient() override;                        // [0] @ 0x823CA408, body @ 0x823CA458

    bool SetState(int state) override { return SetStateBase(state); }   // [1] @ 0x823CA528
    void Update() override;                                    // [2] @ 0x823CA530
    void Reset() override;                                     // [3] @ 0x823CA5E8
    uint32_t GetEventGroups() const override { return 0x80; }  // [4] @ 0x823CA628
    bool OnEvent(const pongGameEvent& event) override;         // [5] @ 0x823CA630
    int  OnMessage(const rage::rlPeerDescriptor* from, int connection, rage::datBitBuffer& buffer) override;   // [6] @ 0x823CAA48
    void OnMatchTimeSync(rage::datBitBuffer& buffer, int connection) override;        // [7] @ 0x823CC3C8
    /** Connects the client with the running match and gives it a state. NetStateSync and NetDataQuery start again. */
    virtual bool Start(gmLogic* logic, int state);             // [22] @ 0x823CA4C8

    /** Starts to watch over a connection. @ 0x823CC2C8 */
    void Connect(int connection);
    /** Forgets the machine that sends the match, and the spectators if asked to. @ 0x823CCCD8 */
    void ResetPeerConnection(bool dropSpectators, bool viaForfeit);
    /** Asks for the match data, which arrives in OnMatchData. @ 0x823CC620 */
    void RequestMatchData();
    /** Puts the players where they stand according to the match data. @ 0x823CC818 */
    void PlacePlayers();

    void RemovePendingSkipReplay();                            // @ 0x823CCB20
    void RemovePendingPostPointExit();                         // @ 0x823CCB88
    void RemovePendingEnteringReplay();                        // @ 0x823CCBF0
    /** Closes the score table as the players have done. The message is there. @ 0x823CCC58 */
    void UsePendingExitPostGame();
    void ForgetMatchData();                                    // inlined in the original

    /** Whether messages for this connection are possible. @ 0x823CE798 */
    static bool IsConnected(SpectatorNetworkClient* client, int connection);

    alignas(16) int32_t m_connection = kNoConnection;   // +0x03E0  to the machine that sends the match
    bool        m_isSpectating = false;           // +0x03E4
    NetSpectators<2> m_spectators;       // +0x03E8
    uint8_t     m_reservedAfterSpectators[0x168] = {};  // +0x03FC  only cleared, purpose unknown
    int32_t     m_reservedBeforeDelay = 0;  // +0x0564  only cleared, purpose unknown
    float       m_delay = 0.0f;                   // +0x0568  seconds added to the time of the messages
    bool        m_hasDelay = false;               // +0x056C
    FloatAverager<10> m_delays;                   // +0x0570
    NetDataQuery      m_dataQuery;                // +0x05E4
    alignas(16) NetDataRequestQueue m_dataRequests;   // +0x0830
    int32_t      m_matchDataKind = 0;             // +0x0F00  m_kind of the message, 2 with data for PlacePlayers
    netDataBlock m_matchData;                     // +0x0F04
    const netPlayerPlace* m_pPlaces = nullptr;    // +0x1104  two of them, in m_matchData
    int32_t      m_matchState = -1;               // +0x1108  state of the logic of the other machine
    NetTimedMessageSortedQueue m_queue;  // +0x110C  replays and other messages for later
    alignas(8) netGamerId m_gamers[2];            // +0x1170  the players of the match
    netCallback  m_onLoadData;                    // +0x11A0  gets the netMatchSetup of the answer
    bool         m_isLoadDataQueried = false;     // +0x11B0
    bool         m_isMatchDataMissing = false;    // +0x11B1  true while the match data is missing
    netMatchDataSync m_matchDataSync;             // +0x11B4

private:
    /**
     * SpectatorNetworkClient::SendToSpectators<UserRequestReplayMessage> @ 0x823CDE70 | size: 0xD0
     *
     * Sends to the spectators that have the match data. The other copies that are not inlined:
     *   0x823CE360  SpectatorQuitMessage        0x823CE4A8  InternalMessageRelay
     */
    template <class Message>
    void SendToSpectators(Message& message, int flags);
    bool IsMatchRunning() const;                               // inlined in the original
    bool CanUseData(int connection) const;                     // inlined in the original
    bool CanUsePlay(int connection) const;                     // inlined in the original

    // Messages. All parts of OnMessage, some are functions in the original.
    template <class Message>
    Message* ReceiveDelayed(rage::datBitBuffer& buffer);
    template <class Message>
    void RelayDelayed(rage::datBitBuffer& buffer, bool /*alwaysTrue*/, int flags);
    template <class Message>
    void RelayAndKeep(rage::datBitBuffer& buffer, bool /*alwaysTrue*/, int flags);
    bool OnPlayMessage(int32_t type, int connection, rage::datBitBuffer& buffer);
    bool OnReplayMessage(int32_t type, int connection, rage::datBitBuffer& buffer);
    bool OnDataMessage(int32_t type, int connection, rage::datBitBuffer& buffer);
    bool OnConnectionMessage(int32_t type, int connection, rage::datBitBuffer& buffer);
    void OnPlayerUpdate(rage::datBitBuffer& buffer);
    void OnServeUnlock(rage::datBitBuffer& buffer);
    void OnSwingStarted(rage::datBitBuffer& buffer);
    void OnJunkSwingStarted(rage::datBitBuffer& buffer);
    void OnScore(rage::datBitBuffer& buffer);
    void OnDataRequest(int connection, rage::datBitBuffer& buffer);
    void OnMatchData(rage::datBitBuffer& buffer);              // @ 0x823CC710
    void OnSpectatorQuit(int connection, rage::datBitBuffer& buffer);
    void OnConnectionClosed(int connection);
    void LogReceived(const char* format) const;

    void SendDataRequest(int32_t dataId);                      // part of OnEvent
    void Leave();                                              // part of OnEvent
    static void OnMatchDataRequestAcknowledged(SpectatorNetworkClient* client);   // @ 0x823CCEF8
};

template <class Message>
void SpectatorNetworkClient::SendToSpectators(Message& message, int flags) {
    for (int i = 0; i < m_spectators.m_count; ++i) {
        Gamer* const gamer = m_spectators.m_entries[i].m_pGamer;
        if (m_spectators.IsReady(GetGamerConnection(gamer))) {
            Send(GetGamerConnection(gamer), message, flags);
        }
    }
}
