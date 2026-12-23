/**
 * pong_net.cpp — the network game as a whole
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_net.hpp"

#include "game/network/pong_net_ball_hits.hpp"
#include "game/network/pong_net_clock.hpp"
#include "game/network/pong_net_connections.hpp"
#include "game/network/pong_net_game_access.hpp"
#include "game/network/pong_net_game_modes.hpp"
#include "game/network/pong_net_message_pool.hpp"
#include "game/network/pong_net_message_queue.hpp"
#include "game/network/pong_net_tuning.hpp"
#include "game/network/pong_net_singles_client.hpp"
#include "game/network/pong_net_spectator_client.hpp"
#include "game/network/pong_network.hpp"
#include "rage/network/netBBAllocator.hpp"

extern void rage_debugLog(const void* format, ...);     // @ 0x8240E6D0, no-op in the shipped game

extern "C" {
extern void* g_pPongNet;              // @ 0x8271A328
extern void* g_pLiveManager;          // @ 0x8271A7B0 — session manager
extern int32_t lbl_825C9014;          // 1 in the image, meaning unknown
extern uint8_t lbl_825D3758[];        // type descriptor of gmLogic
extern uint8_t lbl_825D4124[];        // type descriptor of gmLogicSinglesMatch
extern uint8_t lbl_825D6FAC[];        // type descriptor of gmLogicSpectator

uint32_t sysThread_WaitTimeout(void* handle, int timeout) __asm__("_sysThread_WaitTimeout");   // @ 0x8242C3B8
void sysIpcReleaseSema(void* handle, int32_t count, int32_t* previous) __asm__("_sysIpcReleaseSema");  // @ 0x82566DC0
void sysIpcHandle_Close(void* handle) __asm__("_sysIpcHandle_Close");                          // @ 0x82566F10
void pg_SleepYield(int milliseconds);                                                          // @ 0x82566C80
void sysMemAllocator_Free(void* block);                                                        // @ 0x82186228
void* xam_6D28_g(void* attributes, int32_t initialCount, int32_t maximumCount, const char* name);   // @ 0x82566D28, CreateSemaphore
uint32_t rage_RegisterThread(void* function, void* argument, uint32_t stackSize, int32_t priority,
                             const char* name, uint32_t unk8, uint32_t unk9);                  // @ 0x82187FD0
}

void* rlEvent_Init(void* object, int sourceOffset, void* sourceType, void* targetType,
                   int isReference);                                // @ 0x82430978, __RTDynamicCast
void snNotifyHandler_Unregister(void* notifyList, void* handler);   // @ 0x823B3D80

namespace rage {
struct snNotifier;
void SinglesNetworkClient_RegisterNotify(void* connectionManager, snNotifier* node);   // @ 0x823DA940
}

// The session manager, not decompiled yet.
void* SinglesNetworkClient_A128_g(void* memory);     // @ 0x823AA128, base constructor
void xe_B5A0(void* manager);                         // @ 0x823AB5A0, starts it
void atSingleton_BFC0_g(void* manager);              // @ 0x823ABFC0, stops it
void ref_WriteStats_AF98(void* manager);             // @ 0x823AAF98, base destructor
void xam_C3E8_g(void* manager);                      // @ 0x823AC3E8, once per frame

namespace pongnet {

namespace {

constexpr int kWaitForever = -1;
constexpr int kNetworkIsReady = 0x14C;   // in the match settings, bool
constexpr int kIsHost = 0x14D;           // in the match settings, bool

bool& IsNetworkReady() {
    return Field<bool>(GetMatchSettings(), kNetworkIsReady);
}

bool s_hasMessageIds;      // @ 0x82606561
bool s_hasMessagePools;    // @ 0x82606673
bool s_isMessageHeapReady; // @ 0x826066CA

/** Whether a network game can run: everything was created. Inlined in the original. */
bool HasSessions() {
    return IsNetworkReady() && GetConnections() != nullptr;
}

/** 0x1F5F0 bytes — vtable @ 0x8206BFD8, derives from pongLiveManager */
class netSessionManager {
public:
    static constexpr uint32_t kSize = 0x1F5F0;

