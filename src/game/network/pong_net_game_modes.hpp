/**
 * pong_net_game_modes.hpp — coordinators of the kinds of network games
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A coordinator leads the members of the sessions from match to match. Which one is
 * in use depends on the kind of game. The class names come from the RTTI.
 */
#pragma once

#include <cstdint>

#include "game/match/pong_context.hpp"
#include "game/network/pong_net_client.hpp"
#include "rage/network/sn_session.hpp"

class Gamer;

class ForfeitMatchMessage;
class NextMatchMessage;
class SessionMessageRequester;
struct netGamerId;

/** Kinds of network games. The names follow from the classes of the coordinators. */
enum GameMode : int32_t {
    kNoMode = -1,
    kExhibition = 0,
    kRoundRobin = 1,
    kProxy = 2,          // until the kind of game is known, see TakeOverFromProxy
    kModeCount = 3,
};

/**
 * PongNetGameModeCoordinator — vtable @ 0x8206D48C, 0x54 bytes
 * What all kinds of games have in common.
 */
class PongNetGameModeCoordinator : public NetworkClient {
public:
    static constexpr int kSessionCount = 2;
    static constexpr int kAllGamers = -2;        // for SendLevelConfig and SendGamerUpdateTo

    /** The sessions of the match and of the spectators. */
    struct SessionEntry {
        // Values of m_state, named after what sets them.
        enum State : int32_t {
            kNone = 0,           // after a reset and after rage::snSession::kLeft
            kStateSet = 1,       // SetState, and event 0x3838 for the second session
            kFailed = 2,         // rage::snSession::kCreateFailed, rage::snSession::kJoinFailed
            kJoined = 3,         // rage::snSession::kJoined
            kStarted = 4,        // StartSession
        };

        int32_t m_state = kNone;          // +0x00
        bool    m_isListening = false;    // +0x04  the event handler was registered with the session
    };

    PongNetGameModeCoordinator();                              // @ 0x8239E328
    ~PongNetGameModeCoordinator() override;                    // [0] @ 0x8239E428, body @ 0x8239E478

    bool SetState(int state) override;                         // [1] @ 0x8239E4F0
    void Update() override;                                    // [2] @ 0x8239E8E0
    void Reset() override;                                     // [3] @ 0x8239E920
    uint32_t GetEventGroups() const override { return 1; }     // [4] @ 0x8210CBD0
    bool OnEvent(const pongMessage& event) override;         // [5] @ 0x8239E9E8
    int  OnMessage(const rage::rlPeerDescriptor* from, int connection, rage::datBitBuffer& buffer) override;   // [6] @ 0x8239ECA8

    /** Asks another member for the state of the game. */
    virtual void RequestGameModeData() {}                      // [9]
    virtual bool IsFinished() const { return false; }          // [10]
    /** The players who are left have something to play. */
    virtual bool CanContinue() const { return false; }         // [11]
    /** Whether the next match can start. */
    virtual bool IsReadyToStart() = 0;                         // [12]
    /** All players are connected and ready in the lobby. */
    virtual bool AreAllPlayersReady() const;                   // [13] @ 0x8239E6B0
    /** All players are connected and have at least this value of kGamerStep. */
    virtual bool AreAllPlayersAt(int step) const;              // [14] @ 0x8239E7D0
    virtual int  GetPlayerCount() const { return -1; }         // [15] @ 0x824FF7C8
    virtual void StartSession();                               // [16] @ 0x8239FEB0
    virtual void WriteStats() {}                               // [17]
    /** A player has quit: writes his results. */
    virtual void WriteQuitterStats(int /*player*/) {}          // [18]
    /** Sends the changed values of a gamer to everybody. False if he is not in a session. */
    virtual bool SendGamerUpdate(const netGamerId& gamer) { return SendGamerUpdateTo(gamer, kAllGamers); }   // [19] @ 0x8239E6A8
    virtual void OnNextMatch(NextMatchMessage& message);       // [20] @ 0x8239FAA8
    virtual void OnReservedAfterNextMatch() {}                 // [21] no caller found, purpose unknown
    /** A player left his match. */
    virtual void OnForfeit(ForfeitMatchMessage& message, bool isMessage);   // [22] @ 0x8239FB40
    /** A spectator left. */
    virtual void OnSpectatorForfeit(Gamer* gamer);              // [23] @ 0x8239FC30
    /** The local gamer stops watching. */
    virtual void QuitSpectating();                             // [24] @ 0x8239FCA0

