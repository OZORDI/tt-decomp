/**
 * singles_match.hpp — gmLogicSinglesMatch, the rules of a match between two players
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * One state follows the other from the serve to the point, the replay and the
 * next serve. In a network game the machines wait for each other in the states
 * with "Sync" in their names. The states are in singles_match_states.hpp.
 */
#pragma once

#include <cstdint>

#include "gm_logic.hpp"

class SinglesNetworkClient;

/** gmLogicSinglesMatch — vtable @ 0x82030CC4, 0x3C bytes. */
class gmLogicSinglesMatch : public gmLogic {
public:
    enum StateIndex : int {
        kInit = 0,
        kPreMatchSync = 1,
        kPreMatch = 2,
        kPreGame = 3,
        kAnticipationCam = 4,
        kPrePreServe = 5,
        kPreServeSpectatorSync = 6,
        kPreServeSync = 7,
        kPreServe = 8,
        kServeToss = 9,
        kServeHit = 10,
        kServeBounce = 11,
        kHitNetServe = 12,
        kLet = 13,
        kAwaitServeReturnHit = 14,
        kAwaitReturnHit = 15,
        kReturnHit = 16,
        kPointScoringSync = 17,
        kPointScoringNet = 18,
        kPostPointScoringSync = 19,
        kPointScoring = 20,
        kPostPoint = 21,
        kHelpTips = 22,
        kReplayNegotiationPreSync = 23,
        kReplayNegotiation = 24,
        kReplay = 25,
        kPostPointCS = 26,
        kPostGame = 27,
        kPostPostGame = 28,
        kPostTourneyMovie = 29,
        kUnlockDialog = 30,
        kSaveDialog = 31,
        kPostMatch = 32,
        kPostTourney = 33,
        kStateCount = 34,
    };

    gmLogicSinglesMatch();                                  //      @ 0x82104630
    ~gmLogicSinglesMatch() override = default;              // [0]  @ 0x82104718
    void CreateStates(void* argument) override;                           // [8]  @ 0x82104778
    void onReset() override;                                // [10] @ 0x82105AA8
    void OnBeforeUpdate() override;                         // [11] @ 0x82105568
    void OnAfterUpdate() override;                          // [12] @ 0x821057C0
    bool onIsStateChangeOK(int state) override;             // [13] @ 0x82105AF8
    void OnMessage(const pongMessage* message) override;    // [18] @ 0x82106458
    gameLogicType GetType() const override { return GAME_LOGIC_MATCH; }     // [19] @ 0x8210CAF8
    void Release() override;                                // [20] @ 0x82106788
    bool AllowsMissSwings() const override { return true; }     // [21] @ 0x8210CBD0
    bool AllowsAbortSwings() const override { return true; }    // [22] @ 0x8210CBD0

    /** Gets the client of the network and starts it. */
    void AttachClient();                                    // @ 0x82105CA0
    /** To the new spectators, if they can still join before the serve. */
    void SendMatchDataIfPossible();                         // @ 0x82105D38

    /** Decides whose emotion the scene after the point shows. Expanded inline in postPointMgr::FinishDecisions. */
    void DecideEmote();

    int32_t m_stateAfterForfeit;            // +0x18  where AskAboutPeer goes on, which sets it
    float   m_matchTime = 0.0f;             // +0x1C  seconds since the match began
    bool    m_isInRally;                    // +0x20  not set before ResetMatch
    float   m_rallyTime = 0.0f;             // +0x24  seconds of all rallies
    float   m_tournamentTime = 0.0f;        // +0x28  the same with the matches before
    bool    m_isPostPointSkipped = false;   // +0x2C  statePostPoint ended by itself or by a player
    SinglesNetworkClient* m_pClient = nullptr;  // +0x30  null without a network
    bool    m_isPeerGone = false;           // +0x34  the match ends, see AskAboutPeer
    bool    m_isConnectionLost = false;     // +0x35  why he is gone; otherwise he has forfeited
    bool    m_reservedFlag = false;         // +0x36  purpose unknown; only cleared
    int32_t m_anticipationScene = 0;        // +0x38  sent with msgCS::kPlayCSAnticipationCam; always 0

    /** Chooses the cameras for the present server, and gives the controllers their layout for the side of the table. */
    void PrepareServe();                                    // @ 0x82105DF0

private:
    class stateBase;
    class stateCutScene;
    class stateInit;
    class statePreMatchSync;
    class statePreMatch;
    class statePreGame;
    class stateAnticipationCam;
    class statePrePreServe;
    class statePreServeSpectatorSyncState;
    class statePreServeSync;
    class statePreServe;
    class stateServeToss;
    class stateServeHit;
    class stateServeBounce;
    class stateHitNetServe;
    class stateLet;
    class stateRallyBase;
    class stateAwaitServeReturnHit;
    class stateAwaitReturnHit;
    class stateReturnHit;
    class statePointScoringSync;
    class statePointScoringNet;
    class statePostPointScoringSync;
    class statePointScoring;
    class statePostPoint;
    class stateHelpTips;
    class stateReplayNegotiationPreSync;
    class stateReplayNegotiation;
    class stateReplay;
    class statePostPointCS;
    class statePostGame;
    class statePostPostGame;
    class statePostTourneyMovie;
    class stateUnlockDialog;
    class stateSaveDialog;
    class statePostMatch;
    class statePostTourney;

    enum AnticipationPlayer { kNobody = 0, kFirstPlayer = 1, kSecondPlayer = 2 };

    /** Sets the time that is left, with the warning at two minutes. */
    void StartMatchTimer(float seconds);                    // @ 0x821053E0
    static void OnTwoMinuteWarning(void* logic);            // @ 0x82106258
    void InitTimer();                                       // @ 0x821058E0
    /** The time is over; the match ends with this point. */
    void ExpireTimer();                                     // @ 0x821062A0

    void ResetPoints();                                     // @ 0x82105860
    void ResetMatch();                                      // @ 0x82105B70

    /** The remote player has hit before this machine saw the bounces: goes through the states up to his hit. */
    void CatchUp();                                         // @ 0x821059E0
    void CountHit();                                        // @ 0x82105C18
    /** Gives the point to m_pointWinner of the score and tells what follows from it. */
    void AwardPoint();                                      // @ 0x82105EF8
    /** Which player to show before the serve. */
    AnticipationPlayer ChooseAnticipationPlayer();          // @ 0x82106318

    /** Tells the player that the other one is gone; the match is his. */
    void AskAboutPeer(int nextState);                       // @ 0x821067E0
    static void OnPeerDialogClosed(gmLogicSinglesMatch* logic);     // @ 0x82106928
};
