/**
 * pong_net_state_machine.cpp — the two state machines of the network game
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_net_state_machine.hpp"

#include "game/network/pong_net_game_access.hpp"

extern "C" void nop_8240E6D0(const char* format, ...);   // @ 0x8240E6D0 — debug print, empty in retail

namespace pongnet {

// ─────────────────────────────────────────────────────────────────────────────
// State, StateMachine
// ─────────────────────────────────────────────────────────────────────────────

/** State::Create @ 0x82222D48 | size: 0x18 */
void State::Create(StateMachine* machine, void* argument) {
    m_pMachine = machine;
    OnCreate(argument);
}

/** Frees the array only; Stop() deletes the states. @ 0x822227A8 */
StateMachine::~StateMachine() {
    delete[] m_pStates;
}

State* StateMachine::GetCurrentState() const {
    return m_currentState != kNoState ? m_pStates[m_currentState] : nullptr;
}

/** StateMachine::Start @ 0x82222930 | size: 0x90 */
void StateMachine::Start(void* argument) {
    m_requestedState = kNoState;
    CreateStates();
    for (int i = 0; i < m_stateCount; ++i) {
        m_pStates[i]->Create(this, argument);
    }
    Reset();
}

/** StateMachine::Stop @ 0x822229C0 | size: 0xB4 */
void StateMachine::Stop() {
    if (m_stateCount != 0 && m_pStates != nullptr && m_currentState != kNoState) {
        m_pStates[m_currentState]->Exit(kNoState);
    }
    for (int i = 0; i < m_stateCount; ++i) {
        m_pStates[i]->Destroy();
    }
    DestroyStates();
}

/** StateMachine::Reset @ 0x82222A78 | size: 0xA4 */
void StateMachine::Reset() {
    m_requestedState = kNoState;
    onReset();
    for (int i = 0; i < m_stateCount; ++i) {
        m_pStates[i]->Reset();
    }
    m_currentState = 0;
    if (m_pStates != nullptr && m_pStates[0] != nullptr) {
        m_pStates[0]->Enter(kNoState);
    }
}

/** StateMachine::Update @ 0x82222B20 | size: 0x80 */
void StateMachine::Update() {
    ApplyTransition();
    OnBeforeUpdate();
    m_pStates[m_currentState]->Update();
    OnAfterUpdate();
}

/** StateMachine::CanEnter @ 0x82222BA0 | size: 0x50 */
bool StateMachine::CanEnter(int state) {
    return state > kNoState && onIsStateChangeOK(state);
}

/** StateMachine::IsValidState @ 0x82222BF0 | size: 0x28 */
bool StateMachine::IsValidState(int state) const {
    return state > kNoState && state < m_stateCount;
}

/**
 * StateMachine::ApplyTransition @ 0x82222C18 | size: 0xAC
 *
 * A state may ask for the next one while it is entered; at most 20 transitions
 * are made in one call.
 */
void StateMachine::ApplyTransition() {
    constexpr int kMaxTransitions = 20;
    for (int i = 0; i < kMaxTransitions && m_requestedState != kNoState; ++i) {
        OnTransition();
        const int previousState = m_currentState;
        m_pStates[previousState]->Exit(m_requestedState);
        m_currentState = m_requestedState;
        m_requestedState = kNoState;
        m_pStates[m_currentState]->Enter(previousState);
    }
}

/** StateMachine::DestroyStates @ 0x82222CC8 | size: 0x80 */
void StateMachine::DestroyStates() {
    if (m_pStates == nullptr) {
        return;
    }
    for (int i = 0; i < m_stateCount; ++i) {
        delete m_pStates[i];
    }
    delete[] m_pStates;
    m_pStates = nullptr;
}

/** StateMachine::GetStateName @ 0x822228B8 | size: 0x78 */
const char* StateMachine::GetStateName(int state) const {
    return IsValidState(state) ? m_pStates[state]->GetName() : "UNKNOWN";
}

