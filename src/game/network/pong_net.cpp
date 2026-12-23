/**
 * pong_net.cpp — the network game as a whole
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_net.hpp"

#include "game/data/gd_game_data.hpp"
#include "game/match/singles_match.hpp"
#include "game/match/spectator_match.hpp"
#include "game/network/pong_live_manager.hpp"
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
#include "xam/xapi.h"

extern void rage_debugLog(const void* format, ...);     // @ 0x8240E6D0, no-op in the shipped game

extern "C" {
extern int32_t g_screenWidth;         // 1 in the image, meaning unknown

void sysMemAllocator_Free(void* block);                                                        // @ 0x82186228
void* CreateSemaphoreA(void* attributes, int32_t initialCount, int32_t maximumCount, const char* name);  // @ 0x82566D28 (was xam_6D28_g), CreateSemaphore
uint32_t rage_RegisterThread(void* function, void* argument, uint32_t stackSize, int32_t priority,
                             const char* name, uint32_t unk8, uint32_t unk9);                  // @ 0x82187FD0
}

namespace pongnet {

namespace {

constexpr int kWaitForever = -1;

bool& IsNetworkReady() {
    return GetMatchSettings()->m_unk14C;
}

bool s_hasMessageIds;      // @ 0x82606561
bool s_hasMessagePools;    // @ 0x82606673
bool s_isMessageHeapReady; // @ 0x826066CA

/** Whether a network game can run: everything was created. Inlined in the original. */
bool HasSessions() {
    return IsNetworkReady() && GetConnections() != nullptr;
}

/** netSessionManager — vtable @ 0x8206BFD8, the live manager with nothing added */
class netSessionManager final : public pongLiveManager {
public:
    ~netSessionManager() override = default;   // [0] @ 0x82391D20
};
} // namespace

// ── NetLoadingThread ────────────────────────────────────────────────────────

/** Part of PongNet::PongNet */
NetLoadingThread::NetLoadingThread()
    : m_hLock(CreateSemaphoreA(nullptr, 1, 1, nullptr)),
      m_hStart(CreateSemaphoreA(nullptr, 0, 1, nullptr)) {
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
            g_pLiveManager->Update();
            Sleep(1);
        }
        sysIpcReleaseSema(m_hStart, 1, nullptr);
    } while (!ReadFlag(m_isStopRequested));
    WriteFlag(m_isStopped);
}

// ── PongNet: life ───────────────────────────────────────────────────────────

/** PongNet::PongNet @ 0x823908C0 | size: 0x23C */
PongNet::PongNet()
    : m_pTuning(new NetTuningData),
      m_pMainClock(new NetTimer),
      m_pBallHits(new NetBallHitManager),
      m_unk44(static_cast<float>(g_screenWidth) - 200.0f) {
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
    g_pLiveManager = new netSessionManager;
    g_pLiveManager->Init();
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
        g_pLiveManager->SetMemberPolicies();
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
    ApplyInitialPolicies();
    m_pUnk50 = rage_Alloc(1);
    IsNetworkReady() = true;
}

/** PongNet::ApplyInitialPolicies @ 0x82391C30 | size: 0xF0 */
void PongNet::ApplyInitialPolicies() {
    GetConnections()->SetPolicies(m_pTuning->m_initialPolicies.m_values);
}

/** PongNet::Shutdown @ 0x82390EE0 | size: 0x1B8 */
void PongNet::Shutdown() {
    g_pLiveManager->Shutdown();
    delete g_pLiveManager;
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
        g_pLiveManager->Update();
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
        GetConnections()->AddHandler(&client->m_messageHandler);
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
    gmLogic* const logic = GetGameLogic();
    const int mode = GetNetworkMode();
    // The original does not look at the results of the casts.
    if (mode == GAME_LOGIC_MATCH) {
        dynamic_cast<gmLogicSinglesMatch*>(logic)->AttachClient();
    } else if (mode == GAME_LOGIC_SPECTATOR) {
        dynamic_cast<gmLogicSpectator*>(logic)->AttachClient();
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
    if (net->GetClient() != client) {
        return;
    }
    if (client->m_unk20) {
        GetConnections()->RemoveHandler(&client->m_messageHandler);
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
    client->QueryLoadingState();
    m_loadingState = kLoadingWaiting;
    do {
        // The original also measures intervals of 1.5 seconds here, without a use.
        Update();
        client->Update();
        Sleep(16);
    } while (m_loadingState != kLoadingDone);
}

/** PongNet::OnPoliciesChanged @ 0x82391AB8 | size: 0x30 */
void PongNet::OnPoliciesChanged(PongNet* /*net*/) {
    if (g_pLiveManager != nullptr) {
        g_pLiveManager->SetMemberPolicies();
    }
}

/** PongNet::SetConnectionPolicies @ 0x82391AE8 | size: 0x148 */
void PongNet::SetConnectionPolicies(int connection, bool isSpectator) {
    if (GetConnections()->GetConnectionPolicies(connection) == nullptr) {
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
    GetConnections()->SetConnectionPolicies(connection, policies->m_values);
}

} // namespace pongnet
