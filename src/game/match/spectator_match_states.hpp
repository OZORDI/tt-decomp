/**
 * spectator_match_states.hpp — the states of gmLogicSpectator
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Only for the spectator_match*.cpp files.
 */
#pragma once

#include "game/network/pong_net_spectator_client.hpp"
#include "match_logic_common.hpp"
#include "spectator_match.hpp"

class gmLogicSpectator::stateBase : public gmLogicState {
public:
    explicit stateBase(gmLogicSpectator* pLogic) : m_pLogic(pLogic) {}

    void OnEnter(int previousState) override;       // [11] @ 0x8238D9A8
    void OnExit(int nextState) override;            // [12] @ 0x8238DA18

protected:
    /** Some states call the function of the logic, which is the same machine, directly. */
    void SetNextState(int state) { m_pMachine->SetNextState(state); }

    SpectatorNetworkClient* GetClient() const { return m_pLogic->m_pClient; }
    /** Whether a message of this class waits for its time. */
    template <class Message>
    bool IsPending() const {
        return pongnet::FindPending<Message>(GetClient()->m_queue) != nullptr;
    }
    /** The next point can begin, so what is shown after a point has to end. */
    bool IsNextServePending() const;

    gmLogicSpectator* m_pLogic;         // +0x08
};

/** Vtable @ 0x8206B92C */
class gmLogicSpectator::statePreInit final : public stateBase {
public:
    using stateBase::stateBase;
    void OnEnter(int previousState) override;                           // [11] @ 0x8238DAA8
    const char* GetName() const override { return "PreInit"; }          // [13] @ 0x82101F10
    bool CanTransitionTo(int nextState) const override {                // [15] @ 0x8238DA88
        return nextState == kInit || nextState == kQuit;
    }
};

/** Vtable @ 0x8206B97C. Waits for the machine that sends the match. */
class gmLogicSpectator::stateInit final : public stateBase {
public:
    using stateBase::stateBase;
    void OnUpdate() override;                                           // [10] @ 0x8238DBE8
    void OnEnter(int previousState) override;                           // [11] @ 0x8238DB18
    const char* GetName() const override { return "Init"; }             // [13] @ 0x823D1958
    bool CanTransitionTo(int nextState) const override {                // [15] @ 0x8238DAF0
        return nextState == kPreMatch || nextState == kPostPoint || nextState == kQuit;
    }
};

/** Vtable @ 0x8206B9CC */
class gmLogicSpectator::statePreMatch final : public stateBase {
public:
    using stateBase::stateBase;
    void OnEnter(int previousState) override;                           // [11] @ 0x8238DCC8
    const char* GetName() const override { return "PreMatch"; }         // [13] @ 0x8238DDC8
    bool CanTransitionTo(int nextState) const override {                // [15] @ 0x8238DD98
        return nextState == kPreGame || nextState == kPreGameSync || nextState == kPostPoint || nextState == kQuit;
    }
};

/** Vtable @ 0x8206BA1C */
class gmLogicSpectator::statePreGame final : public stateBase {
public:
    using stateBase::stateBase;
    void OnEnter(int previousState) override;                           // [11] @ 0x8238DDD8
    const char* GetName() const override { return "PreGame"; }          // [13] @ 0x8238DF80
    bool CanTransitionTo(int nextState) const override {                // [15] @ 0x8238DF58
        return nextState == kPreServe || nextState == kPostPoint || nextState == kQuit;
    }
};

/** Vtable @ 0x8206BA6C. Waits for the data of a match that has begun already. */
class gmLogicSpectator::statePreGameSync final : public stateBase {
public:
    using stateBase::stateBase;
    void OnUpdate() override;                                           // [10] @ 0x8238E258
    void OnEnter(int previousState) override;                           // [11] @ 0x8238DF90
    void OnExit(int nextState) override;                                // [12] @ 0x8238E118
    const char* GetName() const override { return "PreGameSync"; }      // [13] @ 0x8238E520
    void Abort() override;                                              // [14] @ 0x8238E530
    bool CanTransitionTo(int nextState) const override {                // [15] @ 0x8238E4F8
        return nextState == kPreGame || nextState == kPostPoint || nextState == kQuit;
    }

private:
    /** Asks for the match data and tells the gamer to wait. */
    void Request();

    bool m_isStatusShown = false;       // +0x0C
    bool m_wasPauseAllowed = false;     // +0x0D  gdGameData::m_bPauseAllowed from before the state
};

