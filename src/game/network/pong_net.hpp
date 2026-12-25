/**
 * pong_net.hpp — the network game as a whole
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "game/network/pong_net_client.hpp"
#include "rage/data/dat_base.hpp"

class NetTuningData;

extern void* g_pPongNet;                    // @ 0x8271A328

class NetBallHitManager;
struct NetTimedMessageSortedQueue;
class PongNetGameModeManager;
struct NetTimer;

/** Clocks that both machines keep equal. */
enum ClockIndex : int {
    kMatchClock = 0,
    kSessionClock = 1,   // runs in the lobby, too
};

/**
 * NetLoadingThread — vtable @ 0x8207114C
 *
 * Updates the session manager while the game loads, when nothing else does.
 */
class NetLoadingThread : public rage::datBase {
public:
    NetLoadingThread();                      // part of 0x823908C0
    ~NetLoadingThread() override;            // [0] @ 0x823D1338, body @ 0x823D1388

    /** True while this thread and not the game loop updates the network. */
    bool IsActive() const;                   // inlined in the original
    void Start();                            // inlined in the original
    void Stop();                             // inlined in the original

    bool     m_isActive = false;             // +0x04
    bool     m_isStopRequested = false;      // +0x05
    bool     m_isStopped = false;            // +0x06
    int32_t  m_stackSize = 0x20000;          // +0x08
    void*    m_pReservedMemory = nullptr;    // +0x0C  freed at the end, but never set
    void*    m_hLock;                        // +0x10  semaphore for the three flags
    void*    m_hStart;                       // +0x14  semaphore, taken for each round of the loop

private:
    static void ThreadMain(void* thread);    // @ 0x823D1320
    void Run();                              // @ 0x823D1448
    bool ReadFlag(const bool& flag) const;   // inlined in the original
    void WriteFlag(bool& flag);              // inlined in the original
};

/** PongNet — vtable @ 0x8206BFC4. The game has one, g_pPongNet @ 0x8271A328. */
class PongNet : public rage::datBase {
public:
    static constexpr int kClientCount = 2;
    static constexpr int kClockCount = 2;
    static constexpr int kNoClient = -1;

    /** Indices of m_pClients. */
    enum Client : int { kSingles = 0, kSpectator = 1 };

    /** Values of m_loadingState. Known from the function that waits for the last. */
    enum LoadingState : int32_t { kLoadingStarted = 1, kLoadingWaiting = 2, kLoadingDone = 3 };

    static PongNet* Get() { return static_cast<PongNet*>(g_pPongNet); }

    PongNet();                               // @ 0x823908C0
    ~PongNet() override;                     // [0] @ 0x82390B00, body @ 0x82390B50
    virtual void Init();                     // [1] @ 0x82390C28
    virtual void Shutdown();                 // [2] @ 0x82390EE0

    /** Advances the clocks, once per frame. @ 0x82391098 */
    void UpdateClocks();
    /** Updates the session manager and everything here. Does nothing while the loading thread does. @ 0x82391218 */
    void Update();

    /** Client in use, null without one. It gets the messages from now on. @ 0x82391378 */
    LogicNetworkClient* GetClient();
    /** Resets the client in use if it is another one. @ 0x82391410 */
    LogicNetworkClient* SetClient(int index);
    /** Connects the running match with the client that fits it. @ 0x823917F0 */
    void AttachGameLogic();

    /** Returns when the other machine has loaded, too. @ 0x82391888 */
    void WaitForLoading();
    /** Gives all connections the policies that hold until a match starts. The name is ours. @ 0x82391C30 */
    void ApplyInitialPolicies();
    /** Settings that a connection needs in the present part of the game. @ 0x82391AE8 */
    void SetConnectionPolicies(int connection, bool isSpectator);

    /** Sets a clock to the time of the other machine if that improves it. @ 0x82391570 */
    void SyncMatchTimer(ClockIndex index, bool force, const netClockTime& time);
    /** Time of a clock as text, for debug output. @ 0x82391480 */
    const char* FormatCurrentTime(ClockIndex index);

    // The first message of its type that waits in the match clock.
    PongNetMessage* FindPendingHitMessage();     // @ 0x82399478
    void RemovePendingHitMessage();              // @ 0x823994F0
    void RemovePendingTerminateRally();          // @ 0x82398668

    NetTuningData*              m_pTuning;                  // +0x04
    PongNetGameModeManager*     m_pGameModes = nullptr;     // +0x08
    NetTimedMessageSortedQueue* m_pClocks[kClockCount];     // +0x0C  the match clock is the first
    NetTimer*                   m_pMainClock;               // +0x14
    NetBallHitManager*          m_pBallHits;                // +0x18
    LogicNetworkClient*         m_pClients[kClientCount];   // +0x1C
    int32_t                     m_clientIndex = kNoClient;  // +0x24
    NetLoadingThread            m_loadingThread;            // +0x28
    int32_t                     m_loadingState = 0;         // +0x40
    float                       m_reservedAfterLoadingState;  // +0x44  width of the screen - 200, purpose unknown
    float                       m_reservedBeforeSpectatorFlag = 200.0f;  // +0x48  purpose unknown
    bool                        m_isSpectatorLoading = false;   // +0x4C
    void*                       m_pReservedByte = nullptr;  // +0x50  one byte, allocated by Init

private:
    static void OnClientActive(PongNet* net, LogicNetworkClient* client);   // @ 0x823919F8
    static void OnClientReset(PongNet* net, LogicNetworkClient* client);    // @ 0x82391A58
    static void OnPoliciesChanged(PongNet* net);                            // @ 0x82391AB8
    void RegisterClient();                   // inlined in the original
};

/** Creates the ids of the messages and the heap for them. @ 0x82413078 */
void InitMessages(uint32_t heapSize);
