/**
 * pong_net_message_requester.cpp — asks the members of a session for a message
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_net_message_requester.hpp"

#include "game/network/pong_live_manager.hpp"
#include "game/network/net_io_bit_buffer.hpp"
#include "game/network/pong_net_connections.hpp"
#include "game/network/pong_net_game_access.hpp"
#include "game/network/pong_net_gamer_data.hpp"
#include "game/network/pong_net_messages_match.hpp"
#include "xam/xapi.h"

extern "C" void rage_DebugLog(const char* format, ...);   // @ 0x8240E6D0 — debug print, empty in retail

using pongnet::PooledMessage;
using rage::netBitBuffer;

namespace {

constexpr int kMaxMembers = 32;

} // namespace

// ── States ──────────────────────────────────────────────────────────────────

/** Base of the three states. */
class SessionMessageRequester::stateBase : public pongnet::State {
public:
    /** 0x823C9E98 for Idle, inlined in the others */
    void OnEnter(int /*previousState*/) override {
        rage_DebugLog("SessionMessageRequester: Entering state %s", GetName());
    }
    /** @ 0x823C9ED8 */
    void OnExit(int /*nextState*/) override {
        rage_DebugLog("SessionMessageRequester: Exiting state %s", GetName());
    }
    virtual bool CanTransitionTo(int nextState) const = 0;    // [14]
};

/** Vtable @ 0x82070AFC */
class SessionMessageRequester::stateIdle final : public stateBase {
public:
    const char* GetName() const override { return "Idle"; }   // @ 0x823C9F18
    bool CanTransitionTo(int nextState) const override {      // @ 0x82103688
        return nextState == SessionMessageRequester::kRequestingMessage;
    }
};

/** Vtable @ 0x82070B44, 0x14 bytes */
class SessionMessageRequester::stateRequestingMessage final : public stateBase {
public:
    void OnReset() override { m_askedMembers = 0; }           // @ 0x823C9F28
    void OnEnter(int previousState) override;                 // @ 0x823C9F38
    const char* GetName() const override { return "RequestingMessage"; }   // @ 0x823CA0E8
    bool CanTransitionTo(int nextState) const override {      // @ 0x823CA0D0
        return nextState == SessionMessageRequester::kAwaitingMessage;
    }

    int32_t  m_session;                                       // +0x08
    int32_t  m_messageType;                                   // +0x0C
    uint32_t m_askedMembers;                                  // +0x10  one bit each

private:
    bool AskNextMember();                                     // inlined in the original
};

/** Vtable @ 0x82070B8C, 0x0C bytes */
class SessionMessageRequester::stateAwaitingMessage final : public stateBase {
public:
    void OnUpdate() override;                                 // @ 0x823CA158
    void OnEnter(int previousState) override;                 // @ 0x823CA0F8
    const char* GetName() const override { return "AwaitingMessage"; }   // @ 0x823CA1A0
    bool CanTransitionTo(int nextState) const override {      // @ 0x82103688
        return nextState == SessionMessageRequester::kRequestingMessage;
    }

private:
    uint32_t m_askAgainTime;                                  // +0x08  in ticks
};

/** Sends the request to the first member that has not been asked and can be reached. */
bool SessionMessageRequester::stateRequestingMessage::AskNextMember() {
    for (int i = 0; i < kMaxMembers; ++i) {
        if ((m_askedMembers & 1u << i) != 0 ||
            g_pLiveManager->m_sessions[m_session].m_ownPlayer == i) {
            continue;
        }
        Gamer* gamer = g_pLiveManager->GetSessionGamer(m_session, i);
        if (gamer == nullptr || !gamer->m_sessions[m_session].m_isMember) {
            continue;
        }
        rage_DebugLog("SessionMessageRequester: Sending request to %d", i);
        const PooledMessage<RequestDataMessage> message;
        message->m_messageType = m_messageType;
        if (pongnet::SendReliableMessage(pongnet::FindGamerConnection(gamer), *message)) {
            m_askedMembers |= 1u << i;
            return true;
        }
    }
    return false;
}

/** SessionMessageRequester::stateRequestingMessage::OnEnter @ 0x823C9F38 | size: 0x198 */
void SessionMessageRequester::stateRequestingMessage::OnEnter(int previousState) {
    stateBase::OnEnter(previousState);
    if (!AskNextMember()) {
        rage_DebugLog("SessionMessageRequester::stateRequestingMessage: "
                      "No peers left to query at present?");
    }
    m_pMachine->SetNextState(SessionMessageRequester::kAwaitingMessage);
}

/** SessionMessageRequester::stateAwaitingMessage::OnEnter @ 0x823CA0F8 | size: 0x60 */
void SessionMessageRequester::stateAwaitingMessage::OnEnter(int previousState) {
    constexpr uint32_t kAskAgainMs = 250;
    stateBase::OnEnter(previousState);
    rage_DebugLog("SessionMessageRequester: Waiting for response");
    m_askAgainTime = GetTickCount() + kAskAgainMs;
}