/** Vtable @ 0x8206BABC */
class gmLogicSpectator::statePreServe final : public stateBase {
public:
    using stateBase::stateBase;
    void OnEnter(int previousState) override;                           // [11] @ 0x8238E628
    const char* GetName() const override { return "PreServe"; }         // [13] @ 0x8238E860
    bool CanTransitionTo(int nextState) const override {                // [15] @ 0x8238E7E0
        return nextState == kServeToss || nextState == kPostPoint || nextState == kQuit;
    }
    void OnMessage(const pongMessage* message) override;                // [16] @ 0x8238E808
};

/** Vtable @ 0x8206BB0C */
class gmLogicSpectator::stateServeToss final : public stateBase {
public:
    using stateBase::stateBase;
    void OnEnter(int previousState) override;                           // [11] @ 0x8238E870
    const char* GetName() const override { return "ServeToss"; }        // [13] @ 0x82108008
    bool CanTransitionTo(int nextState) const override {                // [15] @ 0x8238E8E8
        return nextState == kServeHit || nextState == kPostPoint || nextState == kQuit;
    }
    void OnMessage(const pongMessage* message) override;                // [16] @ 0x8238E910
};

/** Vtable @ 0x8206BBAC. The serve has touched the server's side of the table. */
class gmLogicSpectator::stateServeBounce final : public stateBase {
public:
    using stateBase::stateBase;
    const char* GetName() const override { return "ServeBounce"; }      // [13] @ 0x821086A8
    bool CanTransitionTo(int nextState) const override {                // [15] @ 0x8238EC18
        return nextState == kAwaitReturnHit || nextState == kPostPoint || nextState == kQuit;
    }
    void OnMessage(const pongMessage* message) override;                // [16] @ 0x8238EC40
};

/** Vtable @ 0x8206BB5C */
class gmLogicSpectator::stateServeHit final : public stateBase {
public:
    using stateBase::stateBase;
    void OnEnter(int previousState) override;                           // [11] @ 0x8238EA90
    const char* GetName() const override { return "ServeHit"; }         // [13] @ 0x821082F8
    bool CanTransitionTo(int nextState) const override {                // [15] @ 0x8238EAE8
        return nextState == kServeBounce || nextState == kPostPoint || nextState == kQuit;
    }
    void OnMessage(const pongMessage* message) override;                // [16] @ 0x8238EB10
};

/** Vtable @ 0x8206BBFC. The ball has touched the side of the player who hits next. */
class gmLogicSpectator::stateAwaitReturnHit final : public stateBase {
public:
    using stateBase::stateBase;
    void OnEnter(int previousState) override;                           // [11] @ 0x8238EDB0
    const char* GetName() const override { return "AwaitReturnHit"; }   // [13] @ 0x82101F50
    bool CanTransitionTo(int nextState) const override {                // [15] @ 0x8238EE00
        return nextState == kReturnHit || nextState == kPostPoint || nextState == kQuit;
    }
    void OnMessage(const pongMessage* message) override;                // [16] @ 0x8238EE28
};

/** Vtable @ 0x8206BC4C. The ball flies to the other player. */
class gmLogicSpectator::stateReturnHit final : public stateBase {
public:
    using stateBase::stateBase;
    void OnEnter(int previousState) override;                           // [11] @ 0x8238EEC0
    const char* GetName() const override { return "ReturnHit"; }        // [13] @ 0x82101F60
    bool CanTransitionTo(int nextState) const override {                // [15] @ 0x8238EC18, shared code
        return nextState == kAwaitReturnHit || nextState == kPostPoint || nextState == kQuit;
    }
    void OnMessage(const pongMessage* message) override;                // [16] @ 0x8238EF00

private:
    bool m_hasHitNet = false;           // +0x0C
};

/** Vtable @ 0x8206BC9C */
class gmLogicSpectator::stateScoring final : public stateBase {
public:
    using stateBase::stateBase;
    void OnEnter(int previousState) override;                           // [11] @ 0x8238F150
    const char* GetName() const override { return "Scoring"; }          // [13] @ 0x8238F1B0
    bool CanTransitionTo(int nextState) const override {                // [15] @ 0x8238F190
        return nextState == kPostPoint || nextState == kQuit;
    }
};

/** Vtable @ 0x8206BCEC. The players walk about. */
class gmLogicSpectator::statePostPoint final : public stateBase {
public:
    using stateBase::stateBase;
    void OnUpdate() override;                                           // [10] @ 0x8238F388
    void OnEnter(int previousState) override;                           // [11] @ 0x8238F1C0
    void OnExit(int nextState) override;                                // [12] @ 0x8238F320
    const char* GetName() const override { return "PostPoint"; }        // [13] @ 0x82101F70
    bool CanTransitionTo(int nextState) const override {                // [15] @ 0x8238F460
        return nextState == kPostPointCS || nextState == kQuit;
    }
    void OnMessage(const pongMessage* message) override;                // [16] @ 0x8238F480

private:
    /** Whether the players have gone on already. */
    bool IsOver();
    void Finish(bool isSwipeWanted);                                    // @ 0x8238F558