/** StateMachine::SetNextState @ 0x82222800 | size: 0xB8 */
void StateMachine::SetNextState(int state) {
    if (m_requestedState != kNoState) {
        nop_8240E6D0("Attempting to set next machine state to %s (%d) when it is already %s (%d)",
                     GetStateName(state), state, GetStateName(m_requestedState), m_requestedState);
    }
    if (CanEnter(state)) {
        m_requestedState = state;
    } else {
        nop_8240E6D0("Invalid state transition (%s -> %s)", GetStateName(m_currentState),
                     GetStateName(state));
    }
}

} // namespace pongnet

// ─────────────────────────────────────────────────────────────────────────────
// NetDataQuery
// ─────────────────────────────────────────────────────────────────────────────

namespace {

/** State that knows its machine by its real type (+0x08). */
template <class Machine>
class OwnedState : public pongnet::State {
public:
    explicit OwnedState(Machine* owner) : m_pOwner(owner) {}

    Machine* m_pOwner;   // +0x08
};

using QueryState = OwnedState<NetDataQuery>;

/** NetDataQuery::stateInit — vtable @ 0x820711B4 */
class QueryStateInit final : public QueryState {
public:
    using QueryState::QueryState;
    const char* GetName() const override { return "Init"; }   // @ 0x823D1958
    bool CanTransitionTo(int nextState) const override {      // @ 0x82103688
        return nextState == NetDataQuery::kRequestData;
    }
};

/** NetDataQuery::stateRequestData — vtable @ 0x820711FC */
class QueryStateRequestData final : public QueryState {
public:
    using QueryState::QueryState;
    void OnEnter(int /*previousState*/) override;             // @ 0x823D1968
    const char* GetName() const override { return "RequestData"; }   // @ 0x823D19C8
    bool CanTransitionTo(int nextState) const override {      // @ 0x823CA0D0
        return nextState == NetDataQuery::kReceiveData;
    }
};

/** NetDataQuery::stateReceiveData — vtable @ 0x82071244 */
class QueryStateReceiveData final : public QueryState {
public:
    using QueryState::QueryState;
    void OnUpdate() override;                                 // @ 0x823D19E8
    void OnEnter(int /*previousState*/) override { m_pOwner->m_unk214 = 2; }   // @ 0x823D19D8
    const char* GetName() const override { return "ReceiveData"; }   // @ 0x823D1A10
    bool CanTransitionTo(int nextState) const override {      // @ 0x82103808
        return nextState == NetDataQuery::kFinish;
    }
};

/** NetDataQuery::stateFinish — vtable @ 0x8207128C */
class QueryStateFinish final : public QueryState {
public:
    using QueryState::QueryState;
    void OnEnter(int /*previousState*/) override;             // @ 0x823D1A20
    const char* GetName() const override { return "Finish"; }  // @ 0x823D1A60
    bool CanTransitionTo(int /*nextState*/) const override { return true; }   // @ 0x8210CBD0
};

/** @ 0x823D1968 | size: 0x60 */
void QueryStateRequestData::OnEnter(int /*previousState*/) {
    constexpr int kEventRequestData = 0x3808;
    pongnet::PostEvent(kEventRequestData, pongnet::kEvent40,
                       static_cast<int32_t>(m_pOwner->m_block.m_tag));
    m_pOwner->m_wasRequested = true;
    m_pOwner->SetNextState(NetDataQuery::kReceiveData);
}

/** @ 0x823D19E8 | size: 0x24 */
void QueryStateReceiveData::OnUpdate() {
    const int32_t result = m_pOwner->m_result;
    if (result == NetDataQuery::kReceived || result == NetDataQuery::kFailed) {
        m_pOwner->SetNextState(NetDataQuery::kFinish);
    }
}

/** @ 0x823D1A20 | size: 0x40 */
void QueryStateFinish::OnEnter(int /*previousState*/) {
    m_pOwner->m_unk214 = 0;
    if (m_pOwner->m_result == NetDataQuery::kReceived) {
        m_pOwner->m_onReceived.Invoke(m_pOwner->m_block.m_data);
    } else if (m_pOwner->m_onFailed.m_kind != netCallback::kNone) {
        m_pOwner->m_onFailed.Invoke(nullptr);
    }
}

} // namespace

/** NetDataQuery::NetDataQuery @ 0x823D1530 | size: 0x98 */
NetDataQuery::NetDataQuery() = default;

