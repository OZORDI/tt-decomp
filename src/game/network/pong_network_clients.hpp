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

// ── Gamer  [vtable @ 0x8206E7E0] ───
struct Gamer {
    // ── virtual methods ──
    virtual ~Gamer();                  // [0] @ 0x823b40d8
    virtual void vfn_4();  // [4] @ 0x823b4150
    virtual void vfn_5();  // [5] @ 0x823b48c0
};

// ── pongPresence  [vtable @ 0x82070914] ───
struct pongPresence {
    void**      vtable;           // +0x00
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
