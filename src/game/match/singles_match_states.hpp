/**
 * singles_match_states.hpp — the states of gmLogicSinglesMatch
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Only for the singles_match*.cpp files. The states 0 to 16 lead to the end of a
 * rally, 17 to 26 are about the point and 27 to 33 about the end of a game.
 */
#pragma once

#include <cstdint>

#include "game/network/pong_net_singles_client.hpp"
#include "match_logic_common.hpp"
#include "singles_match.hpp"
#include "game/data/gd_game_data.hpp"

namespace matchLogic {

/** A player on another machine has hit the ball before it was his turn here. */
inline bool IsEarlyRemotePaddle(uint16_t message, int32_t hitter) {
    return (message == msgBall::kBouncePaddleA && hitter == 1 &&
            g_pGameData->m_controlModes[0] == gdGameData::CONTROL_REMOTE) ||
           (message == msgBall::kBouncePaddleB && hitter == 0 &&
            g_pGameData->m_controlModes[1] == gdGameData::CONTROL_REMOTE);
}

inline bool IsTournament() { return g_pGameData->m_gameType == gdGameData::GAME_TOURNAMENT_1P; }
/** The local player is always the first one in a tournament. */
inline bool IsTournamentMatchWon() { return IsTournament() && GetScore()->m_games[0] > GetScore()->m_games[1]; }

}  // namespace matchLogic

// ─────────────────────────────────────────────────────────────────────────────

class gmLogicSinglesMatch::stateBase : public gmLogic::stateBase {
public:
    explicit stateBase(gmLogicSinglesMatch* pLogic) : m_pLogic(pLogic) {}

    void onEnterState(int previousState) override;  // [11] @ 0x82106A60
    void onExitState(int nextState) override;       // [12] @ 0x82106B18
    /** Asks for another state. In a network game kPointScoringSync goes before all others. */
    virtual void SetNextState(int state);           // [17] @ 0x82106BB8
    /** The other machine has declared the point. Returns the message that ended it there. */
    virtual int OnPointDeclared(const pongMessage* message);    // [18] @ 0x82107040
    /** Tells who made the point or the fault, as far as the state knows. */
    virtual void AnnouncePoint() {}                 // [19]
    /** Of the match clock; 0 without a network. @ 0x82106CB0 */
    float GetTimeInState() const { return GetClient() != nullptr ? GetFrameTime() - m_enterTime : 0.0f; }

protected:
    SinglesNetworkClient* GetClient() const { return m_pLogic->m_pClient; }
    /** The point goes to the player because of a message. Always true. @ 0x82106D18 */
    bool ScorePoint(int32_t player, uint16_t message);
    /** @ 0x82106DA0 */
    void SetPostPointDelay(uint16_t message);
    /** Brings the other machine to this state, too. */
    void Sync(int state, float extraTime) { GetClient()->SyncState(state, extraTime, GetName()); }

    gmLogicSinglesMatch* m_pLogic;      // +0x08
    float m_enterTime = -1.0f;          // +0x0C  of the match clock, with a client only
};

/** A state that shows a cut scene. */
class gmLogicSinglesMatch::stateCutScene : public stateBase {
public:
    using stateBase::stateBase;
    void Abort() override;                          // [14] @ 0x821070C0
};

/** Vtable @ 0x82030D2C */
class gmLogicSinglesMatch::stateInit final : public stateBase {
public:
    using stateBase::stateBase;
    void onEnterState(int previousState) override;                                          // [11] @ 0x82107118
    const char* GetName() const override { return "Init"; }                                 // [13] @ 0x823D1958
    bool CanTransitionTo(int nextState) const override { return nextState == kPreMatchSync; }   // [15] @ 0x82103688
};

/** Vtable @ 0x82030D84 */
class gmLogicSinglesMatch::statePreMatchSync final : public stateBase {
public:
    using stateBase::stateBase;
    void onUpdate() override;                                           // [10] @ 0x82107210
    void onEnterState(int previousState) override;                      // [11] @ 0x82107178
    const char* GetName() const override { return "PreMatchSync"; }     // [13] @ 0x82107250
    bool CanTransitionTo(int nextState) const override {                // [15] @ 0x821071F0
        return nextState == kPreMatch || nextState == kPreGame;
    }

private:
    /** The scene before the match is only shown before its first game. */
    void Continue();
};

