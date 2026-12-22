/**
 * pong_network_clients.hpp — classes of the network code without an implementation
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The names come from the RTTI, the functions from the vtables. Only functions
 * that differ from those of the base class are listed. The base classes and most
 * fields are not known, so the numbers in brackets are the slots in the original
 * and not those the compiler gives these declarations.
 */
#pragma once

#include <cstdint>

// ── PongNet  [vtable @ 0x8206BFC4] ───
struct PongNet {
    // ── virtual methods ──
    virtual ~PongNet();                  // [0] @ 0x82390b00
};

// ── NetTuningData  [vtable @ 0x82071108] ───
struct NetTuningData {
    // ── virtual methods ──
    virtual ~NetTuningData();                  // [0] @ 0x823d0e30
    virtual void RegisterFields();  // [3] @ 0x823d0ff0 (was vfn_3)
    virtual void GetDirectory();  // [6] @ 0x823d0fd0 (was vfn_6)
    virtual void GetFileType();  // [7] @ 0x823d0fe0 (was vfn_7)
};

// ── NetLoadingThread  [vtable @ 0x8207114C] ───
struct NetLoadingThread {
    // ── virtual methods ──
    virtual ~NetLoadingThread();                  // [0] @ 0x823d1338
};

// ── NetBallHitManager  [vtable @ 0x82070DDC] ───
struct NetBallHitManager {
    // ── virtual methods ──
    virtual ~NetBallHitManager();                  // [0] @ 0x823cf788
};

// ── NetTimedMessageSortedQueue  [vtable @ 0x82070D84] ───
struct NetTimedMessageSortedQueue {
    // ── virtual methods ──
    virtual ~NetTimedMessageSortedQueue();                  // [0] @ 0x823cf1f8
};

// ── Gamer  [vtable @ 0x8206E7E0] ───
struct Gamer {
    // ── virtual methods ──
    virtual ~Gamer();                  // [0] @ 0x823b40d8
    virtual void vfn_4();  // [4] @ 0x823b4150
    virtual void vfn_5();  // [5] @ 0x823b48c0
};

// ── pongRemotePlayer  [vtable @ 0x8206C528] ───
struct pongRemotePlayer {
    // ── virtual methods ──
    virtual ~pongRemotePlayer();                  // [0] @ 0x8239c960
    virtual void vfn_2();  // [2] @ 0x8239ca30
    virtual void vfn_3();  // [3] @ 0x8239cbc8
};

// ── pongPresence  [vtable @ 0x82070914] ───
struct pongPresence {
    void**      vtable;           // +0x00
};

// ── netPoliciesDerived  [vtable @ 0x820710FC] ───
struct netPoliciesDerived {
    void**      vtable;           // +0x00
};

// ── EventBase  [vtable @ 0x82070DC4] ───
struct EventBase {
    void**      vtable;           // +0x00
};

// ── EventSwingStart  [vtable @ 0x82070DD0] ───
struct EventSwingStart {
    void**      vtable;           // +0x00
};

// ── SpectatorNetworkClient  [vtable @ 0x82070D14] ───
struct SpectatorNetworkClient {
    // ── virtual methods ──
    virtual ~SpectatorNetworkClient();                  // [0] @ 0x823ca408
    virtual void vfn_2();  // [2] @ 0x823ca530
    virtual void vfn_3();  // [3] @ 0x823ca5e8
    virtual void vfn_4();  // [4] @ 0x823ca628
    virtual void vfn_5();  // [5] @ 0x823ca630
    virtual void vfn_6();  // [6] @ 0x823caa48
    virtual void vfn_7();  // [7] @ 0x823cc3c8
    virtual void PostLoadChildren();  // [22] @ 0x823ca4c8
};

// ── PongNetGameModeManager  [2 vtables — template/MI] ───
struct PongNetGameModeManager {
    // ── virtual methods ──
    virtual ~PongNetGameModeManager();                  // [0] @ 0x8239dd80
    virtual void ScalarDtor(int flags); // [1] @ 0x8239def0
    virtual void vfn_2();  // [2] @ 0x8239df30
    virtual void vfn_3();  // [3] @ 0x8239df80
    virtual void vfn_4();  // [4] @ 0x8239e008
    virtual void vfn_5();  // [5] @ 0x8239e2a0
    virtual void vfn_6();  // [6] @ 0x8239e260
};

// ── PongNetGameModeCoordinator  [vtable @ 0x8206D48C] ───
// Confirmed methods: Reset
struct PongNetGameModeCoordinator {
    // ── virtual methods ──
    virtual ~PongNetGameModeCoordinator();                  // [0] @ 0x8239e428
    virtual void ScalarDtor(int flags); // [1] @ 0x8239e4f0
    virtual void vfn_2();  // [2] @ 0x8239e8e0
    virtual void vfn_5();  // [5] @ 0x8239e9e8
    virtual void vfn_6();  // [6] @ 0x8239eca8
    virtual void GetName();  // [13] @ 0x8239e6b0
    virtual void vfn_14();  // [14] @ 0x8239e7d0
    virtual void vfn_19();  // [19] @ 0x8239e6a8
    virtual void PostLoadProperties();  // [20] @ 0x8239faa8
    virtual void PostLoadChildren();  // [22] @ 0x8239fb40
    virtual void vfn_23();  // [23] @ 0x8239fc30
    virtual void vfn_24();  // [24] @ 0x8239fca0

