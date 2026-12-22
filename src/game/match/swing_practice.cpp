/**
 * swing_practice.cpp — gmLogicSwingPractice and its main menu state
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "pong_match_internal.hpp"

// ═════════════════════════════════════════════════════════════════════════════
// gmLogicSwingPractice::stateMainMenu — HSM state for swing practice main menu
//
// Vtable @ 0x820304FC. Inherits from hsmState.
// State struct layout:
//   +0x00: void** vtable
//   +0x04: void*  m_pHsmContext     — owning HSM context
//   +0x08: void*  m_pParentLogic    — owning gmLogicSwingPractice instance
// ═════════════════════════════════════════════════════════════════════════════

// External functions for stateMainMenu
extern "C" {
    void stateServeBounce_OnEnter(void* self, int param);           // @ 0x82106A60
    void gmLogicSwingPractice_OnExit(void* parentLogic);            // pongPlayer_2DF0_h @ 0x82102DF0
}

// Mutable global: swing practice fade time
extern float g_swingPracticeFadeTime;  // @ 0x825C9A28

// ─────────────────────────────────────────────────────────────────────────────
// stateMainMenu::GetName  [vtable slot 13 @ 0x82101F20] | size: 0x0C
// Returns the state name string for HSM debugging/identification.
// ─────────────────────────────────────────────────────────────────────────────
const char* stateMainMenu_GetName(void* /*self*/) { // @ 0x82101F20
    return "MainMenu";
}

// ─────────────────────────────────────────────────────────────────────────────
// stateMainMenu::onEnterState  [vtable slot 11 @ 0x821037D8] | size: 0x28
// Enters the main menu state. Retrieves the parent logic's UI page group
// (at parentLogic+148) and calls its Open method (vtable slot 4) to display
// the main menu screen overlay.
// ─────────────────────────────────────────────────────────────────────────────
void stateMainMenu_OnEnter(void* self) { // @ 0x821037D8
    void* parentLogic = *(void**)((char*)self + 8);
    void* pageGroup = *(void**)((char*)parentLogic + 148);

    if (pageGroup == nullptr) {
        return;
    }

    // Call Open on the page group sub-object at +384
    // vtable slot 4 (Open/Show)
    void* pageGroupUI = (void*)((char*)pageGroup + 384);
    void** vtable = *(void***)pageGroupUI;
    typedef void (*OpenFn)(void*);
    ((OpenFn)vtable[4])(pageGroupUI);
}

// ─────────────────────────────────────────────────────────────────────────────
// stateMainMenu::OnExit  [vtable slot 12 @ 0x82103800] | size: 0x08
// Exits the main menu state by delegating to the parent logic's exit handler.
// ─────────────────────────────────────────────────────────────────────────────
void stateMainMenu_OnExit(void* self) { // @ 0x82103800
    void* parentLogic = *(void**)((char*)self + 8);
    gmLogicSwingPractice_OnExit(parentLogic);
}

// ─────────────────────────────────────────────────────────────────────────────
// stateMainMenu::CanTransitionTo  [vtable slot 15 @ 0x82103808] | size: 0x18
// Returns true if the target state ID is 3 (the Aim state in swing practice).
// ─────────────────────────────────────────────────────────────────────────────
bool stateMainMenu_CanTransitionTo(void* /*self*/, int targetStateId) { // @ 0x82103808
    return (targetStateId == 3);
}

// ─────────────────────────────────────────────────────────────────────────────
// stateMainMenu::OnEvent  [vtable slot 16 @ 0x82103820] | size: 0x58
// Handles event 2063 (MSG_START_PRACTICE). When received, transitions the
// HSM context to state 3 (Aim) and sets the fade time to 0.5 seconds.
// ─────────────────────────────────────────────────────────────────────────────
void stateMainMenu_OnEvent(void* self, void* event) { // @ 0x82103820
    uint16_t eventType = *(uint16_t*)event;

    if (eventType != 2063) {
        return;
    }

    // Transition to Aim state (state 3)
    void* hsmContext = *(void**)((char*)self + 8);
    fsmMachine_SetNextState(hsmContext, 3);

    // Set fade time to 0.5 seconds for the transition
    g_swingPracticeFadeTime = 0.5f;
}