/** Vtable @ 0x82030DDC */
class gmLogicSinglesMatch::statePreMatch final : public stateCutScene {
public:
    using stateCutScene::stateCutScene;
    void onEnterState(int previousState) override;                                          // [11] @ 0x82107260
    const char* GetName() const override { return "PreMatch"; }                             // [13] @ 0x8238DDC8
    bool CanTransitionTo(int nextState) const override { return nextState == kPreGame; }    // [15] @ 0x82103808
    void OnMessage(const pongMessage* message) override;                                    // [16] @ 0x82107378
};

/** Vtable @ 0x82030E34 */
class gmLogicSinglesMatch::statePreGame final : public stateBase {
public:
    using stateBase::stateBase;
    void onEnterState(int previousState) override;                                          // [11] @ 0x821073E8
    const char* GetName() const override { return "PreGame"; }                              // [13] @ 0x8238DF80
    bool CanTransitionTo(int nextState) const override { return nextState == kAnticipationCam; }    // [15] @ 0x821073D0
};

/** Vtable @ 0x82030E8C. Shows one of the players before he serves or returns. */
class gmLogicSinglesMatch::stateAnticipationCam final : public stateCutScene {
public:
    using stateCutScene::stateCutScene;
    void onEnterState(int previousState) override;                      // [11] @ 0x82107528
    void onExitState(int /*nextState*/) override { stateBase::onExitState(0); }  // [12] @ 0x8210B560
    const char* GetName() const override { return "AnticipationCam"; }  // [13] @ 0x82107708
    bool CanTransitionTo(int nextState) const override { return nextState == kPrePreServe; }    // [15] @ 0x821076F0
    void OnMessage(const pongMessage* message) override;                // [16] @ 0x82107660
};

/** Vtable @ 0x82030EE4, 0x14 bytes */
class gmLogicSinglesMatch::statePrePreServe final : public stateBase {
public:
    using stateBase::stateBase;
    void Reset() override;                                              // [3]  @ 0x82107718
    void onUpdate() override;                                           // [10] @ 0x82107948
    void onEnterState(int previousState) override;                      // [11] @ 0x82107768
    const char* GetName() const override { return "PrePreServe"; }      // [13] @ 0x82107A80
    bool CanTransitionTo(int nextState) const override {                // [15] @ 0x82107928
        return nextState == kPreServe || nextState == kPreServeSpectatorSync;
    }

private:
    bool m_isWaitShown = false;         // +0x10  the player has been told that the other one is late
    bool m_isFirstServe = false;        // +0x11  of a game: the other one may still watch the intro
};

/** Vtable @ 0x82030F3C. Waits until the new spectators have the match data. */
class gmLogicSinglesMatch::statePreServeSpectatorSyncState final : public stateBase {
public:
    using stateBase::stateBase;
    void onUpdate() override;                                           // [10] @ 0x82107AB8
    void onEnterState(int previousState) override { stateBase::onEnterState(previousState); }  // [11] @ 0x82107A90
    const char* GetName() const override { return "PreServeSpectatorSyncState"; }   // [13] @ 0x82107B90
    bool CanTransitionTo(int nextState) const override {                // [15] @ 0x82107A98
        return nextState == kPreServeSync || nextState == kPreServe;
    }
};

/** Vtable @ 0x82030F94 */
class gmLogicSinglesMatch::statePreServeSync final : public stateBase {
public:
    using stateBase::stateBase;
    void onUpdate() override;                                                               // [10] @ 0x82107C40
    void onEnterState(int previousState) override;                                          // [11] @ 0x82107BA0
    const char* GetName() const override { return "PreServeSync"; }                         // [13] @ 0x82107CA8
    bool CanTransitionTo(int nextState) const override { return nextState == kPreServe; }   // [15] @ 0x82107C28
};

