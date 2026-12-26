/**
 * hsm.hpp — hierarchical state machine
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * States contain their child states. One state is current, and with it all of its parents are
 * active. An event goes to the current state first and then to its parents until one of them
 * handles it. The class names come from the RTTI of the original; the names of the functions are
 * ours.
 */
#pragma once

#include <cstdint>
#include <new>

#include "rage/intrusive_list.hpp"
#include "rage/rage_allocator.h"

namespace rage {

class hsmContext;
class hsmStateBase;

/** Whether a moment has come. The difference decides, because the clock starts again after 2^32 ms. */
inline bool HasCome(int moment, int now) {
    return static_cast<int>(static_cast<uint32_t>(now) - static_cast<uint32_t>(moment)) >= 0;
}

/** Something that states react to. rage::hsmEvent, vtable @ 0x82072864 */
class hsmEvent {
public:
    static constexpr int kTimeout = 0;   // type of hsmEventTimeout

    virtual ~hsmEvent() = default;             // [0] @ 0x823DD6E8
    virtual int GetType() const = 0;           // [1]
    virtual const char* GetName() const = 0;   // [2]

    ListLinks<hsmEvent> m_links;   // +0x04
};

/** Sent when the time given to hsmStateBase::SetTimeout is over. vtable @ 0x82073F64 */
class hsmEventTimeout final : public hsmEvent {
public:
    int GetType() const override { return kTimeout; }                      // [1] @ 0x8210CAF8
    const char* GetName() const override { return "hsmEventTimeout"; }   // [2] @ 0x823ED168
};

/** Events that wait for being handled, and the one that is being handled. */
class hsmEventQueue {
public:
    hsmEventQueue() = default;
    ~hsmEventQueue() {
        Clear();
        Init(nullptr);
    }

    /** Forgets the current event and the allocator; the queue must be empty. */
    void Init(sysMemAllocator* allocator) {
        m_pCurrent = nullptr;
        m_pAllocator = allocator;
    }

    /** Adds a copy of an event. False if there is no memory. One copy per type in the original. */
    template <class Event> bool Post(const Event& event) {
        void* memory = m_pAllocator->vtable->Allocate(m_pAllocator, sizeof(Event), 0);
        if (memory == nullptr) {
            return false;
        }
        m_events.PushBack(new (memory) Event(event));
        return true;
    }

    /** Deletes the previous event and returns the next one, null if there is none. @ 0x823ED188 */
    hsmEvent* Pop();
    void Clear() {
        while (Pop() != nullptr) {
        }
    }

private:
    hsmEvent* m_pCurrent = nullptr;                        // +0x00
    sysMemAllocator* m_pAllocator = nullptr;                 // +0x04
    DLListSimple<hsmEvent, &hsmEvent::m_links> m_events;   // +0x08
};

/** Membership of an active state in the list of the states that are updated each frame. */
struct hsmActiveLink {
    hsmStateBase* m_pState = nullptr;      // +0x00
    ListLinks<hsmActiveLink> m_links;      // +0x04
    uint8_t m_isUnlinked : 1 = 1;          // +0x0C  bit 7
};

/** rage::hsmStateBase, vtable @ 0x82073F1C, size 0x10 */
class hsmStateBase {
public:
    hsmStateBase() = default;
    hsmStateBase(const hsmStateBase&) = delete;
    hsmStateBase& operator=(const hsmStateBase&) = delete;