// ═════════════════════════════════════════════════════════════════════════════
// gmLogicSwingPractice — single-player swing practice mode  [vtable @ 0x820303F4]
//
// A state machine that also owns 11 practice modes, of which one can be
// current. The same slots 3, 6, 8 and 9 of the mode classes are used here.
// ═════════════════════════════════════════════════════════════════════════════

extern void PostGameMessagef(int messageId, int targets, const char* format, ...);  // @ 0x8225E480 (was pg_E480)
extern "C" void gmPracticeTarget_3A98_p46(void* target, int unk);           // @ 0x82113A98
extern "C" float WrapValueInRange(float value, float minimum, float maximum);   // @ 0x821129D0

extern float lbl_825CAEB8[];            // @ 0x825CAEB8  [2] is the frame time, 1/60 at start
extern void* g_pBallPredictManager;     // @ 0x8271A2F8
extern uint8_t lbl_8260637A;            // @ 0x8260637A  set by stateReturnHit: the target must be re-armed

namespace {

const int kPracticeModeCount = 11;
const float kPi = 3.14159274f;

struct PracticeTarget {
    void** m_pVtable;
    uint8_t m_unk04[0x12];
    uint8_t m_unk16;                    // +0x16
    uint8_t m_unk17;                    // +0x17
    uint8_t m_unk18[0x48];
    float m_angle;                      // +0x60  turns once a second
    uint8_t m_bStopped;                 // +0x64
};

struct SwingPracticeView {
    void** m_pVtable;
    int32_t m_stateCount;               // +0x04
    void** m_ppStates;                  // +0x08
    int32_t m_currentState;             // +0x0C  -1: none
    int32_t m_nextState;                // +0x10  -1: none
    uint8_t m_unk14[0x14];
    void* m_pModes[kPracticeModeCount]; // +0x28
    int32_t m_currentMode;              // +0x54  -1: none
    uint8_t m_bShowTarget;              // +0x58
    uint8_t m_unk59;                    // +0x59  m_unk70 is valid
    uint8_t m_unk5A[0x16];
    float m_unk70[3];                   // +0x70
    uint8_t m_unk7C[0x18];
    void* m_pUnk94;                     // +0x94
    PracticeTarget* m_pTarget;          // +0x98
    uint8_t m_bKeepMode;                // +0x9C  between messages 0x500C and 0x500D

    void* GetCurrentMode() const {
        return m_currentMode > -1 && m_currentMode < kPracticeModeCount ? m_pModes[m_currentMode] : nullptr;
    }
    void* GetCurrentState() const {
        return m_currentState != -1 ? m_ppStates[m_currentState] : nullptr;
    }
};

struct AimStateView {
    void** m_pVtable;
    void* m_pMachine;                   // +0x04
    SwingPracticeView* m_pLogic;        // +0x08
    float m_unk0C;                      // +0x0C
    uint8_t m_unk10;                    // +0x10
};

enum {
    MESSAGE_KEEP_MODE = 0x500C,
    MESSAGE_RELEASE_MODE = 0x500D,
    MESSAGE_AIM_ENTERED = 0x83C,
};

void RearmTarget(PracticeTarget* target) {
    target->m_bStopped = 0;
    target->m_unk17 = 1;
}

}  // namespace

/** gmLogicSwingPractice deleting destructor, slot 0 @ 0x82101F80 | size: 0x50. The destructor is 0x82101FD0. */
void gmLogicSwingPractice_Destructor(void* self, uint32_t flags) {
    atSingleton_Destructor(self, 0);
    if (flags & 1) {
        rage_free(self);
    }
}

/** gmLogicSwingPractice slot 10 @ 0x82102A58 | size: 0x34 */
void gmLogicSwingPractice_ResetAim(void* self) {
    SwingPracticeView* const logic = static_cast<SwingPracticeView*>(self);
    RearmTarget(logic->m_pTarget);
    logic->m_pTarget->m_unk16 = 0;
    if (!logic->m_bKeepMode) {
        logic->m_currentMode = -1;
    }
}