/** Vtable @ 0x82030FEC. Lasts until the server throws the ball. */
class gmLogicSinglesMatch::statePreServe final : public stateBase {
public:
    using stateBase::stateBase;
    void onEnterState(int previousState) override;                                          // [11] @ 0x82107CD0
    const char* GetName() const override { return "PreServe"; }                             // [13] @ 0x8238E860
    bool CanTransitionTo(int nextState) const override { return nextState == kServeToss; }  // [15] @ 0x82107CB8
    void OnMessage(const pongMessage* message) override;                                    // [16] @ 0x82107D50
};

/** Vtable @ 0x82031044. The ball is in the air. */
class gmLogicSinglesMatch::stateServeToss final : public stateBase {
public:
    using stateBase::stateBase;
    void onEnterState(int previousState) override;                      // [11] @ 0x82107DC0
    const char* GetName() const override { return "ServeToss"; }        // [13] @ 0x82108008
    bool CanTransitionTo(int nextState) const override {                // [15] @ 0x82107E18
        return nextState == kServeHit || nextState == kPreServe;
    }
    void OnMessage(const pongMessage* message) override;                // [16] @ 0x82107E38
};

/** Vtable @ 0x8203109C. The ball flies to the server's own side of the table. */
class gmLogicSinglesMatch::stateServeHit final : public stateBase {
public:
    using stateBase::stateBase;
    void onEnterState(int previousState) override;                      // [11] @ 0x82108018
    void onExitState(int /*nextState*/) override { stateBase::onExitState(0); }  // [12] @ 0x8210B560
    const char* GetName() const override { return "ServeHit"; }         // [13] @ 0x821082F8
    bool CanTransitionTo(int nextState) const override {                // [15] @ 0x82108070
        return nextState == kServeBounce || nextState == kPointScoring || nextState == kPointScoringSync ||
               nextState == kPostGame;
    }
    void OnMessage(const pongMessage* message) override;                // [16] @ 0x821080A0
};

/** Vtable @ 0x820310F4. And on to the other side. */
class gmLogicSinglesMatch::stateServeBounce final : public stateBase {
public:
    using stateBase::stateBase;
    const char* GetName() const override { return "ServeBounce"; }      // [13] @ 0x821086A8
    bool CanTransitionTo(int nextState) const override {                // [15] @ 0x82108308
        return nextState == kHitNetServe || nextState == kAwaitServeReturnHit || nextState == kPointScoring ||
               nextState == kPointScoringSync || nextState == kPostGame;
    }
    void OnMessage(const pongMessage* message) override;                // [16] @ 0x82108340
};

/** Vtable @ 0x8203114C. It has touched the net and may still land on the right side. */
class gmLogicSinglesMatch::stateHitNetServe final : public stateBase {
public:
    using stateBase::stateBase;
    const char* GetName() const override { return "HitNetServe"; }      // [13] @ 0x821088F8
    bool CanTransitionTo(int nextState) const override {                // [15] @ 0x821086B8
        return nextState == kLet || nextState == kPointScoring || nextState == kPointScoringSync ||
               nextState == kPostGame;
    }
    void OnMessage(const pongMessage* message) override;                // [16] @ 0x821086E8
};

/** Vtable @ 0x820311A4. The serve is repeated. */
class gmLogicSinglesMatch::stateLet final : public stateBase {
public:
    using stateBase::stateBase;
    void onEnterState(int previousState) override;                      // [11] @ 0x82108928
    const char* GetName() const override { return "Let"; }              // [13] @ 0x82108A00
    bool CanTransitionTo(int nextState) const override {                // [15] @ 0x82108908
        return nextState == kPostPoint || nextState == kPointScoringSync;
    }
};

/**
 * The ball flies between the players, 0x14 bytes. In a network game the point is
 * declared by the machine of the player who misses the ball.
 */
