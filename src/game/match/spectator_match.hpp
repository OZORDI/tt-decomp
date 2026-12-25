/**
 * spectator_match.hpp — gmLogicSpectator, the logic of a match that is only watched
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The two players and their machines decide about the match. This logic follows
 * them with what SpectatorNetworkClient receives and with the messages of the ball
 * on this machine. The states are in spectator_match_states.hpp.
 */
#pragma once

#include <cstdint>

#include "game/network/pong_net_message_data.hpp"
#include "gm_logic.hpp"

class SpectatorNetworkClient;

/** gmLogicSpectator — vtable @ 0x8206B8C4, 0x3C bytes. */
class gmLogicSpectator : public gmLogic {
public:
    enum StateIndex : int {
        kPreInit = 0,
        kInit = 1,
        kPreMatch = 2,
        kPreGame = 3,
        kPreGameSync = 4,
        kPreServe = 5,
        kServeToss = 6,
        kServeBounce = 7,
        kServeHit = 8,
        kAwaitReturnHit = 9,
        kReturnHit = 10,
        kScoring = 11,
        kPostPoint = 12,
        kReplay = 13,
        kPostPointCS = 14,
        kPostGame = 15,
        kMatchEnded = 16,
        kQuit = 17,
        kStateCount = 18,
    };

    // The constructor is expanded inline in gmLogicNode::Initialize.
    ~gmLogicSpectator() override = default;                 // [0]  @ 0x82104718, shared code
    void Reset() override;                                  // [3]  @ 0x8238C860
    void Update() override;                                 // [4]  @ 0x8238C1E0
    void CreateStates(void* argument) override;                           // [8]  @ 0x8238C230
    void OnBeforeUpdate() override;                         // [11] @ 0x8238C0E8
    void OnAfterUpdate() override;                          // [12] @ 0x8238C1A0
    bool onIsStateChangeOK(int state) override;             // [13] @ 0x8238C958
    void Abort() override;                                  // [17] @ 0x8238C8E8
    void OnMessage(const pongMessage* message) override;    // [18] @ 0x8238D660
    gameLogicType GetType() const override { return GAME_LOGIC_SPECTATOR; }     // [19] @ 0x8210CC08
    void Release() override { m_pClient = nullptr; }        // [20] @ 0x8238D990

    /** Gets the client of the network and starts it. */
    void AttachClient();                                    // @ 0x8238CAF0
    /** Finds out who serves from the score that has come with the match data. */
    void ChooseServer();                                    // @ 0x8238CE10
    /** ScoreMessage calls this when the time of the point has come. */
    static void OnScore(gmLogicSpectator* logic, const netScoreEvent* score);   // @ 0x8238D550

    int32_t m_forfeitWinner = -1;       // +0x18  who gets the match because the other one is gone; 0 or 1
    netScoreEvent m_score;              // +0x1C  of the last point
    SpectatorNetworkClient* m_pClient = nullptr;    // +0x2C  null when nobody sends a match any more
    float   m_matchTime = 0.0f;         // +0x30  seconds since the match began
    bool    m_isSwipeWanted = false;    // +0x34  statePostPoint has ended by itself, not because of a player

    enum Forfeit : int32_t {
        kNoForfeit = 0,
        kOpponentForfeit = 1,           // msgNet::kOpponentForfeitSpectatorMode
        kDroppedFirstWins = 2,          // msgNet::kOpponentDropSpectatorMode
        kDroppedSecondWins = 3,
    };
    int32_t m_forfeit = kNoForfeit;     // +0x38  only compared with 0

    /** Null unless the current state is one of kStateCount. Expanded inline in OnMessage and onIsStateChangeOK. */
    gmLogic::stateBase* FindState() const {
        return static_cast<uint32_t>(m_currentState) < kStateCount ? GetState() : nullptr;
    }

    static float s_postPointDelay;      // @ 0x825C2DB8  seconds that statePostPoint takes
    static bool  s_isLet;               // @ 0x82606672  the serve is repeated; nothing reads it

private:
    class stateBase;
    class statePreInit;
    class stateInit;
    class statePreMatch;
    class statePreGame;
    class statePreGameSync;
    class statePreServe;
    class stateServeToss;
    class stateServeBounce;
    class stateServeHit;
    class stateAwaitReturnHit;
    class stateReturnHit;
    class stateScoring;
    class statePostPoint;
    class stateReplay;
    class statePostPointCS;
    class statePostGame;
    class stateMatchEnded;
    class stateQuit;

    /** Whether there is a connection to the machine that sends the match. */
    bool IsConnected() const;

    /** Gives the point of m_score and tells what follows from it. */
    void AwardPoint();                                      // @ 0x8238CB80
    /** Hands m_score out to the score, the postPointMgr and so on. */
    void ApplyScore();                                      // @ 0x8238D590
    /** The time is over; the match ends with this point. */
    void ExpireTimer();                                     // @ 0x8238D430

    /** A player has hit before the bounces were seen here: goes through the states up to his hit. */
    void CatchUp(int32_t player);                           // @ 0x8238D2D0
    void CountHit();                                        // @ 0x8238D4D0
    /** Takes the count of the hits from the last one that was received. */
    void SyncRallyCount(int32_t player);                    // @ 0x8238D3B0

    /** Leaves the match because its sender cannot be reached. */
    void Quit();
    /** Tells the gamer that there is no match any more. */
    void ShowMatchExpired();                                // @ 0x8238D190
    /** Tells him that one of the players is gone. */
    void AskAboutPeer(int32_t winner);                      // @ 0x8238CF10
    static void OnPeerDialogClosed(gmLogicSpectator* logic);    // @ 0x8238D048
};
