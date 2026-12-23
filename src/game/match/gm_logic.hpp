/**
 * gm_logic.hpp — Base of the rules of a kind of match
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "game/network/pong_net_state_machine.hpp"
#include "pong_context.hpp"

/** gmLogic::stateBase in the original. Slots 7 to 12 are those of the state machine, 14 on are added here. */
class gmLogicState : public pongnet::State {
public:
    virtual void Draw() {}                                          // [14]
    bool CanTransitionTo(int nextState) const override = 0;         // [15]
    virtual void OnMessage(const pongMessage* /*message*/) {}       // [16]
    virtual void vfn_17() {}                                        // [17]
};

/** gmLogic — vtable @ 0x820300EC, 0x14 bytes. */
class gmLogic : public pongnet::StateMachine {
public:
    ~gmLogic() override = default;              // [0]  @ 0x82104718

    virtual void vfn_15() {}                    // [15]
    virtual void vfn_16() {}                    // [16]
    virtual void Draw();                        // [17] @ 0x82101EE8  passed on to the state
    virtual void OnMessage(const pongMessage* message) = 0;     // [18]
    virtual bool IsTraining() const = 0;        // [19] whether it is a gmLogicSwingPractice
    virtual void vfn_20() {}                    // [20]
    virtual bool vfn_21() const { return false; }   // [21] @ 0x8210CAF8
    virtual bool vfn_22() const { return false; }   // [22] @ 0x8210CAF8

    gmLogicState* GetState() const { return static_cast<gmLogicState*>(GetCurrentState()); }

protected:
    /**
     * Chooses the cameras: those of a match with one or two humans, on the side
     * where the human is; with two humans on that of the server. @ 0x82101C18
     */
    void SelectCameras(int server);
};

/** The logic of the running match. */
extern void* lbl_8260639C;                      // @ 0x8260639C