class gmLogicSinglesMatch::stateRallyBase : public stateBase {
public:
    using stateBase::stateBase;
    void onUpdate() override;                                           // [10] @ 0x82108A78
    void onExitState(int nextState) override;                           // [12] @ 0x82108A10
    int OnPointDeclared(const pongMessage* message) override;           // [18] @ 0x82109090
    /** The same as AnnouncePoint, for a point that ends here. */
    virtual void AnnounceOwnPoint() {}                                  // [20]

protected:
    static constexpr uint16_t kNoMessage = 0xFFFF;

    void ForgetPoint() {
        m_pointMessage = kNoMessage;
        m_isPointDeclared = false;
    }
    /** Ends the rally if this machine is the one to decide about it and the message is a reason. @ 0x82108DD0 */
    void TryDeclarePoint(const pongMessage* message);
    /** Whether the rally is over for the player who misses; the ball has bounced on his side or not. @ 0x82108B48 */
    static bool EndsRally(const pongMessage* message, bool isFirstPlayer);
    /** Whether that depends on where the ball is. @ 0x82108C80 */
    bool NeedsBallOnOwnSide(const pongMessage* message, bool isFirstPlayer) const;

    uint16_t m_pointMessage = kNoMessage;   // +0x10  what ended the rally
    bool     m_isPointDeclared = false;     // +0x12  here, and the other machine has to be told
};

/** Vtable @ 0x820311FC. The first shot of the player who does not serve. */
class gmLogicSinglesMatch::stateAwaitServeReturnHit final : public stateRallyBase {
public:
    using stateRallyBase::stateRallyBase;
    void onEnterState(int previousState) override;                      // [11] @ 0x82109318
    const char* GetName() const override { return "AwaitServeReturnHit"; }  // [13] @ 0x82109308
    bool CanTransitionTo(int nextState) const override {                // [15] @ 0x821090A0
        return nextState == kReturnHit || nextState == kPointScoring || nextState == kPointScoringSync ||
               nextState == kPostGame;
    }
    void OnMessage(const pongMessage* message) override;                // [16] @ 0x821090D0
    void AnnouncePoint() override;                                      // [19] @ 0x821092C8  an ace
    void AnnounceOwnPoint() override { AnnouncePoint(); }               // [20] @ 0x821092C8
};

/** Vtable @ 0x8203125C. The ball has bounced on the side of the player who is next. */
class gmLogicSinglesMatch::stateAwaitReturnHit final : public stateRallyBase {
public:
    using stateRallyBase::stateRallyBase;
    void onEnterState(int previousState) override;                      // [11] @ 0x82109318
    const char* GetName() const override { return "AwaitReturnHit"; }   // [13] @ 0x82101F50
    bool CanTransitionTo(int nextState) const override {                // [15] @ 0x821090A0
        return nextState == kReturnHit || nextState == kPointScoring || nextState == kPointScoringSync ||
               nextState == kPostGame;
    }
    void OnMessage(const pongMessage* message) override;                // [16] @ 0x82109388
};

/** Vtable @ 0x820312BC. A player has hit the ball. */
class gmLogicSinglesMatch::stateReturnHit final : public stateRallyBase {
public:
    using stateRallyBase::stateRallyBase;
    void onEnterState(int previousState) override;                      // [11] @ 0x82109560
    const char* GetName() const override { return "ReturnHit"; }        // [13] @ 0x82101F60
    bool CanTransitionTo(int nextState) const override {                // [15] @ 0x821095B0
        return nextState == kAwaitReturnHit || nextState == kPointScoring || nextState == kPointScoringSync ||
               nextState == kPostGame;
    }
    void OnMessage(const pongMessage* message) override;                // [16] @ 0x821095E0
    void AnnounceOwnPoint() override;                                   // [20] @ 0x82109A10  the ball went out
};

/** Vtable @ 0x82031374. Both machines have seen the end of the rally. */
class gmLogicSinglesMatch::statePointScoringSync final : public stateBase {
public:
    using stateBase::stateBase;
    void onUpdate() override;                                           // [10] @ 0x82109B30
    void onEnterState(int previousState) override;                      // [11] @ 0x82109A58
    const char* GetName() const override { return "PointScoringSync"; } // [13] @ 0x82109B98
    bool CanTransitionTo(int nextState) const override {                // [15] @ 0x82109B10
        return nextState == kPointScoring || nextState == kPointScoringNet;
    }
    int OnPointDeclared(const pongMessage*) override { return -1; }     // [18] @ 0x824FF7C8
};

