/**
 * pong_misc.hpp — Umbrella header for the small game classes
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The classes with their own source files are in the headers included below.
 * What remains here is one-off declarations, most of them known only from their
 * vtables: `vfn_N` is a slot whose purpose has not been worked out.
 */
#pragma once

#include <stdint.h>

#include "asset_versions.hpp"
#include "cal_movie_player.hpp"
#include "msg_msg_sink.hpp"
#include "pong_player_fields.hpp"
#include "pong_save_file.hpp"

// ── NetMatchTimer  [vtable @ 0x8206C4B4] ──────────────────────────
struct NetMatchTimer {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~NetMatchTimer();                  // [0] @ 0x8239c318
    virtual void ScalarDtor(int flags); // [1] @ 0x8239c3d0
    virtual void vfn_2();  // [2] @ 0x8239c4e8
    virtual void vfn_3();  // [3] @ 0x8239c568
};

namespace Timer {

// ── Timer::sAlerts  [vtable @ 0x8203F258] ──────────────────────────
struct sAlerts {
    void**      vtable;           // +0x00
};

} // namespace Timer

// ── TimerAlert  [vtable @ 0x82030CB8] ──────────────────────────
struct TimerAlert {
    void**      vtable;           // +0x00
};

// ── aiPlayer  [vtable @ 0x8203A83C] ──────────────────────────
struct aiPlayer {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~aiPlayer();                  // [0] @ 0x821a02f0
};

// ── aiSpin  [vtable @ 0x8203A904] ──────────────────────────
struct aiSpin {
    void**      vtable;           // +0x00
};

struct cellData {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~cellData();                  // [0] @ 0x8240f9a0
    virtual void PostLoadProperties();  // [2] @ 0x8240bfb0 (was vfn_2)
    virtual void IsType();              // [20] @ 0x8240beb8 (was PostLoadProperties)
    virtual void RegisterFields();  // [21] @ 0x8240bf00 (was Validate)
    virtual void GetTypeName();       // [22] @ 0x8231f2a8 (was PostLoadChildren)
};

// ── ctxManager  [vtable @ 0x8204EB50] ──────────────────────────
struct ctxManager {
    void**      vtable;           // +0x00
};

// ── fontData  [vtable @ 0x820765F4] ──────────────────────────
struct fontData {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void PostLoadProperties();  // [2] @ 0x8240bdf0 (was vfn_2)
    virtual void IsType();              // [20] @ 0x8240bcc0 (was PostLoadProperties)
    virtual void RegisterFields();  // [21] @ 0x8240bd08 (was Validate)
    virtual void GetTypeName();       // [22] @ 0x8231f1f8 (was PostLoadChildren)

    // ── fontData::xmlNodeStructFaceType  [vtable @ 0x82076658] ──
    struct xmlNodeStructFaceType {
        void**      vtable;           // +0x00
        virtual void GetNames();  // [5] @ 0x8240bcb0 (was vfn_5)
    };
};

// ── fsmMachine  [vtable @ 0x8204DD14] ──────────────────────────
// mc_memcard.hpp declares the same class; the two layouts must stay equal.
struct fsmMachine {
    int32_t     m_stateCount;     // +0x04
    void**      m_ppStates;       // +0x08  owned array

    virtual ~fsmMachine();        // [0] @ 0x82222758, body @ 0x822227A8
};

// ── listData  [vtable @ 0x8204C434] ──────────────────────────
struct listData {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~listData();                  // [0] @ 0x822184f0
    virtual void PostLoadChildren();  // [3] @ 0x822185e0 (was vfn_3)
    virtual void IsType();              // [20] @ 0x822184a8 (was PostLoadProperties)
    virtual void RegisterFields();  // [21] @ 0x82218558 (was Validate)
    virtual void GetTypeName();       // [22] @ 0x821e0fc0 (was PostLoadChildren)
};

// ── listItemData  [vtable @ 0x8204C3A4] ──────────────────────────
struct listItemData {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~listItemData();                  // [0] @ 0x822182f0
    virtual void PostLoadProperties();  // [2] @ 0x82218440 (was vfn_2)
    virtual void IsType();              // [20] @ 0x822182a8 (was PostLoadProperties)
    virtual void RegisterFields();  // [21] @ 0x82218340 (was Validate)
    virtual void GetTypeName();       // [22] @ 0x821e0f00 (was PostLoadChildren)
};