    virtual ~hsmStateBase() { hsmStateBase::Reset(); }               // [0] @ 0x823ED650
    virtual bool HasChildren() const { return false; }               // [1] @ 0x8210CAF8
    virtual const char* GetName() const { return "**NONAME**"; }   // [2] @ 0x823ED280
    /** Names of all parents and of this state, separated by dots. Returns the buffer. */
    virtual char* GetPath(char* buffer, int size) const;             // [3] @ 0x823ED290
    virtual void Reset() {                                           // [4] @ 0x823ED388
        m_pContext = nullptr;
        m_pParent = nullptr;
        m_pChild = nullptr;
    }
    virtual void AddChildren() {}                                    // [5]
    virtual void ResetChildren() {}                                  // [6]
    /** True if a transition to this state goes on to the child that was active last. */
    virtual bool ReentersChild() const { return false; }             // [7] @ 0x8210CAF8
    /** Null if the state has no Update function. */
    virtual hsmActiveLink* GetActiveLink() { return nullptr; }       // [8] @ 0x8210CAF8
    virtual void Update(int /*time*/) {}                             // [9]
    // Overloads stand in the reverse order of their slots: the original compiler laid them out that way.
    virtual hsmContext* GetContext() { return m_pContext; }          // [11] @ 0x823ED410
    virtual const hsmContext* GetContext() const { return m_pContext; }   // [10] @ 0x823ED410
    virtual void OnEvent(const hsmEvent& event, bool& isHandled);    // [12] @ 0x823ED3A0
    /** Called for the last state of a transition, after OnEnter; may start another transition. */
    virtual void OnInitialEntry() {}                                 // [13]
    virtual void OnEnter() {}                                        // [14]
    virtual void OnExit() {}                                         // [15]

    // The event that is being handled. Inlined in the original: the states ask their context for it, also
    // in OnEvent, which has it as an argument.
    const hsmEvent* GetCurrentEvent() const;
    template <class Event> bool IsEvent() const;
    bool IsTimeout() const;
    template <class Event> const Event& GetEvent() const;
    /** Sends hsmEventTimeout after a time, unless there is a transition before. @ 0x823ED4F8 */
    void SetTimeout(int milliseconds);
    /** No longer calls Update of this state. @ 0x823ED3B0 */
    void StopUpdates();
    /** Gives an event to the machine. One copy per type in the original. */
    template <class Event> void Post(const Event& event);
    /** Goes from this state, one of the current ones, to another state. Inlined in the original. */
    void GoTo(hsmStateBase& target);
    /** Does something between leaving the old and entering the new states. Inlined in the original. */
    template <class Action> void GoTo(hsmStateBase& target, Action action);

    hsmContext* m_pContext = nullptr;    // +0x04
    hsmStateBase* m_pParent = nullptr;   // +0x08
    hsmStateBase* m_pChild = nullptr;    // +0x0C  the active child, or the one that was active last
};

/** The machine that owns the tree of states. rage::hsmContext, vtable @ 0x82073F08, size 0x6C */
class hsmContext {
public:
    hsmContext();                      // @ 0x823ED570
    virtual ~hsmContext();             // [0] @ 0x823ED600, body @ 0x823ED6A8
    /** Handles the events that are waiting, then updates the active states. */
    virtual void Update(int time);     // [1] @ 0x823ED820

    /** Does not enter a state. @ 0x823ED720 */
    void Start(sysMemAllocator* allocator, hsmStateBase* root);
    void Shutdown();                                                // @ 0x823ED788
    void Dispatch(const hsmEvent* event);                           // @ 0x823EDC40
    /** The two parts of a transition. */
    void Leave(hsmStateBase* source, hsmStateBase* target);         // @ 0x823ED988
    void Enter(hsmStateBase* source, hsmStateBase* target);         // @ 0x823EDA90
    void AddActiveLink(hsmActiveLink* link);                        // @ 0x823EDD10
    void RemoveActiveLink(hsmActiveLink* link);                     // @ 0x823EDDB8
    void SetTimeout(int milliseconds);                              // inlined in 0x823ED4F8

    /** Events cannot be dispatched during a transition. */
    bool IsInTransition() const { return m_transitionDepth > 0; }
    /** The event that is being dispatched. */
    const hsmEvent* GetEvent() const { return m_pEvent; }
    /** Posts an event for the next call of Update. Inlined in the original. */
    template <class Event> bool Post(const Event& event) { return m_pQueue->Post(event); }

protected:
    /** Parent of the root state. vtable @ 0x82073F7C */
    class Top final : public hsmStateBase {
        const char* GetName() const override { return "TOP"; }   // [2] @ 0x823ED178
    };

    /** The state that contains both, and is neither of them. @ 0x823ED418 */
    static hsmStateBase* FindCommonParent(hsmStateBase* a, hsmStateBase* b);
    /** The first transition. Inlined in the original. */
    void EnterRoot() {
        Leave(nullptr, m_pRoot);
        Enter(nullptr, m_pRoot);
    }
    void EnterChild();