/** Vtable @ 0x82031424, 0x24 bytes. Asks the other machine who has made the point. */
class gmLogicSinglesMatch::statePointScoringNet final : public stateBase {
public:
    using stateBase::stateBase;
    void onUpdate() override;                                           // [10] @ 0x82109DA8
    void onEnterState(int previousState) override;                      // [11] @ 0x82109CB0
    const char* GetName() const override { return "PointScoringNet"; }  // [13] @ 0x82109F30
    bool CanTransitionTo(int nextState) const override {                // [15] @ 0x82109D88
        return nextState == kPostPointScoringSync || nextState == kPostPoint;
    }
    int OnPointDeclared(const pongMessage*) override { return -1; }     // [18] @ 0x824FF7C8

private:
    void AskPeer();
    /** @ 0x82109F40 */
    static void OnScoreReceived(statePointScoringNet* state, const SinglesNetworkClient::ScoreData* data);
    /** Chooses between the winners of the point here and there. @ 0x82109F68 */
    void ResolveScore();

    SinglesNetworkClient::ScoreData m_peer;     // +0x10
};

/** Vtable @ 0x8203147C */
class gmLogicSinglesMatch::statePostPointScoringSync final : public stateBase {
public:
    using stateBase::stateBase;
    void onUpdate() override;                                               // [10] @ 0x8210A150
    void onEnterState(int previousState) override;                          // [11] @ 0x8210A0F0
    const char* GetName() const override { return "PostPointScoringSync"; } // [13] @ 0x8210A1E0
    bool CanTransitionTo(int nextState) const override { return nextState == kPostPoint; }  // [15] @ 0x82109C88
    int OnPointDeclared(const pongMessage*) override { return -1; }     // [18] @ 0x824FF7C8
};

/** Vtable @ 0x820313CC. The same without a network. */
class gmLogicSinglesMatch::statePointScoring final : public stateBase {
public:
    using stateBase::stateBase;
    void onEnterState(int previousState) override;                      // [11] @ 0x82109BA8
    const char* GetName() const override { return "PointScoring"; }     // [13] @ 0x82109CA0
    bool CanTransitionTo(int nextState) const override { return nextState == kPostPoint; }  // [15] @ 0x82109C88
    int OnPointDeclared(const pongMessage*) override { return -1; }     // [18] @ 0x824FF7C8
};

/** Vtable @ 0x820314D4, 0x20 bytes. The players react to the point, and tips are shown. */
class gmLogicSinglesMatch::statePostPoint final : public stateBase {
public:
    using stateBase::stateBase;
    void onUpdate() override;                                           // [10] @ 0x8210A3C8
    void onEnterState(int previousState) override;                      // [11] @ 0x8210A1F0
    void onExitState(int /*nextState*/) override { m_canSkip = false; }  // [12] @ 0x8210A3B8
    const char* GetName() const override { return "PostPoint"; }        // [13] @ 0x82101F70
    void Abort() override;                                              // [14] @ 0x8210A518
    bool CanTransitionTo(int nextState) const override { return nextState == kPostPointCS; }    // [15] @ 0x8210A8D0
    void OnMessage(const pongMessage* message) override;                // [16] @ 0x8210A698
    int OnPointDeclared(const pongMessage*) override { return -1; }     // [18] @ 0x824FF7C8

private:
    enum EndReason : int32_t { kNotOver = 0, kSkippedOrTimeUp = 1, kGameWonShown = 2 };

    void End(EndReason reason);
    /** Shows the tips that wait, or begins to leave. @ 0x8210A558 */
    void FinishOrShowTips();