/** gmLogicSwingPractice slot 11 @ 0x82102A90 | size: 0xCC */
void gmLogicSwingPractice_Tick(void* self) {
    SwingPracticeView* const logic = static_cast<SwingPracticeView*>(self);
    const float frameTime = lbl_825CAEB8[2];

    PracticeTarget* const target = logic->m_pTarget;
    if (logic->m_bShowTarget && target != nullptr && !target->m_bStopped) {
        target->m_angle = WrapValueInRange(target->m_angle + frameTime * (2.0f * kPi), -kPi, kPi);
    }
    if (logic->m_pUnk94 != nullptr) {
        LocomotionStateAnim_Tick(logic->m_pUnk94);
    }
    if (void* const mode = logic->GetCurrentMode()) {
        typedef void (*UpdateMethod)(void* self, float seconds);
        reinterpret_cast<UpdateMethod>((*static_cast<void***>(mode))[6])(mode, frameTime);
    }
}

/**
 * gmLogicSwingPractice slot 13 @ 0x82102B60 | size: 0x5C
 *
 * Whether the machine may change to a state: the current state decides (its
 * slot 15); without one only state 1 is allowed.
 */
bool gmLogicSwingPractice_CanTransitionTo(void* self, int32_t stateIndex) {
    const SwingPracticeView* const logic = static_cast<SwingPracticeView*>(self);
    if (stateIndex >= logic->m_stateCount) {
        return false;
    }
    if (void* const state = logic->GetCurrentState()) {
        typedef bool (*CanTransitionMethod)(void* self, int32_t stateIndex);
        return reinterpret_cast<CanTransitionMethod>((*static_cast<void***>(state))[15])(state, stateIndex);
    }
    return stateIndex == 1;
}

/** gmLogicSwingPractice slot 15 @ 0x82102BC0 | size: 0x30 — passes on to slot 2 of the target. */
void gmLogicSwingPractice_OnChildExit(void* self) {
    const SwingPracticeView* const logic = static_cast<SwingPracticeView*>(self);
    if (logic->m_bShowTarget && logic->m_pTarget != nullptr) {
        VCALL_SLOT(logic->m_pTarget, 2);
    }
}

/** gmLogicSwingPractice slot 18 @ 0x82102BF0 | size: 0x168 */
void gmLogicSwingPractice_OnMessage(void* self, const void* message) {
    SwingPracticeView* const logic = static_cast<SwingPracticeView*>(self);
    void* const state = logic->GetCurrentState();

    switch (*static_cast<const uint16_t*>(message)) {
    case MESSAGE_KEEP_MODE:
        if (logic->GetCurrentMode() != nullptr) {
            logic->m_bKeepMode = 1;
            VCALL_SLOT(self, 3);
        }
        break;
    case MESSAGE_RELEASE_MODE:
        logic->m_bKeepMode = 0;
        break;
    default:
        if (state != nullptr && logic->m_nextState == -1) {
            VCALL_SLOT_ARG(state, 16, message);
        }
        if (void* const mode = logic->GetCurrentMode()) {
            VCALL_SLOT_ARG(mode, 8, message);
        }
        break;
    }
}

/** gmLogicSwingPractice::stateAim slot 11 @ 0x82103878 | size: 0x15C */
void gmLogicSwingPractice_stateAim_OnEnterState(void* self) {
    AimStateView* const state = static_cast<AimStateView*>(self);
    state->m_unk0C = 0.0f;
    state->m_unk10 = 0;

    game_3860(g_pBallPredictManager, 1, "gmLogicSwingPractice::stateAim::onEnterState");
    PostPageGroupMessage(MESSAGE_AIM_ENTERED, 0x40, 0, nullptr);

    SwingPracticeView* const logic = state->m_pLogic;
    if (lbl_8260637A) {
        RearmTarget(logic->m_pTarget);
        gmPracticeTarget_3A98_p46(logic->m_pTarget, 1);
        lbl_8260637A = 0;
    }

    // What the receivers of these two messages do with the values is not known.
    if (logic->m_unk59) {
        PostGameMessagef(0x1017, 1, "fff", logic->m_unk70[0], logic->m_unk70[1], logic->m_unk70[2]);
    }
    PostGameMessagef(0x29, 0x80, "ff", 1.0f, 0.0f);

    if (void* const mode = logic->GetCurrentMode()) {
        VCALL_SLOT(mode, 9);
    }
}
