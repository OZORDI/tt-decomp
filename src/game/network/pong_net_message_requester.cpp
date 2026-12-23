/**
 * pong_net_message_requester.cpp — asks the members of a session for a message
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_net_message_requester.hpp"

#include "game/network/net_io_bit_buffer.hpp"
#include "game/network/pong_net_connections.hpp"
#include "game/network/pong_net_game_access.hpp"
#include "game/network/pong_net_gamer_data.hpp"
#include "game/network/pong_net_messages_match.hpp"

extern "C" void nop_8240E6D0(const char* format, ...);   // @ 0x8240E6D0 — debug print, empty in retail

namespace xact {
uint32_t GetTickCountMs();                               // @ 0x82566F98
}

namespace rage {
struct snNotifier;
void SinglesNetworkClient_RegisterNotify(void* connectionManager, snNotifier* node);   // @ 0x823DA940
}
void snNotifyHandler_Unregister(void* notifyList, void* handler);   // @ 0x823B3D80

using pongnet::Field;
using pongnet::PooledMessage;
using xact::GetTickCountMs;
using rage::netBitBuffer;

namespace {

constexpr int kMaxMembers = 32;

// ── States ──────────────────────────────────────────────────────────────────

/** Base of the three states. */
class RequesterState : public pongnet::State {
public:
    /** 0x823C9E98 for Idle, inlined in the others */
    void OnEnter(int /*previousState*/) override {
        nop_8240E6D0("SessionMessageRequester: Entering state %s", GetName());
    }
    /** @ 0x823C9ED8 */
    void OnExit(int /*nextState*/) override {
        nop_8240E6D0("SessionMessageRequester: Exiting state %s", GetName());
    }
};

/** SessionMessageRequester::stateIdle — vtable @ 0x82070AFC */
class StateIdle final : public RequesterState {
public:
    const char* GetName() const override { return "Idle"; }   // @ 0x823C9F18
    bool CanTransitionTo(int nextState) const override {      // @ 0x82103688
        return nextState == SessionMessageRequester::kRequestingMessage;
    }
};