    float     m_time = 0.0f;            // +0x10  seconds since it began
    bool      m_isDecided = false;      // +0x14  both machines know which emotion and replay follow
    bool      m_isOver = false;         // +0x15
    bool      m_isLeaving = false;      // +0x16
    bool      m_areTipsShown = false;   // +0x17
    bool      m_canSkip = false;        // +0x18  the end of the players' animations is the end
    EndReason m_endReason = kNotOver;   // +0x1C
};

/** Vtable @ 0x8203131C, 0x14 bytes. After the replay: goes on with the next point at once, the tips are shown before. */
class gmLogicSinglesMatch::stateHelpTips final : public stateBase {
public:
    using stateBase::stateBase;
    void onUpdate() override;                                           // [10] @ 0x8210A930
    void onEnterState(int previousState) override;                      // [11] @ 0x8210A8E8
    void onExitState(int /*nextState*/) override {}                     // [12]
    const char* GetName() const override { return "HelpTips"; }         // [13] @ 0x8210AAE8
    void Abort() override { m_areTipsShown = false; }                   // [14] @ 0x8210AA40
    bool CanTransitionTo(int nextState) const override { return nextState == kAnticipationCam; }    // [15] @ 0x821073D0
    void OnMessage(const pongMessage* message) override;                // [16] @ 0x8210A9B0

private:
    /** Changes the server if it is time and goes on with the next point. @ 0x8210AA50 */
    void StartNextPoint();

    bool m_isDone;                      // +0x10
    bool m_areTipsShown = false;        // +0x11
};

/** Vtable @ 0x8203152C. Both machines have to agree on the replay. */
class gmLogicSinglesMatch::stateReplayNegotiationPreSync final : public stateBase {
public:
    using stateBase::stateBase;
    void onUpdate() override;                                           // [10] @ 0x8210ABB8
    void onEnterState(int previousState) override;                      // [11] @ 0x8210AAF8
    void onExitState(int nextState) override;                           // [12] @ 0x8210AB98
    const char* GetName() const override { return "ReplayNegotiationPreSync"; }     // [13] @ 0x8210AC80
    bool CanTransitionTo(int nextState) const override {                // [15] @ 0x8210AC60
        return nextState == kReplay || nextState == kReplayNegotiation;
    }
    int OnPointDeclared(const pongMessage*) override { return -1; }     // [18] @ 0x824FF7C8
};

/** Vtable @ 0x82031584, 0x18 bytes. The player who has asked first controls the replay. */
class gmLogicSinglesMatch::stateReplayNegotiation final : public stateBase {
public:
    using stateBase::stateBase;
    void onUpdate() override;                                           // [10] @ 0x8210AD70
    void onEnterState(int previousState) override;                      // [11] @ 0x8210AC90
    void onExitState(int nextState) override;                           // [12] @ 0x8210AD58
    const char* GetName() const override { return "ReplayNegotiation"; }    // [13] @ 0x8210AF48
    bool CanTransitionTo(int nextState) const override { return nextState == kReplay; }     // [15] @ 0x8210AF30
    int OnPointDeclared(const pongMessage*) override { return -1; }     // [18] @ 0x824FF7C8

private:
    void AskPeer();
    /** @ 0x8210AF58 */
    static void OnReplayReceived(stateReplayNegotiation* state, const SinglesNetworkClient::ReplayData* data);

    SinglesNetworkClient::ReplayData m_peer;    // +0x10
};

/** Vtable @ 0x820315DC, 0x14 bytes */
class gmLogicSinglesMatch::stateReplay final : public stateBase {
public:
    using stateBase::stateBase;
    void onUpdate() override;                                           // [10] @ 0x8210B170
    void onEnterState(int previousState) override;                      // [11] @ 0x8210AFD0
    void onExitState(int nextState) override;                           // [12] @ 0x8210B138
    const char* GetName() const override { return "Replay"; }           // [13] @ 0x8210B400
    void Abort() override;                                              // [14] @ 0x8210AF70
    bool CanTransitionTo(int nextState) const override {                // [15] @ 0x8210B3E0
        return nextState == kHelpTips || nextState == kPostGame;
    }
    void OnMessage(const pongMessage* message) override;                // [16] @ 0x8210B398
    int OnPointDeclared(const pongMessage*) override { return -1; }     // [18] @ 0x824FF7C8

private:
    void StartTransition();
    void Leave();                       // @ 0x8210B320

