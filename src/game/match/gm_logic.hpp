/**
 * gm_logic.hpp — Base of the rules of a kind of match
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "game/network/pong_net_state_machine.hpp"
#include "pong_context.hpp"

/** The rules a match is played by. msgGame::kSetGameLogicType sets it. */
enum gameLogicType : int32_t {
    GAME_LOGIC_NONE = -1,
    GAME_LOGIC_MATCH = 0,       // gmLogicSinglesMatch
    GAME_LOGIC_TRAINING = 1,    // gmLogicSwingPractice
    GAME_LOGIC_SPECTATOR = 2,   // gmLogicSpectator
    GAME_LOGIC_COUNT = 3,
};

/** gmLogic — vtable @ 0x820300EC, 0x14 bytes. */
class gmLogic : public fsmMachine {
public:
    /** Slots 7 to 12 are those of the state machine, 14 on are added here. */
    class stateBase : public fsmState {
    public:
        /** Ends the scene, replay or dialog that the state shows, because the match is left. */
        virtual void Abort() {}                                         // [14]
        virtual bool CanTransitionTo(int nextState) const = 0;          // [15]
        virtual void OnMessage(const pongMessage* /*message*/) {}       // [16]
    };

    ~gmLogic() override = default;              // [0]  @ 0x82104718

    // gmLogicNode calls these from its own functions of the same names.
    virtual void Draw() {}                      // [15]
    virtual void DrawDebug() {}                 // [16]
    virtual void Abort();                       // [17] @ 0x82101EE8  passed on to the state
    virtual void OnMessage(const pongMessage* message) = 0;     // [18]
    virtual gameLogicType GetType() const = 0;  // [19]
    virtual void Release() {}                   // [20] goes on without the client of the network
    // Asked by pcrSwingMissData::TryPlan and pcrSwingAbortSet::TryPlan before they plan a swing.
    virtual bool AllowsMissSwings() const { return false; }     // [21] @ 0x8210CAF8
    virtual bool AllowsAbortSwings() const { return false; }    // [22] @ 0x8210CAF8

    stateBase* GetState() const { return static_cast<stateBase*>(GetCurrentState()); }

    bool m_isSinglesMatch = false;              // +0x14  true for a gmLogicSinglesMatch

protected:
    /**
     * Chooses the cameras: those of a match with one or two humans, on the side
     * where the human is; with two humans on that of the server. @ 0x82101C18
     */
    void SelectCameras(int server);
};

/** The logic of the running match. */
extern gmLogic* g_pGameLogic;  // @ 0x8260639C  gmLogic of the running match, may be null
/** Which of the logics it is, a gameLogicType. */
extern int32_t g_gameLogicType;  // @ 0x825C9A2C  network mode, -1 without a network