/** NetDataQuery::CreateStates @ 0x823D1628 | size: 0x19C */
void NetDataQuery::CreateStates() {
    m_stateCount = kStateCount;
    m_pStates = new pongnet::State*[kStateCount];
    m_pStates[kInit] = new QueryStateInit(this);
    m_pStates[kRequestData] = new QueryStateRequestData(this);
    m_pStates[kReceiveData] = new QueryStateReceiveData(this);
    m_pStates[kFinish] = new QueryStateFinish(this);
}

/** NetDataQuery::Request @ 0x823D18B0 | size: 0xA8 */
void NetDataQuery::Request(uint16_t tag, const netCallback& onReceived) {
    Reset();
    m_block.m_tag = tag;
    m_block.m_byteCount = 0;
    m_onReceived = onReceived;
    m_onFailed = netCallback{};
    m_unk214 = 1;
    m_result = kWaiting;
    SetNextState(kRequestData);
}

/** NetDataQuery::onReset @ 0x823D17C8 | size: 0x84. The received bytes stay as they are. */
void NetDataQuery::onReset() {
    m_block.m_tag = 0;
    m_block.m_byteCount = 0;
    m_block.m_readPosition = -1;
    m_onReceived = netCallback{};
    m_onFailed = netCallback{};
    m_wasRequested = false;
    m_unk214 = 0;
    m_result = kNoResult;
}

/** NetDataQuery::onIsStateChangeOK @ 0x823D1850 | size: 0x5C */
bool NetDataQuery::onIsStateChangeOK(int state) {
    if (state >= m_stateCount) {
        return false;
    }
    if (const pongnet::State* current = GetCurrentState()) {
        return current->CanTransitionTo(state);
    }
    return state == kRequestData;
}

// ─────────────────────────────────────────────────────────────────────────────
// NetStateSync
// ─────────────────────────────────────────────────────────────────────────────