    hsmStateBase* m_pRoot = nullptr;                   // +0x04
    hsmStateBase* m_pCurrent = nullptr;                // +0x08
    const hsmEvent* m_pEvent = nullptr;                // +0x0C  while it is being dispatched
    hsmEventQueue m_queues[2];                         // +0x10  for two frames
    hsmEventQueue* m_pQueue = &m_queues[0];            // +0x38  the one that events are posted to
    Top m_top;                                         // +0x3C
    int32_t m_timeoutTime = 0;                         // +0x4C
    int32_t m_time = 0;                                // +0x50
    int32_t m_transitionDepth = 0;                     // +0x54
    int32_t m_initialEntryDepth = 0;                   // +0x58  0 outside of OnInitialEntry
    DLListSimple<hsmActiveLink, &hsmActiveLink::m_links> m_activeLinks;   // +0x5C
    uint8_t m_isTimeoutSet : 1 = 0;                    // +0x68  bit 7
};

inline const hsmEvent* hsmStateBase::GetCurrentEvent() const { return GetContext()->GetEvent(); }

template <class Event> bool hsmStateBase::IsEvent() const {
    return GetContext()->GetEvent()->GetType() == Event::s_type.m_id;
}

inline bool hsmStateBase::IsTimeout() const {
    return GetContext()->GetEvent()->GetType() == hsmEvent::kTimeout;
}

template <class Event> const Event& hsmStateBase::GetEvent() const {
    return *dynamic_cast<const Event*>(GetContext()->GetEvent());
}

template <class Event> void hsmStateBase::Post(const Event& event) {
    GetContext()->Post(event);
}

template <class Action> void hsmStateBase::GoTo(hsmStateBase& target, Action action) {
    hsmContext* context = GetContext();
    context->Leave(this, &target);
    action();
    context->Enter(this, &target);
}

/**
 * State of a machine that is part of a session. rage::hsmState<Session, Machine>; the machine is
 * itself such a state. The copies (vtable, deleting destructor, destructor):
 *
 *   snSession, snCreateMachine     82073BD4, 823E5FC8, 823E8DA8
 *   snSession, snJoinMachine       82073C1C, 823E6240, 823E8E10
 *   snSession, snLeaveMachine      82073C64, 823E6368, 823E8E78
 *   snSession, snArbMachine        82073CAC, 823E90F0, 823E8EE0
 *   snSession, snMigrateMachine    82073CF4, 823E66B0, 823E8F48
 *   snSession, snRoot              82073D54, 823E5190, 823E9010
 *   snSessionFinder, slfRoot       8206E70C, 823B3D30, 823B34D8
 *
 * The states without members of their own share these destructors.
 */
template <class Session, class Machine> class hsmState : public hsmStateBase {
public:
    /** Reaches the empty ResetChildren() of this class, not that of the state. */
    ~hsmState() override { hsmState::Reset(); }

    void Reset() override {   // [4] @ 0x823E8D58
        ResetChildren();
        m_pSession = nullptr;
        m_pMachine = nullptr;
        hsmStateBase::Reset();
    }

    /** Prepares the root state and all below it. Inlined in the original. */
    void InitRoot(Session* session, Machine* self) {
        m_pContext = session;
        m_pSession = session;
        m_pMachine = self;
        AddChildren();
    }

    Session* m_pSession = nullptr;   // +0x10
    Machine* m_pMachine = nullptr;   // +0x14

protected:
    /** Does nothing if AddChild() was not called. Inlined in the original. */
    static void ResetChild(hsmStateBase& child) {
        if (child.m_pParent != nullptr) {
            child.m_pParent = nullptr;
            child.Reset();
        }
    }
    void AddChild(hsmState& child) {   // @ 0x823EF850
        child.m_pContext = m_pSession;
        child.m_pSession = m_pSession;
        child.m_pMachine = m_pMachine;
        child.AddChildren();
        child.m_pParent = this;
    }

    /** Adds another machine as a child. Inlined in the original in snMachineState::AddChildren. */
    template <class ChildMachine> void AddMachine(ChildMachine& child) {
        child.m_pMachine = &child;
        child.m_pContext = m_pSession;
        child.m_pSession = m_pSession;
        child.AddChildren();
        child.m_pParent = this;
    }
};

} // namespace rage
