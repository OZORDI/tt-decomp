/**
 * pong_context.hpp — base classes of the game's screens
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Every screen is a pair: a state (what the game's state machine switches
 * between) and a context (what is updated and drawn while the screen is up).
 * The state creates the context in Init and pushes it on the context stack
 * when it is entered.
 *
 * Original hierarchy, from RTTI:
 *   rage::datBase > ctxContextSwitchable > ctxTransitionContext > ctxContext >
 *     pongContextBase
 *   rage::datBase > fsmState > shStateBase > pongStateBase
 * The intermediate classes add nothing that could be told apart, so each chain
 * is one class here.
 */
#pragma once

#include <cstdint>

namespace pongnet {
class StateMachine;
}

// ─────────────────────────────────────────────────────────────────────────────
// Contexts
// ─────────────────────────────────────────────────────────────────────────────

/** Fade or wipe a context can run while it is entered or left. */
class contextTransition {
public:
    virtual ~contextTransition();   // [0]
    virtual bool IsFinished() = 0;  // [1]
    virtual void Start() = 0;       // [2]
    virtual void Update() = 0;      // [3]
};

class pongContextBase {
public:
    enum State {
        INACTIVE = 0,
        READY = 1,      // activated, not shown
        ENTERING = 2,   // m_pEnterTransition is running
        SHOWN = 3,
        LEAVING = 4,    // m_pLeaveTransition is running
    };

    virtual ~pongContextBase() {}               // [0]
    virtual bool IsVisible() const;             // [1]  @ 0x82412DA0
    virtual void RequestState(int state);       // [2]  @ 0x82412DD0
    virtual bool ApplyRequestedState();         // [3]  @ 0x82412E50
    virtual bool Activate(void* argument = nullptr);    // [4]  @ 0x82412C18  every caller passes null
    virtual bool Deactivate();                  // [5]  @ 0x82412CA0
    virtual void ResetToReady();                // [6]  @ 0x82412F98
    virtual void Update();                      // [7]  @ 0x82412FC0
    virtual void Draw();                        // [8]  @ 0x82412D20
    virtual void DrawOverlay();                 // [9]  @ 0x82412D30 (was CallHooks19To21)
    virtual void DrawDebug();                   // [10] @ 0x82412D90 (was CallHook22)

    // Hooks for the derived contexts. Defaults do nothing (0x8240E6D0) or
    // return true (0x8210CBD0).
    virtual bool OnActivate() { return true; }      // [11]
    virtual bool OnDeactivate() { return true; }    // [12]
    virtual bool CanChangeState() { return true; }  // [13]
    virtual void OnReset() {}                       // [14]
    virtual void OnPreUpdate() {}                   // [15]
    virtual void OnUpdate() {}                      // [16]
    virtual void OnPostUpdate() {}                  // [17]
    virtual void OnDraw() {}                        // [18]
    virtual void OnPreDrawOverlay() {}              // [19]
    virtual void OnDrawOverlay() {}                 // [20]
    virtual void OnPostDrawOverlay() {}             // [21]
    virtual void OnDrawDebug() {}                   // [22]

    int32_t m_state = INACTIVE;                         // +0x04
    int32_t m_requestedState = INACTIVE;                // +0x08
    contextTransition* m_pEnterTransition = nullptr;    // +0x0C
    contextTransition* m_pLeaveTransition = nullptr;    // +0x10
};

/**
 * rage::atSingleton<ctxManager>, object at *0x8271A358  [vtable @ 0x8204EADC]
 *
 * Owns a stack of screens, of which the top one is shown, and a few overlays
 * that can appear on top of any screen.
 */
class ctxManager {
public:
    enum { kMaxOverlays = 4 };
    enum Operation : int32_t {
        OPERATION_NONE = 0,
        OPERATION_REPLACE = 1,  // m_pPendingContext takes the place of the top one
        OPERATION_PUSH = 2,
        OPERATION_POP = 3,
    };

    explicit ctxManager(int32_t capacity);  // inlined in shShell::Start
    virtual ~ctxManager();                  // [0] @ 0x82229FC0

    struct Overlay {
        bool m_bVisible = false;            // +0x00
        pongContextBase* m_pContext = nullptr;  // +0x04
    };

    Overlay m_overlays[kMaxOverlays];       // +0x04
    int32_t m_overlayCount = 0;             // +0x24
    int32_t m_capacity;                     // +0x28  of m_ppContexts
    pongContextBase** m_ppContexts;         // +0x2C
    int32_t m_top = -1;                     // +0x30  index of the top context, -1 when empty
    int32_t m_pendingOperation = OPERATION_NONE;    // +0x34  carried out by the next update
    pongContextBase* m_pPendingContext = nullptr;   // +0x38
    pongContextBase* m_pLeavingContext = nullptr;   // +0x3C  its leave transition is running

    /** Carries out the pending operation and changes the states of the contexts. @ 0x8222AB48 */
    void Update();
    void UpdateOverlays();                  // @ 0x8222AE20
    void DrawOverlays();                    // @ 0x8222AE80
    // What the shell does with all contexts; expanded inline there.
    void UpdateAll();
    void DrawContexts();

    // Changes a context's state at once, skipping its transition.
    void ShowContext(int index);            // @ 0x8222AD40
    void HideContext(int index);            // @ 0x8222ADB0