    static void* Create() {
        void* memory = rage_Alloc(kSize);
        return memory != nullptr ? SinglesNetworkClient_A128_g(memory) : nullptr;
    }

    /** atSingleton_vfn_0 @ 0x82391D20 | size: 0x60 */
    static void Delete(void* manager) {
        ref_WriteStats_AF98(manager);
        rage_free(manager);
    }
};

} // namespace

/** The client of the match between two players, gmLogicSinglesMatch::m_pClient @ 0x82105CA0 | size: 0x94 */
LogicNetworkClient* AttachSinglesMatch(void* logic) {
    auto*& logicClient = Field<LogicNetworkClient*>(logic, 0x30);
    PongNet* net = PongNet::Get();
    if (net->m_clientIndex == PongNet::kSingles && logicClient != nullptr) {
        logicClient = net->GetClient();
        return logicClient;
    }
    logicClient = net->SetClient(PongNet::kSingles);
    const bool isHost = Field<bool>(GetMatchSettings(), kIsHost);
    logicClient->Start(static_cast<netGameLogic*>(logic),
                       isHost ? NetworkClient::kHost : NetworkClient::kClient);
    return logicClient;
}

/** SendMatchDataIfPossible @ 0x82105D38 | size: 0xB8 */
void SendMatchDataIfPossible(netGameLogic* logic) {
    constexpr int kUnkState5 = 5, kServeState = 6;
    constexpr int kClient = 0x30;        // in gmLogicSinglesMatch
    constexpr int kEnterTime = 0x0C;     // in its states, match time

    auto* client = Field<SinglesNetworkClient*>(logic, kClient);
    if (logic->m_currentState == kServeState) {
        const float enterTime = Field<float>(logic->m_pStates[kServeState], kEnterTime);
        const float timeInState = client != nullptr ? GetFrameTime() - enterTime : 0.0f;   // 0x82106CB0
        if (timeInState >= GetNetworkTuning()->m_maxSpectatorJoinWindow) {
            return;
        }
    } else if (logic->m_currentState != kUnkState5) {
        return;
    }
    client->m_playerPositions.Clear();
    client->SendMatchData();
}

namespace {

/** The same for gmLogicSpectator @ 0x8238CAF0 | size: 0x90 */
LogicNetworkClient* AttachSpectator(void* logic) {
    auto*& logicClient = Field<LogicNetworkClient*>(logic, 0x2C);
    PongNet* net = PongNet::Get();
    if (net->m_clientIndex != PongNet::kSpectator) {
        logicClient = net->SetClient(PongNet::kSpectator);
        logicClient->Start(static_cast<netGameLogic*>(logic), NetworkClient::kState3);
        return logicClient;
    }
    logicClient = net->GetClient();
    if (!logicClient->m_isActive) {
        logicClient->Start(static_cast<netGameLogic*>(logic), NetworkClient::kState3);
    }
    return logicClient;
}

} // namespace

// ── NetLoadingThread ────────────────────────────────────────────────────────

/** Part of PongNet::PongNet */
NetLoadingThread::NetLoadingThread()
    : m_hLock(xam_6D28_g(nullptr, 1, 1, nullptr)),
      m_hStart(xam_6D28_g(nullptr, 0, 1, nullptr)) {
    constexpr int kPriority = 8;
    rage_RegisterThread(reinterpret_cast<void*>(&ThreadMain), this, static_cast<uint32_t>(m_stackSize),
                        kPriority, "NetLoadingThread__Thread", 1, 0);
}

bool NetLoadingThread::ReadFlag(const bool& flag) const {
    sysThread_WaitTimeout(m_hLock, kWaitForever);
    const bool value = flag;
    sysIpcReleaseSema(m_hLock, 1, nullptr);
    return value;
}

void NetLoadingThread::WriteFlag(bool& flag) {
    sysThread_WaitTimeout(m_hLock, kWaitForever);
    flag = true;
    sysIpcReleaseSema(m_hLock, 1, nullptr);
}

