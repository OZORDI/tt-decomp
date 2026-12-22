/**
 * pong_game_internal.hpp — declarations shared by the pongGameContext files
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "pong_game.hpp"

#include <stdint.h>
#include <cstring>

// Forward declarations for external dependencies
extern "C" {
    extern "C" void rage_free(void* ptr);
    void pongPlayer_ADE8_p42(void* r3, uint32_t r4, void* base);
    void rage_DebugLog(void* r3, const char* format, ...);
    void gdGameData_CalculateVariation(void* gdData, uint32_t r4, uint32_t r5, uint32_t r6, int32_t r7);
    void* pg_C2A0_g(void* r3, uint32_t r4);
    void game_7208(void* r3);
    void PongNetExhibitionCoordinator_2BA8_g(void* r3);
    // atSingleton lookup — reads/writes a slot into sp+112 via r5 out-ptr.
    // Signature matches raw ppcrecomp trampoline: (this, key, outSlot).
    void atSingleton_E998_g(void* r3, const char* key, void* outSlot);

    // ── helpers used by the 7 true vtable slots (lifted in this pass) ──
    void  atSingleton_ECE0_h(void* ctx);                          // @ 0x8227ECE0
    extern "C" int   io_Input_poll_9D68(void* inputObj);                     // @ 0x821C9D68
    void  util_9F28(void* arg);                                   // @ 0x82199F28
    void  pg_A070_h(void* arg);                                   // @ 0x8219A070
    void  atSingleton_5A68_h(void* a, void* b);                   // @ 0x821B5A68
    void  atSingleton_A600_h(void* arg, float f);                 // @ 0x8240A600
    void  pongGameContext_A070(void* guardRec);                   // @ 0x823DA070
    // pongGameContext_6970_h defined in this file below (uses pongGameContext fields).
    bool  pongGameContext_CEE8_wrh(void* data);                   // @ 0x821CCEE8
    void  pongLerpQueue_C838_g(void* list);                       // @ 0x821CC838
    void  util_D0F8(void* state, void* slot, void* minVec, void* maxVec, void* gridVec);  // @ 0x821CD0F8
    void  pongShadowMap_2700_g(void);                             // @ 0x82312700
    void  pongCameraMgr_6280_g(void* mgr);                        // @ 0x82166280
    void  SinglesNetworkClient_1330_g(void* client, void* state); // @ 0x82421330

    // ── helpers for Process cascade handlers (this pass) ──
    void     game_7858(void* event);                              // @ 0x823D7858 — ReadyUp forward
    extern "C" void     nop_8240E6D0(void* r3, ...);                         // @ 0x8240E6D0 — debug/log sink
    uint32_t atSingleton_D070_g(void* ctx, uint32_t r4, uint32_t r5);  // @ 0x822ED070 — bit-query
    void     atSingleton_CBE0_g(void* r3, void* event, void* arg, int r6, int r7, int r8, void* payload);  // @ 0x822ECBE0 — UI modal enqueue (big argpack)
    void     atSingleton_CB90_g(void* r3);                        // @ 0x822ECB90 — finish UI enqueue
    uint32_t util_CF10(void* coord);                              // @ 0x823ACF10 — tourney join probe
}

// External globals
extern void* g_input_obj_ptr;          // @ 0x825eab28
extern void* g_pongCharViewData;       // @ 0x8271A330 — character-select view state
extern void* g_pongMatchLogicContext;  // @ 0x8271A338 — match-logic arg passed to game_7208
extern void* g_pongNetExhibitionCoord; // @ 0x8271A7B0 — net exhibition coordinator singleton
extern int   g_pongMenuPendingState;   // @ 0x825C9A6C — pending sub-menu state (2 = net exhibition)
extern const float kFloatZero;         // @ 0x8202D110 — shared 0.0f rodata constant

// Globals additionally referenced by the 7 lifted vtable slots.
extern void* g_SinglesMatchLogic;      // @ 0x8271A2F0 — match-logic singleton
extern void* g_pongCameraMgr;          // @ 0x8260641C — camera manager
extern int32_t g_pongGlobalMode;       // @ 0x826064C0 — shadow-map gate (==1 ⇒ netclient branch)
extern void* g_pSceneRenderObj;        // @ 0x82606410 — scene-render singleton
extern void* g_pongShadowCfg;          // @ 0x82606524 — shadow config block

// hsmState — opaque child-state type used by m_pLocalPlayerState /
// m_pNetworkClientState / m_pSpectatorState; we only ever index its vtable.
struct hsmState {
    void** vtable;
};

// pongGameState_view — opaque view onto m_pGameState used by the
// ShouldTickGameplay() helper. The flag bytes live at +0x89/+0x8A.
struct pongGameState_view {
    uint8_t  _pad[137];
    uint8_t  m_bFlagA;   // +0x89 (137)
    uint8_t  m_bFlagB;   // +0x8A (138)
};

// ── pongGameStateData ─ file-local view onto the per-context "state blob"
// pointer that the Process cascade threads through `*(this + 4)` (captured
// via `lwz rX, 4(r25)` in the recomp). This is NOT the HSM state class
// `pongGameState` declared in pong_game.hpp — that class has a 5-slot
// public vtable (Init/OnEnter/OnExit/GetName/ProcessInput) and is the HSM
// state type, whereas the blob at `*(this + 4)` is a per-match transient
// carrying the menu accept/back/cancel flags, the char-variation clamp
// float, and the atStringHash "i" stash.
//
// Kept file-local rather than promoted to a header member for three reasons:
//   1) The recomp reads *(this + 4), which falls inside the opaque primary-
//      base payload (`_opaqueBase[16]` @ +0x04..+0x13). Promoting would
//      require tearing apart that opaque payload across every function in
//      the file — risky while 10 other agents are touching adjacent code.
//   2) No other file (checked via grep pongGameState_view / pongGameStateData)
//      reaches into these byte offsets — the view is genuinely dispatch-local.
//   3) The pongGameState header struct maps a DIFFERENT runtime class: an
//      HSM state object whose vtable is at 0x82071AA4. Unioning this view
//      on top would conflate two RTTI classes.
//
// Layout mirrors the raw PPC offsets observed in Process cascade:
//   +0x00 vtable word, +0x04 HSM context ptr, +0x0C clamp float,
//   +0x10 hash stash, +0x15/16/17 the three menu flags.
struct pongGameStateData {
    uint32_t vtable;                 // +0x00
    void*    m_pHsmContext;          // +0x04 — owning HSM context (vfn slot +0x10)
    uint32_t _pad08;                 // +0x08
    float    m_fCharVarClampMax;     // +0x0C — char-variation clamp (msgId 0x80D)
    uint32_t m_uHashStash;           // +0x10 — atStringHash "i" stash (msgId 0x86D)
    uint8_t  _pad14;                 // +0x14
    uint8_t  m_bMenuAccept;          // +0x15 — accept flag (0x2027/0x3831/etc)
    uint8_t  m_bMenuBack;            // +0x16 — back   flag (0x85C/0x85D/0x2027)
    uint8_t  m_bMenuCancel;          // +0x17 — quit-confirm flag (0x85D)
};

// Helper: chase the state-blob pointer the recomp reads via `lwz rX, 4(r25)`.
// Kept inline + static so dispatch hot-path stays cheap. All handler bodies
// that previously reached through `m_pGameState` (the HSM state field at
// +0x1C) were actually reaching the wrong field; this helper makes the
// intent explicit and lets us rename later without touching every caller.
inline pongGameStateData* getStateBlob(pongGameContext* self) {
    // `_opaqueBase[16]` spans +0x04..+0x13; the first uint32_t within is the
    // per-match state-blob pointer. Read it without an aliasing cast.
    uint8_t* rawBase = reinterpret_cast<uint8_t*>(self);
    uint32_t ptrVal  = *reinterpret_cast<uint32_t*>(rawBase + 4);
    return reinterpret_cast<pongGameStateData*>(static_cast<uintptr_t>(ptrVal));
}

// ────────────────────────────────────────────────────────────────────────────
// Character-select view data at g_pongCharViewData (0x8271A330).
// Floats +52..+72 are per-slot variation state zeroed by msg 2060.
struct pongCharViewData {
    uint8_t  _pad_00[52];         // +0x00..+0x33
    float    m_aSlotState[6];     // +52, +56, +60, +64, +68, +72
};
static_assert(sizeof(pongCharViewData) >= 76, "pongCharViewData layout");

// ────────────────────────────────────────────────────────────────────────────
// Input / session singleton at g_input_obj_ptr (0x825EAB28).
// Only the fields touched by these handlers are typed.
struct pongInputObj {
    uint8_t  _pad_00[0x08];        // +0x00
    int32_t  m_iSessionState;      // +0x08 — 3 = in-session menu, 5 = leaving
    uint8_t  _pad_0C[0x0C];        // +0x0C
    uint8_t  m_bSuspended;         // +0x18 — nonzero: swallow menu-navigation events
    uint8_t  _pad_19[0x02];        // +0x19
    uint8_t  m_bJoinPathBlocked;   // +0x1B (27) — 0x2019 secondary gate
    uint8_t  _pad_1C[0x03];        // +0x1C
    uint8_t  m_bCharVarFlag;       // +0x1F (31) — 0x80D toggle-once flag
    uint8_t  _pad_20[0x08];        // +0x20
    uint32_t m_uSelectedSlot;      // +0x28 (40) — UI-selected slot (published by 0x80C)
    uint8_t  _pad_2C[0x04];        // +0x2C
    int32_t  m_iLeaveState;        // +0x30 (48) — 2=ReadyUp, 5=QuitConfirm
    uint8_t  _pad_34[0x11A];       // +0x34..+0x14D
    uint8_t  m_bStateAllowReady;   // +0x14E (334) — kJoinFromHud gate
    uint8_t  _pad_14F[0x05];       // +0x14F..+0x153
    uint32_t m_uStateFlag340;      // +0x154 (340) — kJoinFromHud gate #2
};
// No offsetof asserts — PPC-native offsets are documented in the field comments.
// 64-bit host void* would perturb the numbers anyway.

// pongGameContext struct + static_asserts live in pong_game.hpp (skeleton,
// included above). Only method bodies + file-local globals follow.

// Extra SDA/data globals referenced by the lifted vtable slots.
extern void* lbl_8271A2EC;   // shadow/mode table root
extern void* lbl_8271A2F0;   // match-logic singleton root
extern void* lbl_8271A308;   // UI-tick singleton
extern void* lbl_8271A31C;   // shadow-config arg
extern void* lbl_8271A2F8;   // lerp-queue state handle