    float m_startTime;                  // +0x0C  set by OnEnter, not by the constructor
};

/** Vtable @ 0x8206BD3C */
class gmLogicSpectator::stateReplay final : public stateBase {
public:
    using stateBase::stateBase;
    void OnUpdate() override;                                           // [10] @ 0x8238F948
    void OnEnter(int previousState) override;                           // [11] @ 0x8238F5F0
    void OnExit(int nextState) override;                                // [12] @ 0x8238F8C0
    const char* GetName() const override { return "Replay"; }           // [13] @ 0x8210B400
    bool CanTransitionTo(int nextState) const override {                // [15] @ 0x8238FB38
        return nextState == kPreServe || nextState == kPostGame || nextState == kPostPoint || nextState == kQuit;
    }
    void OnMessage(const pongMessage* message) override;                // [16] @ 0x8238FAE0

private:
    void Leave();                                                       // @ 0x8238FA20

    bool m_isReplaying;                 // +0x0C  set by OnEnter, not by the constructor
};

/** Vtable @ 0x8206BD8C. Shows how a player feels about the point. */
class gmLogicSpectator::statePostPointCS final : public stateBase {
public:
    using stateBase::stateBase;
    void OnUpdate() override;                                           // [10] @ 0x8238FD60
    void OnEnter(int previousState) override;                           // [11] @ 0x8238FB68
    void OnExit(int nextState) override { stateBase::OnExit(nextState); }   // [12] @ 0x8238FD58
    const char* GetName() const override { return "PostPointCS"; }      // [13] @ 0x8210B690
    bool CanTransitionTo(int nextState) const override {                // [15] @ 0x8238FF48
        return nextState == kPostPoint || nextState == kReplay || nextState == kQuit;
    }
    void OnMessage(const pongMessage* message) override;                // [16] @ 0x8238FEB0

private:
    /** Whether the players still decide about the replay, with everybody present. */
    bool IsMatchRunning() const;
    /** Whether a player has decided about the replay. */
    static bool IsReplayDecided();
    void LeaveIfDone();
    void Leave();                                                       // @ 0x8238FF70

    bool m_isReplayDecided = false;     // +0x0C
    bool m_isSceneOver = false;         // +0x0D
    bool m_hasLeft = false;             // +0x0E
};

/** Vtable @ 0x8206BDDC */
class gmLogicSpectator::statePostGame final : public stateBase {
public:
    using stateBase::stateBase;
    void OnUpdate() override;                                           // [10] @ 0x823900D8
    void OnEnter(int previousState) override;                           // [11] @ 0x8238FFD0
    const char* GetName() const override { return "PostGame"; }         // [13] @ 0x8210BD48
    bool CanTransitionTo(int nextState) const override {                // [15] @ 0x82390258
        return nextState == kPreGame || nextState == kMatchEnded || nextState == kQuit;
    }
    void OnMessage(const pongMessage* message) override;                // [16] @ 0x823901A0

private:
    /** Closes the score table when the players have done so. */
    void FollowPlayers();
};

/** Vtable @ 0x8206BE2C */
class gmLogicSpectator::stateMatchEnded final : public stateBase {
public:
    using stateBase::stateBase;
    void OnEnter(int previousState) override;                           // [11] @ 0x82390280
    void OnExit(int nextState) override;                                // [12] @ 0x82390378
    const char* GetName() const override { return "MatchEnded"; }       // [13] @ 0x82390448
    bool CanTransitionTo(int /*nextState*/) const override { return true; }     // [15]
    void OnMessage(const pongMessage* message) override;                // [16] @ 0x823903C8
};

/** Vtable @ 0x8206BE7C */
class gmLogicSpectator::stateQuit final : public stateBase {
public:
    using stateBase::stateBase;
    void OnUpdate() override;                                           // [10] @ 0x82390510
    void OnEnter(int previousState) override;                           // [11] @ 0x82390458
    const char* GetName() const override { return "Quit"; }             // [13] @ 0x82390588
    bool CanTransitionTo(int /*nextState*/) const override { return true; }     // [15]

private:
    bool  m_isDone = false;             // +0x0C
    float m_time = 0.0f;                // +0x10  seconds in this state
};