namespace {

using SyncState = OwnedState<NetStateSync>;

enum SyncEvent : int {
    kEventSyncRequest = 0x3804,    // read by LogicNetworkClient::OnEventBase
    kEventSyncWaiting = 0x3805,
    kEventSyncDone = 0x3806,
    kEventSyncResponse = 0x3807,   // read by LogicNetworkClient::OnEventBase
};

/** Byte +0x14F of the match settings: a synchronization is running. */
bool& IsSyncRunning() {
    return pongnet::Field<bool>(pongnet::GetMatchSettings(), 0x14F);
}

/** Byte +0x14D of the match settings, set on the machine that hosts the match. */
bool IsHost() {
    return pongnet::Field<uint8_t>(pongnet::GetMatchSettings(), 0x14D) != 0;
}

/** NetStateSync::stateInit — vtable @ 0x82071404 */
class SyncStateInit final : public SyncState {
public:
    using SyncState::SyncState;
    const char* GetName() const override { return "Init"; }   // @ 0x823D1958
    bool CanTransitionTo(int nextState) const override {      // @ 0x823D1F70
        return nextState == NetStateSync::kWaitForSyncState || nextState == NetStateSync::kEnterState;
    }
};

/** NetStateSync::stateWaitForSyncState — vtable @ 0x8207144C */
class SyncStateWaitForSyncState final : public SyncState {
public:
    using SyncState::SyncState;
    void OnUpdate() override;                                 // @ 0x823D2008
    void OnEnter(int /*previousState*/) override;             // @ 0x823D1F90
    const char* GetName() const override { return "WaitForSyncState"; }   // @ 0x823D2060
    bool CanTransitionTo(int nextState) const override {      // @ 0x821073D0
        return nextState == NetStateSync::kSendSyncronization;
    }
};

/** NetStateSync::stateEnterState — vtable @ 0x82071494 */
class SyncStateEnterState final : public SyncState {
public:
    using SyncState::SyncState;
    void OnEnter(int /*previousState*/) override {            // @ 0x823D2070
        m_pOwner->SetNextState(NetStateSync::kRequestSyncronization);
    }
    const char* GetName() const override { return "EnterState"; }   // @ 0x823D2080
    bool CanTransitionTo(int nextState) const override {      // @ 0x82103808
        return nextState == NetStateSync::kRequestSyncronization;
    }
};

/** NetStateSync::stateRequestSyncronization — vtable @ 0x820714DC */
class SyncStateRequestSyncronization final : public SyncState {
public:
    using SyncState::SyncState;
    void OnEnter(int /*previousState*/) override;             // @ 0x823D2090
    const char* GetName() const override { return "RequestSyncronization"; }   // @ 0x823D2138
    bool CanTransitionTo(int nextState) const override {      // @ 0x821076F0
        return nextState == NetStateSync::kReceiveSyncronization;
    }
};

/** NetStateSync::stateSendSyncronization — vtable @ 0x82071524 */
class SyncStateSendSyncronization final : public SyncState {
public:
    using SyncState::SyncState;
    void OnEnter(int /*previousState*/) override;             // @ 0x823D2148
    const char* GetName() const override { return "SendSyncronization"; }   // @ 0x823D2200
    bool CanTransitionTo(int nextState) const override {      // @ 0x823D21E0
        return nextState == NetStateSync::kWaitTime || nextState == NetStateSync::kReceiveSyncronization;
    }
};

/** NetStateSync::stateReceiveSyncronization — vtable @ 0x8207156C */
class SyncStateReceiveSyncronization final : public SyncState {
public:
    using SyncState::SyncState;
    void OnUpdate() override;                                 // @ 0x823D2210
    const char* GetName() const override { return "ReceiveSyncronization"; }   // @ 0x823D2288
    bool CanTransitionTo(int nextState) const override {      // @ 0x823D2268
        return nextState == NetStateSync::kWaitTime || nextState == NetStateSync::kSendSyncronization;
    }
};

/** NetStateSync::stateWaitTime — vtable @ 0x820715B4 */
class SyncStateWaitTime final : public SyncState {
public:
    using SyncState::SyncState;
    void OnUpdate() override;                                 // @ 0x823D22E0
    void OnEnter(int /*previousState*/) override {            // @ 0x823D2298
        m_startTime = pongnet::GetClock()->GetTime();
    }
    const char* GetName() const override { return "WaitTime"; }   // @ 0x823D2390
    bool CanTransitionTo(int /*nextState*/) const override { return true; }   // @ 0x8210CBD0

    float m_startTime = 0.0f;   // +0x0C
};

/** Goes on once the game has reached the state to synchronize. Code shared by the two callers. */
void SendWhenStateReached(NetStateSync* sync) {
    int32_t currentState = 0;   // not set in the original if there is no callback
    sync->m_getCurrentState.Invoke(&currentState);
    if (currentState == sync->m_syncState) {
        sync->SetNextState(NetStateSync::kSendSyncronization);
    }
}

/** @ 0x823D1F90 | size: 0x78 */
void SyncStateWaitForSyncState::OnEnter(int /*previousState*/) {
    pongnet::PostEvent(kEventSyncWaiting, pongnet::kEvent40);
    IsSyncRunning() = true;
    SendWhenStateReached(m_pOwner);
}

/** @ 0x823D2008 | size: 0x54 */
void SyncStateWaitForSyncState::OnUpdate() {
    SendWhenStateReached(m_pOwner);
}

/** Posts one of the two events that LogicNetworkClient turns into messages. */
void SendSync(NetStateSync* sync, SyncEvent event) {
    struct Arguments {
        int32_t m_connection = 0;   // not set in the original if there is no callback
        int32_t m_syncState;
        float   m_waitTime;
    } arguments;
    sync->m_getConnection.Invoke(&arguments.m_connection);
    arguments.m_syncState = sync->m_syncState;
    arguments.m_waitTime = sync->GetWaitTime();
    pongnet::PostEvent(event, pongnet::kEvent40, 3, reinterpret_cast<int32_t*>(&arguments));
}

/** @ 0x823D2090 | size: 0xA4 */
void SyncStateRequestSyncronization::OnEnter(int /*previousState*/) {
    SendSync(m_pOwner, kEventSyncRequest);
    IsSyncRunning() = true;
    m_pOwner->m_wasRequested = true;
    m_pOwner->SetNextState(NetStateSync::kReceiveSyncronization);
}

/** @ 0x823D2148 | size: 0x98 */
void SyncStateSendSyncronization::OnEnter(int /*previousState*/) {
    SendSync(m_pOwner, kEventSyncResponse);
    m_pOwner->m_hasExtraTime = true;
    m_pOwner->SetNextState(NetStateSync::kWaitTime);
}

/** @ 0x823D2210 | size: 0x54 */
void SyncStateReceiveSyncronization::OnUpdate() {
    if (!m_pOwner->m_wasAnswered) {
        return;
    }
    if (!IsHost()) {
        m_pOwner->m_wasRequested = false;
        m_pOwner->SetNextState(NetStateSync::kSendSyncronization);
    } else {
        m_pOwner->m_extraTime = 0.0f;
        m_pOwner->m_wasAnswered = false;
    }
}

/** @ 0x823D22E0 | size: 0xB0 */
void SyncStateWaitTime::OnUpdate() {
    const float elapsed = pongnet::GetClock()->GetTime() - m_startTime;
    if (elapsed >= m_pOwner->GetWaitTime()) {
        m_pOwner->Reset();
        pongnet::PostEvent(kEventSyncDone, pongnet::kEvent80);
        IsSyncRunning() = false;
    }
}

} // namespace