    /** Continues the game of another coordinator. The result is that of SetState. @ 0x8239E590 */
    bool TakeOver(PongNetGameModeCoordinator& other);
    /** Asks the host of the session for the time of the session clock. @ 0x8239F610 */
    void RequestSessionTimeSync();
    /** Sends the level of the next match to all gamers or to one of a session. @ 0x8239F820 */
    void SendLevelConfig(int session, int gamerIndex);
    /** Connects with the opponent for the next match. @ 0x8239F8F0 */
    void StartNextMatch(bool isHost);
    /** Whether a player of the first session has quit or lost his connection. @ 0x8239FD78 */
    bool HasPlayerLeft(int index) const;
    /** Tells everybody that a gamer is ready. @ 0x8239FE00 */
    void SendGamerReady(const netGamerId& gamer);
    /** A member of a session has gone: his match is over. @ 0x8239FFC0 */
    void OnGamerLeft(void* session, Gamer* gamer);

    SessionMessageRequester* m_pRequester;                     // +0x24
    bool                     m_hasWrittenStats = false;        // +0x28
    rage::snSession::Notifier::NotifyHandler m_sessionEvents;  // +0x2C
    SessionEntry             m_sessions[kSessionCount];        // +0x44

private:
    /** What the constructor and the destructor have in common. Inlined in the original. */
    void Clear();

    /** The receiver is not used: the message goes to all members. @ 0x8239F718 */
    bool SendGamerUpdateTo(const netGamerId& gamer, int receiver);

    /** Called by the sessions. @ 0x823A8410, body @ 0x823A0120 */
    void OnSessionEvent(rage::snSession* session, rage::snSession::NotifyCode code, rage::snNotifyBase* notification);

    void OnLevelConfig(rage::datBitBuffer& buffer);            // these are inlined in the original
    void OnJoinSpectatorSession(rage::datBitBuffer& buffer);
    int  OnRequestData(int connection, rage::datBitBuffer& buffer);
    bool OnLobbyMessage(int32_t type, rage::datBitBuffer& buffer);
    bool OnTimeMessage(int32_t type, int connection, rage::datBitBuffer& buffer);
    void OnForceSessionTimeSync(int connection, rage::datBitBuffer& buffer);
    void OnSessionTimeSyncRequest(int connection, rage::datBitBuffer& buffer);
    void OnSessionTimeSync(int connection, rage::datBitBuffer& buffer);
};

/** PongNetProxyCoordinator — vtable @ 0x8206D5DC. Listens until the kind of game is known. */
class PongNetProxyCoordinator final : public PongNetGameModeCoordinator {
public:
    ~PongNetProxyCoordinator() override = default;             // [0] @ 0x823A6528

    bool IsReadyToStart() override { return false; }           // [12] @ 0x8210CAF8, like the next ones
    bool AreAllPlayersReady() const override { return false; }           // [13]
    bool AreAllPlayersAt(int /*step*/) const override { return false; } // [14]
};

/**
 * PongNetGameModeManager — vtables @ 0x8206D450 and 0x8206D47C (at +0x24)
 * Passes events and messages to the coordinator of the present kind of game.
 */
class PongNetGameModeManager : public NetworkClient, public msgMsgSink {
public:
    PongNetGameModeManager();                                  // @ 0x8239DB00
    ~PongNetGameModeManager() override;                        // [0] @ 0x8239DD80, 0x823A6588, body @ 0x8239DDD0
    bool SetState(int state) override;                         // [1] @ 0x8239DEF0
    void Update() override;                                    // [2] @ 0x8239DF30
    void Reset() override;                                     // [3] @ 0x8239DF80
    uint32_t GetEventGroups() const override { return kEventGroups; }   // [4] @ 0x8239E008
    bool OnEvent(const pongMessage& event) override;         // [5] @ 0x8239E2A0
    int  OnMessage(const rage::rlPeerDescriptor* from, int connection, rage::datBitBuffer& buffer) override;   // [6] @ 0x8239E260
    void Process(const pongMessage* message) override;         // [1] of the sink @ 0x8239E288

    /** Starts a game of this kind. `state` is a NetworkClient::State. @ 0x8239E010 */
    void Start(GameMode mode, int state);
    /** Continues a game that the proxy has followed. @ 0x8239E120 */
    void TakeOverFromProxy(GameMode mode);
    /** Ends the game. @ 0x8239E1A8 */
    void Stop();
    /** Tells the players that the countdown in the lobby is off. @ 0x8239E2C8 */
    void CancelLobbyCountdown();

    PongNetGameModeCoordinator* m_pModes[kModeCount];          // +0x28  by GameMode
    PongNetGameModeCoordinator* m_pCoordinator = nullptr;      // +0x34  the one in use
    int32_t                     m_mode = kNoMode;              // +0x38  a GameMode

private:
    static constexpr uint32_t kEventGroups = 0x82;

    /** Callback of the local gamers for their changes. @ 0x823A83E8, body @ 0x8239DF58 */
    static bool SendGamerUpdate(PongNetGameModeManager* manager, const netGamerId& gamer);
};