// listItemData::xmlNodeStructColType is a nested class; declared separately to avoid name conflict
struct listItemData_xmlNodeStructColType {
    void**      vtable;           // +0x00
    virtual void GetNames();  // [5] @ 0x82218298 (was vfn_5)
};

// ── pongBinkMovie  [vtable @ 0x82060B94] ──────────────────────────
struct pongBinkMovie {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void vfn_2();  // [2] @ 0x82317750
    virtual void vfn_4();  // [4] @ 0x82317838
    virtual void vfn_7();  // [7] @ 0x82317a10
    virtual void vfn_8();  // [8] @ 0x82317a70
    virtual void vfn_10();  // [10] @ 0x82317b28
    virtual void OnEnter();  // [11] @ 0x82317b48
    virtual void vfn_12();  // [12] @ 0x82317b68
    virtual void GetName();  // [13] @ 0x82317b70
    virtual void vfn_14();  // [14] @ 0x82317b80
    virtual void vfn_15();  // [15] @ 0x82317b88
    virtual void vfn_16();  // [16] @ 0x82317b90
    virtual void vfn_17();  // [17] @ 0x82317bb0
    virtual void vfn_18();  // [18] @ 0x82317ba0
    virtual void vfn_19();  // [19] @ 0x82317bc0
    virtual void PostLoadProperties();  // [20] @ 0x82317bc8
    virtual void Validate();  // [21] @ 0x82317d20
    virtual void PostLoadChildren();  // [22] @ 0x82317dd0
};

// ── pongMovie  [vtable @ 0x82060A8C] ──────────────────────────
struct pongMovie {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~pongMovie();                  // [0] @ 0x82316e80
    virtual void vfn_2();  // [2] @ 0x82316fa0
    virtual void vfn_3();  // [3] @ 0x82316cd8
};

// ── pongXMVMovie  [vtable @ 0x82060AF4] ──────────────────────────
struct pongXMVMovie {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void vfn_4();  // [4] @ 0x82316fe8
    virtual void vfn_5();  // [5] @ 0x82317168
    virtual void vfn_6();  // [6] @ 0x82317258
    virtual void vfn_7();  // [7] @ 0x823172a8
    virtual void vfn_8();  // [8] @ 0x823172f8
    virtual void vfn_9();  // [9] @ 0x823173b0
    virtual void vfn_10();  // [10] @ 0x823173d0
    virtual void OnEnter();  // [11] @ 0x823173d8
    virtual void vfn_12();  // [12] @ 0x823173e0
    virtual void GetName();  // [13] @ 0x823173e8
    virtual void vfn_14();  // [14] @ 0x823173f8
    virtual void vfn_15();  // [15] @ 0x82317410
    virtual void vfn_16();  // [16] @ 0x82317428
    virtual void vfn_19();  // [19] @ 0x82317438
    virtual void PostLoadProperties();  // [20] @ 0x82317440
    virtual void Validate();  // [21] @ 0x823174c8
    virtual void PostLoadChildren();  // [22] @ 0x82317530
};

// ── io  [no vtable] ──────────────────────────
// Input/output state manager
struct io {
    uint8_t _pad[33];              // +0x00
    uint8_t m_stateFlag1;          // +0x21 (33)
    uint8_t m_stateFlag2;          // +0x22 (34)
};

// Global loop object structure (referenced by io functions)
struct LoopObject {
    uint8_t _pad[496];             // +0x00
    int m_counter;                 // +0x1F0 (496)
    uint8_t _pad2[80];             // +0x1F4
    uint8_t m_pauseFlag;           // +0x240 (576)
    uint8_t _pad3;                 // +0x241
    uint8_t m_activeFlag;          // +0x242 (578)
};

// External declarations
extern LoopObject* g_pShell;        // @ 0x825EAB30
extern void* g_creditsRoll;         // @ 0x8271A358

// Function declarations
void io_ProcessStateTransition(io* self);           // @ 0x822F9B88
uint8_t io_ExecuteStateAction(io* self);            // @ 0x822F9E30 - returns success flag
void CreditsRoll_Deactivate(void* roll, int a, int b);  // @ 0x8222AAF8

/** Starts the state machine at +0x408 of ctx in its sync state; see pong_misc.cpp. @ 0x823961F0 */
void StartFromSyncState(void* ctx, uint32_t param, float time, const char* name);
