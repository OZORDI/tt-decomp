/**
 * pong_net_state_machine.cpp — the two state machines of the network game
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/match/pong_message_ids.hpp"
#include "game/network/pong_net_state_machine.hpp"

#include "game/data/gd_game_data.hpp"
#include "game/network/pong_net_events.hpp"
#include "game/network/pong_net_game_access.hpp"
#include "game/match/event_targets.hpp"

extern "C" void rage_DebugLog(const char* format, ...);   // @ 0x8240E6D0 — debug print, empty in retail

// ─────────────────────────────────────────────────────────────────────────────
// fsmState, fsmMachine
// ─────────────────────────────────────────────────────────────────────────────

/** fsmState::Create @ 0x82222D48 | size: 0x18 */
void fsmState::Create(fsmMachine* machine, void* argument) {
    m_pMachine = machine;
    onCreate(argument);
}

/** Frees the array only; Stop() deletes the states. @ 0x822227A8 */
fsmMachine::~fsmMachine() {
    if (m_pStates != nullptr) {
        delete[] m_pStates;
        m_pStates = nullptr;
    }
}

fsmState* fsmMachine::GetCurrentState() const {
    return m_currentState != kNoState ? m_pStates[m_currentState] : nullptr;
}

/** fsmMachine::Start @ 0x82222930 | size: 0x90 */
void fsmMachine::Start(void* argument) {
    m_requestedState = kNoState;
    CreateStates(argument);
    for (int i = 0; i < m_stateCount; ++i) {
        m_pStates[i]->Create(this, argument);
    }
    Reset();
}

/** fsmMachine::Stop @ 0x822229C0 | size: 0xB4 */
void fsmMachine::Stop() {
    if (m_stateCount != 0 && m_pStates != nullptr && m_currentState != kNoState) {
        m_pStates[m_currentState]->Exit(kNoState);
    }
    for (int i = 0; i < m_stateCount; ++i) {
        m_pStates[i]->Destroy();
    }
    DestroyStates();
}