    bool m_isReplaying = false;         // +0x10
    bool m_isTransitionStarted;         // +0x11
    bool m_isTrimRequested;             // +0x12
    bool m_isSkipRequested;             // +0x13
};

/** Vtable @ 0x82031634, 0x14 bytes. The winner or the loser of the point shows an emotion. */
class gmLogicSinglesMatch::statePostPointCS final : public stateCutScene {
public:
    using stateCutScene::stateCutScene;
    void onReset() override { m_lastPlayer = kNobodyShown; }            // [9]  @ 0x8210B410
    void onEnterState(int previousState) override;                      // [11] @ 0x8210B420
    void onExitState(int /*nextState*/) override { stateBase::onExitState(0); }  // [12] @ 0x8210B560
    const char* GetName() const override { return "PostPointCS"; }      // [13] @ 0x8210B690
    bool CanTransitionTo(int nextState) const override {                // [15] @ 0x8210B670
        return nextState == kReplay || nextState == kReplayNegotiationPreSync;
    }
    void OnMessage(const pongMessage* message) override;                // [16] @ 0x8210B568
    int OnPointDeclared(const pongMessage*) override { return -1; }     // [18] @ 0x824FF7C8

    /** Decides who shows an emotion, if anybody. The result is that of postPointMgr. @ 0x8210B6A0 */
    const postPointDecision* DecideEmote();

private:
    static constexpr int32_t kNobodyShown = -1;

    void Leave();                       // @ 0x8210B8F8

    int32_t m_lastPlayer = kNobodyShown;    // +0x10  whom the scene shows
};

/** Vtable @ 0x8203168C, 0x14 bytes. The end of a game, with the results and what has been unlocked. */
class gmLogicSinglesMatch::statePostGame final : public stateBase {
public:
    using stateBase::stateBase;
    void onUpdate() override;                                           // [10] @ 0x8210BBD8
    void onEnterState(int previousState) override;                      // [11] @ 0x8210B988
    const char* GetName() const override { return "PostGame"; }         // [13] @ 0x8210BD48
    void Abort() override;                                              // [14] @ 0x8210BE90
    bool CanTransitionTo(int nextState) const override {                // [15] @ 0x8210BD20
        return nextState == kUnlockDialog || nextState == kPostPostGame || nextState == kPostTourneyMovie;
    }
    void OnMessage(const pongMessage* message) override;                // [16] @ 0x8210BC70
    int OnPointDeclared(const pongMessage*) override { return -1; }     // [18] @ 0x824FF7C8

private:
    static void SaveTournament();
    static void SaveProfiles();
    void Leave();                       // @ 0x8210BD58

    bool m_isUnlockShown;               // +0x10
    bool m_isFinished;                  // +0x11  the results are not shown any more
};

/** Vtable @ 0x820316E4. The next game begins. */
class gmLogicSinglesMatch::statePostPostGame final : public stateBase {
public:
    using stateBase::stateBase;
    void onUpdate() override;                                           // [10] @ 0x8210BF98
    void onEnterState(int previousState) override;                      // [11] @ 0x8210BED8
    const char* GetName() const override { return "PostPostGame"; }     // [13] @ 0x8210C038
    bool CanTransitionTo(int nextState) const override {                // [15] @ 0x8210C000
        return nextState == kPreGame || (nextState == kUnlockDialog && m_pLogic->m_isPeerGone);
    }
    int OnPointDeclared(const pongMessage*) override { return -1; }     // [18] @ 0x824FF7C8
};

/** Vtable @ 0x8203173C */
class gmLogicSinglesMatch::statePostTourneyMovie final : public stateBase {
public:
    using stateBase::stateBase;
    void onEnterState(int previousState) override;                      // [11] @ 0x8210C048
    const char* GetName() const override { return "PostTourneyMovie"; } // [13] @ 0x8210C140
    bool CanTransitionTo(int nextState) const override { return nextState == kUnlockDialog; }   // [15] @ 0x8210C128
    void OnMessage(const pongMessage* message) override;                // [16] @ 0x8210C0A0
    int OnPointDeclared(const pongMessage*) override { return -1; }     // [18] @ 0x824FF7C8
};