    // ── non-virtual methods (from debug strings) ──
    void Reset();
    int CheckNetworkStatus();
};

// ── PongNetExhibitionCoordinator  [vtable @ 0x8206D4FC] ───
struct PongNetExhibitionCoordinator {
    // ── virtual methods ──
    virtual ~PongNetExhibitionCoordinator();                  // [0] @ 0x823a41c8
    virtual void vfn_2();  // [2] @ 0x823a53b0
    virtual void vfn_3();  // [3] @ 0x823a4490
    virtual void vfn_5();  // [5] @ 0x823a4258
    virtual void vfn_6();  // [6] @ 0x823a5598
    virtual void vfn_9();  // [9] @ 0x823a58c0
    virtual void vfn_10();  // [10] @ 0x823a5970
    virtual void OnEnter();  // [11] @ 0x823a5978
    virtual void vfn_12();  // [12] @ 0x823a4508
    virtual void vfn_16();  // [16] @ 0x823a4600
    virtual void vfn_17();  // [17] @ 0x823a46c8
    virtual void PostLoadChildren();  // [22] @ 0x823a5f18
    virtual void vfn_23();  // [23] @ 0x823a6030
};

// ── PongNetProxyCoordinator  [vtable @ 0x8206D5DC] ───
struct PongNetProxyCoordinator {
    // ── virtual methods ──
    virtual ~PongNetProxyCoordinator();                  // [0] @ 0x823a6528
};

// ── PongNetRoundRobinCoordinator  [vtable @ 0x8206D56C] ───
struct PongNetRoundRobinCoordinator {
    // ── virtual methods ──
    virtual ~PongNetRoundRobinCoordinator();                  // [0] @ 0x823a03e8
    virtual void vfn_2();  // [2] @ 0x823a1e98
    virtual void vfn_3();  // [3] @ 0x823a09b0
    virtual void vfn_5();  // [5] @ 0x823a04d8
    virtual void vfn_6();  // [6] @ 0x823a2370
    virtual void vfn_9();  // [9] @ 0x823a2778
    virtual void vfn_10();  // [10] @ 0x823a2830
    virtual void OnEnter();  // [11] @ 0x823a2868
    virtual void vfn_12();  // [12] @ 0x823a09e8
    virtual void vfn_15();  // [15] @ 0x823a0b48
    virtual void vfn_16();  // [16] @ 0x823a0b58
    virtual void vfn_17();  // [17] @ 0x823a15a8
    virtual void vfn_18();  // [18] @ 0x823a1868
    virtual void PostLoadProperties();  // [20] @ 0x823a30d0
    virtual void PostLoadChildren();  // [22] @ 0x823a31a0
    virtual void vfn_23();  // [23] @ 0x823a3808
};

// ── SessionMessageRequester  [vtable @ 0x82070AB4] ───
struct SessionMessageRequester {
    // ── virtual methods ──
    virtual ~SessionMessageRequester();                  // [0] @ 0x823c9980
    virtual void Update();  // [4] @ 0x823c9ba0 (was vfn_4)
    virtual void CreateStates();  // [8] @ 0x823c9c40 (was vfn_8)
    virtual void onIsStateChangeOK();  // [13] @ 0x823c9d80 (was GetName)
};

namespace SessionMessageRequesterInner {

// ── SessionMessageRequester::stateAwaitingMessage  [vtable @ 0x82070B8C] ───
struct stateAwaitingMessage {
    // ── virtual methods ──
    virtual void onUpdate();  // [10] @ 0x823ca158 (was vfn_10)
    virtual void onEnterState();  // [11] @ 0x823ca0f8 (was OnEnter)
    virtual void GetName();  // [13] @ 0x823ca1a0
};

// ── SessionMessageRequester::stateIdle  [vtable @ 0x82070AFC] ───
struct stateIdle {
    // ── virtual methods ──
    virtual void onEnterState();  // [11] @ 0x823c9e98 (was OnEnter)
    virtual void onExitState();  // [12] @ 0x823c9ed8 (was vfn_12)
};

// ── SessionMessageRequester::stateRequestingMessage  [vtable @ 0x82070B44] ───
struct stateRequestingMessage {
    // ── virtual methods ──
    virtual void onReset();  // [9] @ 0x823c9f28 (was vfn_9)
    virtual void GetName();  // [13] @ 0x823ca0e8
    virtual void vfn_14();  // [14] @ 0x823ca0d0
};

} // namespace SessionMessageRequesterInner