/** fsmMachine::Reset @ 0x82222A78 | size: 0xA4 */
void fsmMachine::Reset() {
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

/** fsmMachine::Update @ 0x82222B20 | size: 0x80 */
void fsmMachine::Update() {
    ApplyTransition();
    OnBeforeUpdate();
    m_pStates[m_currentState]->Update();
    OnAfterUpdate();
}

/** fsmMachine::CanEnter @ 0x82222BA0 | size: 0x50 */
bool fsmMachine::CanEnter(int state) {
    return state > kNoState && onIsStateChangeOK(state);
}

/** fsmMachine::IsValidState @ 0x82222BF0 | size: 0x28 */
bool fsmMachine::IsValidState(int state) const {
    return state > kNoState && state < m_stateCount;
}

/**
 * fsmMachine::ApplyTransition @ 0x82222C18 | size: 0xAC
 *
 * A state may ask for the next one while it is entered; at most 20 transitions
 * are made in one call.
 */
void fsmMachine::ApplyTransition() {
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

/** fsmMachine::DestroyStates @ 0x82222CC8 | size: 0x80 */
void fsmMachine::DestroyStates() {
    if (m_pStates == nullptr) {
        return;
    }
    for (int i = 0; i < m_stateCount; ++i) {
        delete m_pStates[i];
    }
    delete[] m_pStates;
    m_pStates = nullptr;
}

/** fsmMachine::GetStateName @ 0x822228B8 | size: 0x78 */
const char* fsmMachine::GetStateName(int state) const {
    return IsValidState(state) ? m_pStates[state]->GetName() : "UNKNOWN";
}

/** fsmMachine::SetNextState @ 0x82222800 | size: 0xB8 */
void fsmMachine::SetNextState(int state) {
    if (m_requestedState != kNoState) {
        rage_DebugLog("Attempting to set next machine state to %s (%d) when it is already %s (%d)",
                      GetStateName(state), state, GetStateName(m_requestedState), m_requestedState);
    }
    if (CanEnter(state)) {
        m_requestedState = state;
    } else {
        rage_DebugLog("Invalid state transition (%s -> %s)", GetStateName(m_currentState),
                      GetStateName(state));
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// NetDataQuery
// ─────────────────────────────────────────────────────────────────────────────

/** What the states of the machine have in common. */
class NetDataQuery::stateBase : public fsmState {
public:
    explicit stateBase(NetDataQuery* owner) : m_pOwner(owner) {}

    virtual bool CanTransitionTo(int nextState) const = 0;    // [14]

    NetDataQuery* m_pOwner;   // +0x08
};

/** NetDataQuery::stateInit — vtable @ 0x820711B4 */
class NetDataQuery::stateInit final : public stateBase {
public:
    using stateBase::stateBase;
    const char* GetName() const override { return "Init"; }   // @ 0x823D1958
    bool CanTransitionTo(int nextState) const override {      // @ 0x82103688
        return nextState == NetDataQuery::kRequestData;
    }
};

/** NetDataQuery::stateRequestData — vtable @ 0x820711FC */
class NetDataQuery::stateRequestData final : public stateBase {
public:
    using stateBase::stateBase;
    void onEnterState(int /*previousState*/) override;        // @ 0x823D1968
    const char* GetName() const override { return "RequestData"; }   // @ 0x823D19C8
    bool CanTransitionTo(int nextState) const override {      // @ 0x823CA0D0
        return nextState == NetDataQuery::kReceiveData;
    }
};

/** NetDataQuery::stateReceiveData — vtable @ 0x82071244 */
class NetDataQuery::stateReceiveData final : public stateBase {
public:
    using stateBase::stateBase;
    void onUpdate() override;                                 // @ 0x823D19E8
    void onEnterState(int /*previousState*/) override { m_pOwner->m_requestState = 2; }  // @ 0x823D19D8
    const char* GetName() const override { return "ReceiveData"; }   // @ 0x823D1A10
    bool CanTransitionTo(int nextState) const override {      // @ 0x82103808
        return nextState == NetDataQuery::kFinish;
    }
};

/** NetDataQuery::stateFinish — vtable @ 0x8207128C */
class NetDataQuery::stateFinish final : public stateBase {
public:
    using stateBase::stateBase;
    void onEnterState(int /*previousState*/) override;        // @ 0x823D1A20
    const char* GetName() const override { return "Finish"; }  // @ 0x823D1A60
    bool CanTransitionTo(int /*nextState*/) const override { return true; }   // @ 0x8210CBD0
};

/** NetDataQuery::stateRequestData::onEnterState @ 0x823D1968 | size: 0x60 */
void NetDataQuery::stateRequestData::onEnterState(int /*previousState*/) {
    PostGameMessagef(msgNet::kRequestData, kEventSendNow, "i", static_cast<int32_t>(m_pOwner->m_block.m_tag));
    m_pOwner->m_wasRequested = true;
    m_pOwner->SetNextState(NetDataQuery::kReceiveData);
}

/** NetDataQuery::stateReceiveData::onUpdate @ 0x823D19E8 | size: 0x24 */
void NetDataQuery::stateReceiveData::onUpdate() {
    const int32_t result = m_pOwner->m_result;
    if (result == NetDataQuery::kReceived || result == NetDataQuery::kFailed) {
        m_pOwner->SetNextState(NetDataQuery::kFinish);
    }
}

/** NetDataQuery::stateFinish::onEnterState @ 0x823D1A20 | size: 0x40 */
void NetDataQuery::stateFinish::onEnterState(int /*previousState*/) {
    m_pOwner->m_requestState = 0;
    if (m_pOwner->m_result == NetDataQuery::kReceived) {
        m_pOwner->m_onReceived.Invoke(m_pOwner->m_block.m_data);
    } else if (m_pOwner->m_onFailed.m_kind != netCallback::kNone) {
        m_pOwner->m_onFailed.Invoke(nullptr);
    }
}

/** NetDataQuery::NetDataQuery @ 0x823D1530 | size: 0x98 */
NetDataQuery::NetDataQuery() = default;

/** NetDataQuery::CreateStates @ 0x823D1628 | size: 0x19C */
void NetDataQuery::CreateStates(void* /*argument*/) {
    m_stateCount = kStateCount;
    m_pStates = new fsmState*[kStateCount];
    m_pStates[kInit] = new stateInit(this);
    m_pStates[kRequestData] = new stateRequestData(this);
    m_pStates[kReceiveData] = new stateReceiveData(this);
    m_pStates[kFinish] = new stateFinish(this);
}

/** NetDataQuery::Request @ 0x823D18B0 | size: 0xA8 */
void NetDataQuery::Request(uint16_t tag, const netCallback& onReceived) {
    Reset();
    m_block.m_tag = tag;
    m_block.m_byteCount = 0;
    m_onReceived = onReceived;
    m_onFailed = netCallback{};
    m_requestState = 1;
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
    m_requestState = 0;
    m_result = kNoResult;
}

/** NetDataQuery::onIsStateChangeOK @ 0x823D1850 | size: 0x5C */
bool NetDataQuery::onIsStateChangeOK(int state) {
    if (state >= m_stateCount) {
        return false;
    }
    if (const auto* current = static_cast<const stateBase*>(GetCurrentState())) {
        return current->CanTransitionTo(state);
    }
    return state == kRequestData;
}

// ─────────────────────────────────────────────────────────────────────────────
// NetStateSync
// ─────────────────────────────────────────────────────────────────────────────

/** What the states of the machine have in common. */
class NetStateSync::stateBase : public fsmState {
public:
    explicit stateBase(NetStateSync* owner) : m_pOwner(owner) {}

    virtual bool CanTransitionTo(int nextState) const = 0;    // [14]

    NetStateSync* m_pOwner;   // +0x08
};

/** Byte +0x14F of the match settings: a synchronization is running. */
static bool& IsSyncRunning() {
    return GetMatchSettings()->m_bSyncRunning;
}

/** Byte +0x14D of the match settings, set on the machine that hosts the match. */
static bool IsHost() {
    return GetMatchSettings()->m_bHost != 0;
}

/** NetStateSync::stateInit — vtable @ 0x82071404 */
class NetStateSync::stateInit final : public stateBase {
public:
    using stateBase::stateBase;
    const char* GetName() const override { return "Init"; }   // @ 0x823D1958
    bool CanTransitionTo(int nextState) const override {      // @ 0x823D1F70
        return nextState == NetStateSync::kWaitForSyncState || nextState == NetStateSync::kEnterState;
    }
};

/** NetStateSync::stateWaitForSyncState — vtable @ 0x8207144C */
class NetStateSync::stateWaitForSyncState final : public stateBase {
public:
    using stateBase::stateBase;
    void onUpdate() override;                                 // @ 0x823D2008
    void onEnterState(int /*previousState*/) override;        // @ 0x823D1F90
    const char* GetName() const override { return "WaitForSyncState"; }   // @ 0x823D2060
    bool CanTransitionTo(int nextState) const override {      // @ 0x821073D0
        return nextState == NetStateSync::kSendSyncronization;
    }
};

/** NetStateSync::stateEnterState — vtable @ 0x82071494 */
class NetStateSync::stateEnterState final : public stateBase {
public:
    using stateBase::stateBase;
    void onEnterState(int /*previousState*/) override {       // @ 0x823D2070
        m_pOwner->SetNextState(NetStateSync::kRequestSyncronization);
    }
    const char* GetName() const override { return "EnterState"; }   // @ 0x823D2080
    bool CanTransitionTo(int nextState) const override {      // @ 0x82103808
        return nextState == NetStateSync::kRequestSyncronization;
    }
};

/** NetStateSync::stateRequestSyncronization — vtable @ 0x820714DC */
class NetStateSync::stateRequestSyncronization final : public stateBase {
public:
    using stateBase::stateBase;
    void onEnterState(int /*previousState*/) override;        // @ 0x823D2090
    const char* GetName() const override { return "RequestSyncronization"; }   // @ 0x823D2138
    bool CanTransitionTo(int nextState) const override {      // @ 0x821076F0
        return nextState == NetStateSync::kReceiveSyncronization;
    }
};

/** NetStateSync::stateSendSyncronization — vtable @ 0x82071524 */
class NetStateSync::stateSendSyncronization final : public stateBase {
public:
    using stateBase::stateBase;
    void onEnterState(int /*previousState*/) override;        // @ 0x823D2148
    const char* GetName() const override { return "SendSyncronization"; }   // @ 0x823D2200
    bool CanTransitionTo(int nextState) const override {      // @ 0x823D21E0
        return nextState == NetStateSync::kWaitTime || nextState == NetStateSync::kReceiveSyncronization;
    }
};

/** NetStateSync::stateReceiveSyncronization — vtable @ 0x8207156C */
class NetStateSync::stateReceiveSyncronization final : public stateBase {
public:
    using stateBase::stateBase;
    void onUpdate() override;                                 // @ 0x823D2210
    const char* GetName() const override { return "ReceiveSyncronization"; }   // @ 0x823D2288
    bool CanTransitionTo(int nextState) const override {      // @ 0x823D2268
        return nextState == NetStateSync::kWaitTime || nextState == NetStateSync::kSendSyncronization;
    }
};

/** NetStateSync::stateWaitTime — vtable @ 0x820715B4 */
class NetStateSync::stateWaitTime final : public stateBase {
public:
    using stateBase::stateBase;
    void onUpdate() override;                                 // @ 0x823D22E0
    void onEnterState(int /*previousState*/) override {       // @ 0x823D2298
        m_startTime = GetClock()->GetTime();
    }
    const char* GetName() const override { return "WaitTime"; }   // @ 0x823D2390
    bool CanTransitionTo(int /*nextState*/) const override { return true; }   // @ 0x8210CBD0

    float m_startTime = 0.0f;   // +0x0C
};

/** Goes on once the game has reached the state to synchronize. Code shared by the two callers. */
static void SendWhenStateReached(NetStateSync* sync) {
    int32_t currentState = 0;   // not set in the original if there is no callback
    sync->m_getCurrentState.Invoke(&currentState);
    if (currentState == sync->m_syncState) {
        sync->SetNextState(NetStateSync::kSendSyncronization);
    }
}

/** NetStateSync::stateWaitForSyncState::onEnterState @ 0x823D1F90 | size: 0x78 */
void NetStateSync::stateWaitForSyncState::onEnterState(int /*previousState*/) {
    PostEvent(msgNet::kWaitForSyncState, kEventSendNow);
    IsSyncRunning() = true;
    SendWhenStateReached(m_pOwner);
}

/** NetStateSync::stateWaitForSyncState::onUpdate @ 0x823D2008 | size: 0x54 */
void NetStateSync::stateWaitForSyncState::onUpdate() {
    SendWhenStateReached(m_pOwner);
}

/** Posts one of the two events that LogicNetworkClient turns into messages. */
static void SendSync(NetStateSync* sync, int event) {
    int32_t connection = 0;     // not set in the original if there is no callback
    sync->m_getConnection.Invoke(&connection);
    PostGameMessagef(event, kEventSendNow, "iif", connection, sync->m_syncState,
                     static_cast<double>(sync->GetWaitTime()));
}

/** NetStateSync::stateRequestSyncronization::onEnterState @ 0x823D2090 | size: 0xA4 */
void NetStateSync::stateRequestSyncronization::onEnterState(int /*previousState*/) {
    SendSync(m_pOwner, msgNet::kRequestSyncState);
    IsSyncRunning() = true;
    m_pOwner->m_wasRequested = true;
    m_pOwner->SetNextState(NetStateSync::kReceiveSyncronization);
}

/** NetStateSync::stateSendSyncronization::onEnterState @ 0x823D2148 | size: 0x98 */
void NetStateSync::stateSendSyncronization::onEnterState(int /*previousState*/) {
    SendSync(m_pOwner, msgNet::kSyncState);
    m_pOwner->m_hasExtraTime = true;
    m_pOwner->SetNextState(NetStateSync::kWaitTime);
}

/** NetStateSync::stateReceiveSyncronization::onUpdate @ 0x823D2210 | size: 0x54 */
void NetStateSync::stateReceiveSyncronization::onUpdate() {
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

/** NetStateSync::stateWaitTime::onUpdate @ 0x823D22E0 | size: 0xB0 */
void NetStateSync::stateWaitTime::onUpdate() {
    const float elapsed = GetClock()->GetTime() - m_startTime;
    if (elapsed >= m_pOwner->GetWaitTime()) {
        m_pOwner->Reset();
        PostEvent(msgNet::kStateSynced, kEventToEveryone);
        IsSyncRunning() = false;
    }
}

/** NetStateSync::CreateStates @ 0x823D1AD8 | size: 0x294 */
void NetStateSync::CreateStates(void* /*argument*/) {
    m_stateCount = kStateCount;
    m_pStates = new fsmState*[kStateCount];
    m_pStates[kInit] = new stateInit(this);
    m_pStates[kWaitForSyncState] = new stateWaitForSyncState(this);
    m_pStates[kEnterState] = new stateEnterState(this);
    m_pStates[kRequestSyncronization] = new stateRequestSyncronization(this);
    m_pStates[kSendSyncronization] = new stateSendSyncronization(this);
    m_pStates[kReceiveSyncronization] = new stateReceiveSyncronization(this);
    m_pStates[kWaitTime] = new stateWaitTime(this);
}

/** NetStateSync::onReset @ 0x823D1D70 | size: 0x60. m_getConnection and m_extraTime are kept. */
void NetStateSync::onReset() {
    m_getCurrentState = netCallback{};
    m_waitTime = 0.0f;
    m_syncState = -1;
    m_syncMode = 0;
    m_wasRequested = false;
    m_wasAnswered = false;
    m_hasExtraTime = false;
    m_wasSyncReceived = 0;
}

/** NetStateSync::StartSync @ 0x823D1E38 | size: 0x138 */
bool NetStateSync::StartSync(const netCallback& getCurrentState, const netCallback& getConnection,
                             int state, float extraTime, const char* stateName) {

    if (m_currentState == kWaitTime) {
        rage_DebugLog("StartBeforeSyncState %s, killing wait time", stateName);
        Reset();
        PostEvent(msgNet::kStateSynced, kEventToEveryone);
        GetMatchSettings()->m_bSyncRunning = false;
    } else if (m_syncMode == 0) {
        rage_DebugLog("StartBeforeSyncState %s", stateName);
        Reset();
    } else {
        rage_DebugLog("Cannot StartBeforeSyncState %s, still syncing", stateName);
        return false;
    }
    m_getCurrentState = getCurrentState;
    m_getConnection = getConnection;
    m_extraTime = extraTime;
    m_syncMode = 2;
    m_syncState = state;
    SetNextState(kWaitForSyncState);
    return true;
}

/** NetStateSync::onIsStateChangeOK @ 0x823D1DD0 | size: 0x64 */
bool NetStateSync::onIsStateChangeOK(int state) {
    if (state >= m_stateCount) {
        return false;
    }
    if (const auto* current = static_cast<const stateBase*>(GetCurrentState())) {
        return current->CanTransitionTo(state);
    }
    return state == kWaitForSyncState || state == kEnterState;
}