bool NetLoadingThread::IsActive() const {
    return ReadFlag(m_isActive);
}

void NetLoadingThread::Start() {
    if (m_isActive) {
        rage_debugLog("attempting to start thread when it is already running");
        return;
    }
    WriteFlag(m_isActive);
    sysIpcReleaseSema(m_hStart, 1, nullptr);
}

void NetLoadingThread::Stop() {
    if (!m_isActive) {
        rage_debugLog("attempting to stop thread when it is already stopped");
        return;
    }
    sysThread_WaitTimeout(m_hStart, kWaitForever);
    sysThread_WaitTimeout(m_hLock, kWaitForever);
    m_isActive = false;
    sysIpcReleaseSema(m_hLock, 1, nullptr);
}

/** NetLoadingThread::~NetLoadingThread @ 0x823D1388 | size: 0xC0 */
NetLoadingThread::~NetLoadingThread() {
    if (m_isActive) {
        sysThread_WaitTimeout(m_hStart, kWaitForever);
    }
    WriteFlag(m_isStopRequested);
    sysIpcReleaseSema(m_hStart, 1, nullptr);
    while (!ReadFlag(m_isStopped)) {
    }
    sysIpcHandle_Close(m_hStart);
    sysIpcHandle_Close(m_hLock);
    sysMemAllocator_Free(m_unk0C);
}

/** NetLoadingThread::ThreadMain @ 0x823D1320 | size: 0x18 — the original calls ExitThread at the end */
int NetLoadingThread::ThreadMain(void* thread) {
    static_cast<NetLoadingThread*>(thread)->Run();
    return 0;
}

/** NetLoadingThread::Run @ 0x823D1448 | size: 0xE8 */
void NetLoadingThread::Run() {
    do {
        sysThread_WaitTimeout(m_hStart, kWaitForever);
        if (PongNet::Get()->m_loadingThread.IsActive() && g_pLiveManager != nullptr) {
            xam_C3E8_g(g_pLiveManager);
            pg_SleepYield(1);
        }
        sysIpcReleaseSema(m_hStart, 1, nullptr);
    } while (!ReadFlag(m_isStopRequested));
    WriteFlag(m_isStopped);
}

// ── PongNet: life ───────────────────────────────────────────────────────────

PongNet* PongNet::Get() {
    return static_cast<PongNet*>(g_pPongNet);
}

/** PongNet::PongNet @ 0x823908C0 | size: 0x23C */
PongNet::PongNet()
    : m_pTuning(new NetTuningData),
      m_pMainClock(new NetTimer),
      m_pBallHits(new NetBallHitManager),
      m_unk44(static_cast<float>(lbl_825C9014) - 200.0f) {
    for (NetTimedMessageSortedQueue*& clock : m_pClocks) {
        clock = new NetTimedMessageSortedQueue;
        clock->SetSource(m_pMainClock);
    }
    m_pTuning->SetOnPoliciesChanged(netCallback{this, reinterpret_cast<void*>(&OnPoliciesChanged), nullptr,
                                                netCallback::kPlain});
    for (LogicNetworkClient*& client : m_pClients) {
        client = nullptr;
    }
}

/** PongNet::~PongNet @ 0x82390B50 | size: 0xD8 */
PongNet::~PongNet() {
    PongNet::Shutdown();
    for (NetTimedMessageSortedQueue* clock : m_pClocks) {
        delete clock;
    }
    delete m_pMainClock;
    delete m_pTuning;
    delete m_pBallHits;
}

/** InitMessages @ 0x82413078 | size: 0xE8 */
void InitMessages(uint32_t heapSize) {
    if (!s_hasMessageIds) {
        netMessageTypeRegistry::Get().AssignIds();
        s_hasMessageIds = true;
    }
    auto* allocator = new rage::netBBAllocator;
    rage::g_pNetMessageBufferAllocator = allocator;
    allocator->CreateHeap(heapSize);
    s_isMessageHeapReady = true;
}