    void Push(pongContextBase* context) {
        ++m_top;
        m_ppContexts[m_top] = context;
        ShowContext(m_top);
    }
    void Pop();                             // @ 0x8222AAF8

    // What the states do instead of Push and Pop.
    void RequestPush(pongContextBase* context) {
        m_pendingOperation = OPERATION_PUSH;
        m_pPendingContext = context;
    }
    void RequestPop() { m_pendingOperation = OPERATION_POP; }

    void AddOverlay(pongContextBase* context);      // @ 0x8222AEE0  hidden at first

    // Expanded inline. Unknown overlays are ignored.
    int FindOverlay(const pongContextBase* context) const {
        for (int i = 0; i < m_overlayCount; ++i) {
            if (m_overlays[i].m_pContext == context) {
                return i;
            }
        }
        return -1;
    }
    bool IsOverlayVisible(const pongContextBase* context) const {
        const int index = FindOverlay(context);
        return index >= 0 && m_overlays[index].m_bVisible;
    }
    void SetOverlayVisible(const pongContextBase* context, bool visible) {
        const int index = FindOverlay(context);
        if (index >= 0) {
            m_overlays[index].m_bVisible = visible;
        }
    }
};

extern "C" void* g_pCtxManager;             // @ 0x8271A358  the ctxManager

inline ctxManager* GetContextManager() {
    return static_cast<ctxManager*>(g_pCtxManager);
}

// ─────────────────────────────────────────────────────────────────────────────
// Messages
// ─────────────────────────────────────────────────────────────────────────────

/** Header of a game message; the arguments follow at +4. */
struct pongMessage {
    uint16_t m_id;
};

/** Receives broadcast messages once registered. Second base class of the contexts that use it. */
class pongMessageSink {
public:
    virtual ~pongMessageSink() {}                           // [0] @ 0x822808A0
    virtual void Process(const pongMessage* message) = 0; // [1]
};

// Adds a sink to the broadcast list. Expanded inline at every site. The second
// word stored with it is 0x10 for most screens and 0x16 for the front end; what
// it selects has not been worked out.
void RegisterMessageSink(pongMessageSink* sink, uint32_t group = 0x10);
void UnregisterMessageSink(pongMessageSink* sink);  // @ 0x8225E8C0

// Copies message arguments out by format: 'i' int, 'f' float, 's' pointer to
// the string inside the message. One output pointer per letter. @ 0x8225E998
void Message_ReadArguments(const pongMessage* message, const char* format, ...);

// ─────────────────────────────────────────────────────────────────────────────
// States
// ─────────────────────────────────────────────────────────────────────────────

class pongStateBase {
public:
    virtual ~pongStateBase() {}                     // [0]
    virtual void Create(pongnet::StateMachine* machine, void* argument);   // [1]  @ 0x82222D48  stores the machine, calls slot 7
    virtual void Destroy() { onDestroy(); }         // [2]  @ 0x82222D68
    virtual void Reset() { onReset(); }             // [3]  @ 0x82222D78
    virtual void Update() { onUpdate(); }           // [4]  @ 0x82222D88
    virtual void Enter(int previousState) { onEnterState(previousState); }  // [5]  @ 0x82228BD8
    virtual void Exit(int nextState) { onExitState(nextState); }        // [6]  @ 0x82494130
    virtual void onCreate(void* argument) = 0;        // [7] (was OnCreate)
    virtual void onDestroy() = 0;                   // [8] (was OnDestroy)
    virtual void onReset() {}                       // [9]
    virtual void onUpdate() {}                      // [10]
    virtual void onEnterState(int previousState) = 0;  // [11] (was OnEnter)
    virtual void onExitState(int nextState) = 0;    // [12] (was OnExit)
    virtual const char* GetName() const = 0;        // [13]
    virtual void Init() = 0;                        // [14]  creates the context

    pongnet::StateMachine* m_pMachine = nullptr;    // +0x04  that owns the state

protected:
    // Slots 7 and 8 of the screens, which all have a context.
    static void ActivateContext(pongContextBase* context) { context->Activate(); }
    template <class Context>
    static void DestroyContext(Context*& context) {
        if (context != nullptr) {
            context->Deactivate();
            delete context;
            context = nullptr;
        }
    }
};

// Name of a state of the machine, "UNKNOWN" for an invalid index. @ 0x822228B8
const char* fsmMachine_GetStateName(void* machine, uint32_t stateIndex);

// Indices of the game's top-level states. 0x822BE268 creates them in this
// order; the numbers follow from the transitions (legals is entered from 3 and
// is itself 4, a dialog can cover 5 to 11 and 13).
enum pongGameStateIndex {
    GAME_STATE_INIT = 0,            // shInit
    GAME_STATE_END = 1,             // shEnd
    GAME_STATE_BOOT = 2,
    GAME_STATE_LOGOS = 3,
    GAME_STATE_LEGALS = 4,
    GAME_STATE_ATTRACT = 5,
    GAME_STATE_FRONTEND = 6,
    GAME_STATE_CHAR_VIEW = 7,
    GAME_STATE_LOADING = 8,
    GAME_STATE_GAME = 9,
    GAME_STATE_PAUSE = 10,
    GAME_STATE_CREDITS = 11,
    GAME_STATE_DIALOG = 12,
    GAME_STATE_TRAINING_UI = 13,
    GAME_STATE_COUNT = 14,
};