/** NetStateSync::CreateStates @ 0x823D1AD8 | size: 0x294 */
void NetStateSync::CreateStates() {
    m_stateCount = kStateCount;
    m_pStates = new pongnet::State*[kStateCount];
    m_pStates[kInit] = new SyncStateInit(this);
    m_pStates[kWaitForSyncState] = new SyncStateWaitForSyncState(this);
    m_pStates[kEnterState] = new SyncStateEnterState(this);
    m_pStates[kRequestSyncronization] = new SyncStateRequestSyncronization(this);
    m_pStates[kSendSyncronization] = new SyncStateSendSyncronization(this);
    m_pStates[kReceiveSyncronization] = new SyncStateReceiveSyncronization(this);
    m_pStates[kWaitTime] = new SyncStateWaitTime(this);
}

/** NetStateSync::onReset @ 0x823D1D70 | size: 0x60. m_getConnection and m_extraTime are kept. */
void NetStateSync::onReset() {
    m_getCurrentState = netCallback{};
    m_waitTime = 0.0f;
    m_syncState = -1;
    m_unk3C = 0;
    m_wasRequested = false;
    m_wasAnswered = false;
    m_hasExtraTime = false;
    m_unk47 = 0;
}

/** NetStateSync::StartSync @ 0x823D1E38 | size: 0x138 */
bool NetStateSync::StartSync(const netCallback& getCurrentState, const netCallback& getConnection,
                             int state, float extraTime, const char* stateName) {
    constexpr int kWaitEnded = 0x3806;      // game event
    constexpr int kUnk14F = 0x14F;          // in the match settings

    if (m_currentState == kWaitTime) {
        nop_8240E6D0("StartBeforeSyncState %s, killing wait time", stateName);
        Reset();
        pongnet::PostEvent(kWaitEnded, pongnet::kEvent80);
        pongnet::Field<bool>(pongnet::GetMatchSettings(), kUnk14F) = false;
    } else if (m_unk3C == 0) {
        nop_8240E6D0("StartBeforeSyncState %s", stateName);
        Reset();
    } else {
        nop_8240E6D0("Cannot StartBeforeSyncState %s, still syncing", stateName);
        return false;
    }
    m_getCurrentState = getCurrentState;
    m_getConnection = getConnection;
    m_extraTime = extraTime;
    m_unk3C = 2;
    m_syncState = state;
    SetNextState(kWaitForSyncState);
    return true;
}

/** NetStateSync::onIsStateChangeOK @ 0x823D1DD0 | size: 0x64 */
bool NetStateSync::onIsStateChangeOK(int state) {
    if (state >= m_stateCount) {
        return false;
    }
    if (const pongnet::State* current = GetCurrentState()) {
        return current->CanTransitionTo(state);
    }
    return state == kWaitForSyncState || state == kEnterState;
}
