/**
 * sn_state.hpp — base classes for the states of a session
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The original has these functions in each state; its linker has merged those that are equal. The
 * names of the classes are ours. The bodies need the definition of snSession.
 */
#pragma once

#include "rage/network/hsm.hpp"
#include "rage/network/sn_connection_manager.hpp"
#include "rage/network/sn_events.hpp"
#include "rage/network/sn_notify.hpp"

namespace rage {

class snSession;
class snRoot;

/** A state, or a machine, that waits for an operation of the online session. */
template <class Machine> class snOperationState : public hsmState<snSession, Machine> {
public:
    void OnExit() override { StopListening(); }   // [15] @ 0x823F27E8

protected:
    /** Calls a function when the online session has something to tell. */
    template <class T, void (T::*Method)(rlSession*, rlSession::NotifyCode, void*)> void Listen(T* object) {
        m_sessionHandler.template Bind<T, Method>(object);
        m_sessionHandler.Register(this->m_pSession->GetOnlineSession().GetNotifier());
    }
    void StopListening() {
        this->m_pSession->GetOnlineSession().GetNotifier().Remove(&m_sessionHandler);
        m_sessionHandler.m_pNotifier = nullptr;
    }

    rlSession::Notifier::NotifyHandler m_sessionHandler;   // +0x18
};

/** A state that waits for a message of another console. */
template <class Machine> class snMessageState : public hsmState<snSession, Machine> {
public:
    void OnExit() override {   // [15] @ 0x823E3588, 0x823DE408 for snHsmRequestingConfig
        this->m_pSession->GetConnections().RemoveHandler(&m_messageHandler);
    }

protected:
    template <class T, uint32_t (T::*Method)(const rlPeerDescriptor&, int, netBitBuffer&)> void Listen(T* object) {
        m_messageHandler.template Bind<T, Method>(object);
        this->m_pSession->GetConnections().AddHandler(&m_messageHandler);
    }

    snConnectionManager::MessageHandler m_messageHandler;   // +0x18
};

/** A state of the session that lets another machine do the work. */
template <class ChildMachine> class snMachineState : public hsmState<snSession, snRoot> {
public:
    bool HasChildren() const override { return true; }                  // [1] @ 0x8210CBD0
    void AddChildren() override { this->AddMachine(m_machine); }        // [5] @ 0x823E3F50
    void ResetChildren() override { this->ResetChild(m_machine); }      // [6] @ 0x823E2930
    void OnInitialEntry() override { this->GoTo(m_machine); }           // [13] @ 0x823E2690

protected:
    ChildMachine m_machine;   // +0x18
};

/** No other command is executed during such a state. */
template <class ChildMachine> class snBusyState : public snMachineState<ChildMachine> {
public:
    void OnEnter() override { this->m_pSession->BeginCommand(); }   // [14] @ 0x823E2660
    void OnExit() override { this->m_pSession->EndCommand(); }      // [15] @ 0x823E2678
};

} // namespace rage