/** Vtable @ 0x82031794, 0x18 bytes. Goes on at once: the rest is left from a time when it showed something. */
class gmLogicSinglesMatch::stateUnlockDialog final : public stateBase {
public:
    using stateBase::stateBase;
    void onUpdate() override;                                           // [10] @ 0x8210C198
    void onEnterState(int previousState) override;                      // [11] @ 0x8210C150
    const char* GetName() const override { return "UnlockDialog"; }     // [13] @ 0x8210C290
    bool CanTransitionTo(int nextState) const override { return nextState == kSaveDialog; }     // [15] @ 0x8210C278
    int OnPointDeclared(const pongMessage*) override { return -1; }     // [18] @ 0x824FF7C8

private:
    enum Step : int32_t { kWaitForGame = 1, kShown = 2 };

    // Nothing sets the two.
    bool m_isUsed;                      // +0x10
    Step m_step;                        // +0x14
};

/** Vtable @ 0x820317EC */
class gmLogicSinglesMatch::stateSaveDialog final : public stateBase {
public:
    using stateBase::stateBase;
    void onUpdate() override;                                                               // [10] @ 0x8210C2E8
    void onEnterState(int previousState) override;                                          // [11] @ 0x8210C2A0
    const char* GetName() const override { return "SaveDialog"; }                           // [13] @ 0x8210C358
    bool CanTransitionTo(int nextState) const override { return nextState == kPostMatch; }  // [15] @ 0x8210C340
    int OnPointDeclared(const pongMessage*) override { return -1; }     // [18] @ 0x824FF7C8
};

/** Vtable @ 0x82031844, 0x14 bytes. The results of the match. */
class gmLogicSinglesMatch::statePostMatch final : public stateCutScene {
public:
    using stateCutScene::stateCutScene;
    void onUpdate() override;                                                               // [10] @ 0x8210C530
    void onEnterState(int previousState) override;                                          // [11] @ 0x8210C368
    const char* GetName() const override { return "PostMatch"; }                            // [13] @ 0x8210C5A0
    bool CanTransitionTo(int nextState) const override { return nextState == kPostTourney; }    // [15] @ 0x8210C588
    void OnMessage(const pongMessage* message) override;                                    // [16] @ 0x8210C558
    int OnPointDeclared(const pongMessage*) override { return -1; }     // [18] @ 0x824FF7C8

private:
    void StartLeaving();                // @ 0x8210C738
    void Leave();                       // @ 0x8210C5B0

    bool m_isFinished = false;          // +0x10  the results are not shown any more
    bool m_isLeaving = false;           // +0x11
};

/** Vtable @ 0x8203189C, 0x1C bytes. The movie fades out, and the game leaves the match. */
class gmLogicSinglesMatch::statePostTourney final : public stateBase {
public:
    using stateBase::stateBase;
    void onUpdate() override;                                           // [10] @ 0x8210C8F8
    void onEnterState(int previousState) override;                      // [11] @ 0x8210C870
    const char* GetName() const override { return "PostTourney"; }      // [13] @ 0x8210CB00
    void Abort() override;                                              // [14] @ 0x8210CAE0
    bool CanTransitionTo(int /*nextState*/) const override { return false; }    // [15] @ 0x8210CAF8
    void OnMessage(const pongMessage* message) override;                // [16] @ 0x8210CAA8
    int OnPointDeclared(const pongMessage*) override { return -1; }     // [18] @ 0x824FF7C8

private:
    void Finish();                      // @ 0x8210CB10

    float m_time = 0.0f;                // +0x10
    float m_duration = 0.0f;            // +0x14
    bool  m_isDialogShown = false;      // +0x18  about what has been unlocked
    bool  m_isFinished = false;         // +0x19
};
