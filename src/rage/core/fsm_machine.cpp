/**
 * fsm_machine.cpp — entries of the state machine for code that holds an untyped pointer
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The class is pongnet::StateMachine in pong_net_state_machine.cpp. TODO: give the
 * shell and the screens that call these a pointer of that type.
 */

#include "game/network/pong_net_state_machine.hpp"

/** @ 0x82222800 */
void fsmMachine_SetNextState(void* machine, int state) {
    static_cast<pongnet::StateMachine*>(machine)->SetNextState(state);
}

/** The same for C code. */
extern "C" void fsmMachine_SetNextState_C(void* machine, int state) __asm__("_fsmMachine_SetNextState");
extern "C" void fsmMachine_SetNextState_C(void* machine, int state) {
    fsmMachine_SetNextState(machine, state);
}

/** @ 0x82222930 */
extern "C" void fsmMachine_Start(void* machine, void* argument) {
    static_cast<pongnet::StateMachine*>(machine)->pongnet::StateMachine::Start(argument);
}

/** @ 0x822229C0 */
extern "C" void fsmMachine_Stop(void* machine) {
    static_cast<pongnet::StateMachine*>(machine)->pongnet::StateMachine::Stop();
}

/** The function of the base class, for screens that override it. @ 0x82222A78 */
extern "C" void fsmMachine_Reset(void* machine) {
    static_cast<pongnet::StateMachine*>(machine)->pongnet::StateMachine::Reset();
}

/** The same for Update. @ 0x82222B20 */
extern "C" void fsmMachine_Update(void* machine) {
    static_cast<pongnet::StateMachine*>(machine)->pongnet::StateMachine::Update();
}