/** PongNet::Init @ 0x82390C28 | size: 0x2B8 */
void PongNet::Init() {
    constexpr uint32_t kMessageHeapSize = 0x100000;

    InitMessages(kMessageHeapSize);
    g_pLiveManager = netSessionManager::Create();
    xe_B5A0(g_pLiveManager);
    if (IsNetworkReady()) {
        return;
    }

    if (!s_hasMessagePools) {
        pongNetMessageHolderBase::CreateAllPools();
        s_hasMessagePools = true;
    }
    if (netBallHitRecord::s_pPool == nullptr) {
        netBallHitRecord::s_pPool = new netBallHitRecord::Pool;
    }
    if (g_pLiveManager != nullptr) {
        SetMemberPolicies(g_pLiveManager);
    }
    m_pGameModes = new PongNetGameModeManager;
    m_pClients[kSingles] = new SinglesNetworkClient;
    m_pClients[kSpectator] = new SpectatorNetworkClient;

    const netCallback onActive{this, reinterpret_cast<void*>(&OnClientActive), nullptr,
                               netCallback::kWithEvent};
    const netCallback onReset{this, reinterpret_cast<void*>(&OnClientReset), nullptr,
                              netCallback::kWithEvent};
    for (LogicNetworkClient* client : m_pClients) {
        client->SetCallbacks(onActive, onReset);
    }
    SetInitialPolicies(m_pTuning->m_initialPolicies.m_values);
    m_pUnk50 = rage_Alloc(1);
    IsNetworkReady() = true;
}

/** PongNet::Shutdown @ 0x82390EE0 | size: 0x1B8 */
void PongNet::Shutdown() {
    atSingleton_BFC0_g(g_pLiveManager);
    if (g_pLiveManager != nullptr) {
        netSessionManager::Delete(g_pLiveManager);
    }
    g_pLiveManager = nullptr;

    if (IsNetworkReady()) {
        rage_free(m_pUnk50);
        m_pUnk50 = nullptr;
        delete m_pGameModes;
        m_pGameModes = nullptr;
        for (LogicNetworkClient*& client : m_pClients) {
            delete client;
            client = nullptr;
        }
        IsNetworkReady() = false;
        // The original does not clear the pointer, so the pool is not made again.
        delete netBallHitRecord::s_pPool;
        if (s_hasMessagePools) {
            pongNetMessageHolderBase::DestroyAllPools();
            s_hasMessagePools = false;
        }
    }

    if (s_hasMessageIds) {
        netMessageTypeRegistry& registry = netMessageTypeRegistry::Get();
        rage_free(registry.m_ppSorted);
        registry = netMessageTypeRegistry();
        s_hasMessageIds = false;
    }
    delete rage::g_pNetMessageBufferAllocator;
    rage::g_pNetMessageBufferAllocator = nullptr;
    s_isMessageHeapReady = false;
}

// ── PongNet: frame ──────────────────────────────────────────────────────────

/** PongNet::UpdateClocks @ 0x82391098 | size: 0x180 */
void PongNet::UpdateClocks() {
    if (!HasSessions()) {
        return;
    }
    m_pMainClock->StartFrame();
    for (NetTimedMessageSortedQueue* clock : m_pClocks) {
        clock->StartFrame();
    }
}

/** PongNet::Update @ 0x82391218 | size: 0x160 */
void PongNet::Update() {
    if (m_loadingThread.IsActive()) {
        return;
    }
    if (g_pLiveManager != nullptr) {
        xam_C3E8_g(g_pLiveManager);
    }
    if (!HasSessions()) {
        return;
    }
    m_pBallHits->UpdateSampleTimer(GetNetworkTuning()->m_hitSamplesPerSecond, m_pMainClock->m_frameLength);
    for (NetTimedMessageSortedQueue* clock : m_pClocks) {
        clock->UseDueMessages();
    }
    m_pGameModes->Update();
}

// ── PongNet: clients ────────────────────────────────────────────────────────