/** SessionMessageRequester::stateRequestingMessage — vtable @ 0x82070B44, 0x14 bytes */
class StateRequestingMessage final : public RequesterState {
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

/** SessionMessageRequester::stateAwaitingMessage — vtable @ 0x82070B8C, 0x0C bytes */
class StateAwaitingMessage final : public RequesterState {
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
bool StateRequestingMessage::AskNextMember() {
    constexpr int kOwnIndex = 0x1DBBC, kSessionStride = 0x94;   // in the session manager
    constexpr int kIsMember = 0x1C1, kFlagStride = 3;           // in a gamer

    void* manager = pongnet::GetSessionManager();
    for (int i = 0; i < kMaxMembers; ++i) {
        if ((m_askedMembers & 1u << i) != 0 ||
            Field<int32_t>(manager, kOwnIndex + m_session * kSessionStride) == i) {
            continue;
        }
        void* gamer = pongnet::GetSessionGamer(m_session, i);
        if (gamer == nullptr || Field<uint8_t>(gamer, kIsMember + m_session * kFlagStride) == 0) {
            continue;
        }
        nop_8240E6D0("SessionMessageRequester: Sending request to %d", i);
        const PooledMessage<RequestDataMessage> message;
        message->m_messageType = m_messageType;
        if (pongnet::SendReliableMessage(pongnet::FindGamerConnection(gamer), *message)) {
            m_askedMembers |= 1u << i;
            return true;
        }
    }
    return false;
}

/** StateRequestingMessage::OnEnter @ 0x823C9F38 | size: 0x198 */
void StateRequestingMessage::OnEnter(int previousState) {
    RequesterState::OnEnter(previousState);
    if (!AskNextMember()) {
        nop_8240E6D0("SessionMessageRequester::stateRequestingMessage: "
                     "No peers left to query at present");
    }
    m_pMachine->SetNextState(SessionMessageRequester::kAwaitingMessage);
}

/** StateAwaitingMessage::OnEnter @ 0x823CA0F8 | size: 0x60 */
void StateAwaitingMessage::OnEnter(int previousState) {
    constexpr uint32_t kAskAgainMs = 250;
    RequesterState::OnEnter(previousState);
    nop_8240E6D0("SessionMessageRequester: Waiting for response");
    m_askAgainTime = GetTickCountMs() + kAskAgainMs;
}

/** StateAwaitingMessage::OnUpdate @ 0x823CA158 | size: 0x44 */
void StateAwaitingMessage::OnUpdate() {
    if (GetTickCountMs() >= m_askAgainTime) {
        m_pMachine->SetNextState(SessionMessageRequester::kRequestingMessage);
    }
}

} // namespace

// ── SessionMessageRequester ─────────────────────────────────────────────────

/** SessionMessageRequester::SessionMessageRequester @ 0x823C9900 | size: 0x7C */
SessionMessageRequester::SessionMessageRequester() {
    m_messageHandler.m_pObject = this;
    m_messageHandler.m_pFunction = reinterpret_cast<void*>(&DispatchMessage);
}

/** SessionMessageRequester::CreateStates @ 0x823C9C40 | size: 0x140 */
void SessionMessageRequester::CreateStates() {
    m_stateCount = kStateCount;
    m_pStates = new pongnet::State*[kStateCount];
    m_pStates[kIdle] = new StateIdle;
    m_pStates[kRequestingMessage] = new StateRequestingMessage;
    m_pStates[kAwaitingMessage] = new StateAwaitingMessage;
}

/** SessionMessageRequester::GetState @ 0x823C9E18 | size: 0x7C */
pongnet::State* SessionMessageRequester::GetState(int state) const {
    return IsValidState(state) ? m_pStates[state] : nullptr;
}

/** SessionMessageRequester::onIsStateChangeOK @ 0x823C9D80 | size: 0x94 */
bool SessionMessageRequester::onIsStateChangeOK(int state) {
    if (state >= 0 && state >= m_stateCount) {
        return false;
    }
    const pongnet::State* current = GetState(m_currentState);
    return current != nullptr ? current->CanTransitionTo(state) : state == kIdle;
}

/** SessionMessageRequester::StartRequest @ 0x823C99F8 | size: 0xAC */
void SessionMessageRequester::StartRequest(int32_t messageType, const Callback& callback) {
    constexpr uint32_t kTimeoutMs = 5000;
    constexpr int kSpectatorSession = 1;

    nop_8240E6D0("SessionMessageRequester: StartRequest called for msgId = %d", messageType);
    m_messageType = messageType;
    m_callback = callback;
    m_status = kWaiting;
    m_deadline = GetTickCountMs() + kTimeoutMs;
    rage::SinglesNetworkClient_RegisterNotify(pongnet::GetConnections(),
                                              reinterpret_cast<rage::snNotifier*>(&m_messageHandler));

    auto* request = static_cast<StateRequestingMessage*>(m_pStates[kRequestingMessage]);
    request->m_session = kSpectatorSession;
    request->m_messageType = messageType;
    SetNextState(kRequestingMessage);
}

/** SessionMessageRequester::Finish @ 0x823C9AA8 | size: 0x70 */
void SessionMessageRequester::Finish() {
    constexpr int kMessageHandlers = 0x2E0;   // in the session manager
    nop_8240E6D0("SessionMessageRequester: Finish()");
    snNotifyHandler_Unregister(&Field<uint8_t>(pongnet::GetSessionManager(), kMessageHandlers),
                               &m_messageHandler);
    m_messageHandler.m_pManager = nullptr;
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
int SessionMessageRequester::DispatchMessage(SessionMessageRequester* requester, void* /*unk*/,
                                             int connection, netBitBuffer* buffer) {
    constexpr int kNotHandled = 0, kHandled = 2;
    if (buffer->GetHeaderValue14() != static_cast<uint32_t>(requester->m_messageType)) {
        return kNotHandled;
    }
    requester->Complete(kReceived, connection, buffer);
    return kHandled;
}

/** SessionMessageRequester::Update @ 0x823C9BA0 | size: 0xA0 */
void SessionMessageRequester::Update() {
    const bool isBusy = m_currentState == kRequestingMessage || m_currentState == kAwaitingMessage;
    if (isBusy && GetTickCountMs() >= m_deadline) {
        Complete(kTimedOut, pongnet::kNoConnection, nullptr);
    }
    StateMachine::Update();
}