/** SessionMessageRequester::stateAwaitingMessage::OnUpdate @ 0x823CA158 | size: 0x44 */
void SessionMessageRequester::stateAwaitingMessage::OnUpdate() {
    if (GetTickCount() >= m_askAgainTime) {
        m_pMachine->SetNextState(SessionMessageRequester::kRequestingMessage);
    }
}

// ── SessionMessageRequester ─────────────────────────────────────────────────

/** SessionMessageRequester::SessionMessageRequester @ 0x823C9900 | size: 0x7C */
SessionMessageRequester::SessionMessageRequester() {
    m_messageHandler.Bind(this, &DispatchMessage);
}

/** SessionMessageRequester::CreateStates @ 0x823C9C40 | size: 0x140 */
void SessionMessageRequester::CreateStates(void* /*argument*/) {
    m_stateCount = kStateCount;
    m_pStates = new pongnet::State*[kStateCount];
    m_pStates[kIdle] = new stateIdle;
    m_pStates[kRequestingMessage] = new stateRequestingMessage;
    m_pStates[kAwaitingMessage] = new stateAwaitingMessage;
}

/**
 * SessionMessageRequester::onReset @ 0x8234A1C0 | size: 0x10
 * Forgets who asked. The linker merged it with pongCSActionCamAnim::Reset, which is the same code.
 */
void SessionMessageRequester::onReset() {
    m_callback = Callback{};
}

/** SessionMessageRequester::GetState @ 0x823C9E18 | size: 0x7C */
SessionMessageRequester::stateBase* SessionMessageRequester::GetState(int state) const {
    return IsValidState(state) ? dynamic_cast<stateBase*>(m_pStates[state]) : nullptr;
}

/** SessionMessageRequester::onIsStateChangeOK @ 0x823C9D80 | size: 0x94 */
bool SessionMessageRequester::onIsStateChangeOK(int state) {
    if (state >= 0 && state >= m_stateCount) {
        return false;
    }
    const stateBase* current = GetState(m_currentState);
    return current != nullptr ? current->CanTransitionTo(state) : state == kIdle;
}

/**
 * SessionMessageRequester::StartRequest @ 0x823C99F8 | size: 0xAC
 * Does not look at the session: the one with the spectators is asked in any case.
 */
void SessionMessageRequester::StartRequest(int32_t messageType, int /*session*/, const Callback& callback) {
    constexpr uint32_t kTimeoutMs = 5000;
    constexpr int kSpectatorSession = 1;

    rage_DebugLog("SessionMessageRequester: StartRequest called for msgId = %d", messageType);
    m_messageType = messageType;
    m_callback = callback;
    m_status = kWaiting;
    m_deadline = GetTickCount() + kTimeoutMs;
    pongnet::GetConnections()->AddHandler(&m_messageHandler);

    auto* request = dynamic_cast<stateRequestingMessage*>(m_pStates[kRequestingMessage]);
    request->m_session = kSpectatorSession;
    request->m_messageType = messageType;
    SetNextState(kRequestingMessage);
}

/** SessionMessageRequester::Finish @ 0x823C9AA8 | size: 0x70 */
void SessionMessageRequester::Finish() {
    rage_DebugLog("SessionMessageRequester: Finish()");
    pongnet::GetConnections()->RemoveHandler(&m_messageHandler);
    Reset();
}

void SessionMessageRequester::Complete(Status status, int connection, netBitBuffer* buffer) {
    m_status = status;
    if (m_callback.m_function != nullptr) {
        m_callback.m_function(m_callback.m_object, status == kReceived, connection, buffer);
    }
    Finish();
}

/** SessionMessageRequester::DispatchMessage @ 0x823C9B18 | size: 0x88 */
uint32_t SessionMessageRequester::DispatchMessage(void* object, const rage::rlPeerAddress* /*from*/,
                                                  int connection, netBitBuffer* buffer) {
    auto* requester = static_cast<SessionMessageRequester*>(object);
    if (buffer->GetHeaderValue14() != static_cast<uint32_t>(requester->m_messageType)) {
        return rage::kMessageIgnored;
    }
    requester->Complete(kReceived, connection, buffer);
    return rage::kMessageHandled;
}

/** SessionMessageRequester::Update @ 0x823C9BA0 | size: 0xA0 */
void SessionMessageRequester::Update() {
    const bool isBusy = m_currentState == kRequestingMessage || m_currentState == kAwaitingMessage;
    if (isBusy && GetTickCount() >= m_deadline) {
        Complete(kTimedOut, pongnet::kNoConnection, nullptr);
    }
    StateMachine::Update();
}