void PongNet::RegisterClient() {
    LogicNetworkClient* client = m_pClients[m_clientIndex];
    if (!client->m_unk20) {
        // The original does not check for a session manager either.
        rage::SinglesNetworkClient_RegisterNotify(
            GetConnections(), reinterpret_cast<rage::snNotifier*>(&client->m_messageHandler));
        client->m_unk20 = true;
    }
}

/** PongNet::GetClient @ 0x82391378 | size: 0x98 */
LogicNetworkClient* PongNet::GetClient() {
    if (m_clientIndex == kNoClient) {
        return nullptr;
    }
    RegisterClient();
    return m_pClients[m_clientIndex];
}

/** PongNet::SetClient @ 0x82391410 | size: 0x70 */
LogicNetworkClient* PongNet::SetClient(int index) {
    if (m_clientIndex != index) {
        if (m_clientIndex != kNoClient) {
            m_pClients[m_clientIndex]->Reset();
        }
        m_clientIndex = index;
    }
    return GetClient();
}

/** PongNet::AttachGameLogic @ 0x823917F0 | size: 0x98 */
void PongNet::AttachGameLogic() {
    constexpr int kSinglesMatch = 0;
    constexpr int kSpectatorMatch = 2;

    void* logic = GetNetworkCoordinator();
    const int mode = GetNetworkMode();
    if (mode == kSinglesMatch) {
        AttachSinglesMatch(rlEvent_Init(logic, 0, lbl_825D3758, lbl_825D4124, 0));
    } else if (mode == kSpectatorMatch) {
        AttachSpectator(rlEvent_Init(logic, 0, lbl_825D3758, lbl_825D6FAC, 0));
    }
}

/** PongNet::OnClientActive @ 0x823919F8 | size: 0x60 */
void PongNet::OnClientActive(PongNet* net, LogicNetworkClient* client) {
    if (net->GetClient() == client) {
        net->RegisterClient();
    }
}

/** PongNet::OnClientReset @ 0x82391A58 | size: 0x60 */
void PongNet::OnClientReset(PongNet* net, LogicNetworkClient* client) {
    constexpr int kMessageHandlers = 0x2E0;   // in the session manager
    if (net->GetClient() != client) {
        return;
    }
    if (client->m_unk20) {
        snNotifyHandler_Unregister(&Field<uint8_t>(g_pLiveManager, kMessageHandlers),
                                   &client->m_messageHandler);
        client->m_messageHandler.m_pManager = nullptr;
        client->m_unk20 = false;
    }
    net->m_clientIndex = kNoClient;
}

// ── PongNet: loading and settings ───────────────────────────────────────────

/** PongNet::WaitForLoading @ 0x82391888 | size: 0x118 */
void PongNet::WaitForLoading() {
    LogicNetworkClient* client = GetClient();
    if (client != m_pClients[kSingles]) {
        return;
    }
    client->vfn_9();
    m_loadingState = kLoadingWaiting;
    do {
        // The original also measures intervals of 1.5 seconds here, without a use.
        Update();
        client->Update();
        pg_SleepYield(16);
    } while (m_loadingState != kLoadingDone);
}

/** PongNet::OnPoliciesChanged @ 0x82391AB8 | size: 0x30 */
void PongNet::OnPoliciesChanged(PongNet* /*net*/) {
    if (g_pLiveManager != nullptr) {
        SetMemberPolicies(g_pLiveManager);
    }
}

/** PongNet::SetConnectionPolicies @ 0x82391AE8 | size: 0x148 */
void PongNet::SetConnectionPolicies(int connection, bool isSpectator) {
    if (GetConnectionStatistics(GetConnections(), connection) == nullptr) {
        return;
    }
    const netPoliciesDerived* policies;
    if (isSpectator) {
        policies = m_isSpectatorLoading ? &m_pTuning->m_spectatorLoadingPolicies
                                        : &m_pTuning->m_spectatorPolicies;
    } else {
        policies = m_loadingThread.IsActive() ? &m_pTuning->m_loadingPolicies
                                              : &m_pTuning->m_inGamePolicies;
    }
    pongnet::SetConnectionPolicies(GetConnections(), connection, policies->m_values);
}

} // namespace pongnet
