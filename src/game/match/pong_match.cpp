/**
 * pong_match.cpp — gmLogicSinglesMatch and its help tip, camera and replay states
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "pong_match_internal.hpp"

// ═════════════════════════════════════════════════════════════════════════════
// gmLogicSinglesMatch::stateHelpTips — HSM state for in-match help tip display
//
// Vtable @ 0x8203131C. Inherits from hsmState.
// State struct layout:
//   +0x00: void** vtable
//   +0x04: void*  m_pHsmContext     — owning HSM context
//   +0x08: void*  m_pParentLogic    — owning gmLogicSinglesMatch instance
//   +0x10: uint8_t m_bTipChanged    — set when a new tip is queued
//   +0x11: uint8_t m_bDismissed     — set after dismiss message sent
// ═════════════════════════════════════════════════════════════════════════════

// External function for stateHelpTips
extern "C" {
    void stateHelpTips_ShowTip(void* self);  // stateHelpTips_AA50 @ 0x8210AA50
}

// ─────────────────────────────────────────────────────────────────────────────
// stateHelpTips::GetName  [vtable slot 13 @ 0x8210AAE8] | size: 0x0C
// Returns the state name string for HSM debugging/identification.
// ─────────────────────────────────────────────────────────────────────────────
const char* stateHelpTips_GetName(void* /*self*/) { // @ 0x8210AAE8
    return "HelpTips";
}

// ─────────────────────────────────────────────────────────────────────────────
// stateHelpTips::OnLeave  [vtable slot 14 @ 0x8210AA40] | size: 0x0C
// Clears the dismissed flag when leaving the state.
// ─────────────────────────────────────────────────────────────────────────────
void stateHelpTips_OnLeave(void* self) { // @ 0x8210AA40
    *(uint8_t*)((char*)self + 17) = 0;
}

// ─────────────────────────────────────────────────────────────────────────────
// stateHelpTips::onEnterState  [vtable slot 11 @ 0x8210A8E8] | size: 0x44
// Enters the help tips state. Calls base OnEnter, clears both flags,
// then immediately shows the first tip.
// ─────────────────────────────────────────────────────────────────────────────
void stateHelpTips_OnEnter(void* self) { // @ 0x8210A8E8
    // Call base OnEnter with param=0
    stateServeBounce_OnEnter(self, 0);

    // Clear flags
    *(uint8_t*)((char*)self + 17) = 0;
    *(uint8_t*)((char*)self + 16) = 0;

    // Show the initial tip
    stateHelpTips_ShowTip(self);
}

// ─────────────────────────────────────────────────────────────────────────────
// stateHelpTips::Update  [vtable slot 10 @ 0x8210A930] | size: 0x7C
// Called each frame. If m_bTipChanged is set, refreshes the tip display
// and clears the flag. Otherwise, if not yet dismissed, sends the dismiss
// message (2138) and sets the dismissed flag.
// ─────────────────────────────────────────────────────────────────────────────
void stateHelpTips_Update(void* self) { // @ 0x8210A930
    char* state = (char*)self;

    // Check if a new tip was queued
    uint8_t tipChanged = *(uint8_t*)(state + 16);
    if (tipChanged != 0) {
        // Refresh the tip display
        stateHelpTips_ShowTip(self);
        *(uint8_t*)(state + 16) = 0;
        return;
    }

    // If already dismissed, nothing more to do
    uint8_t dismissed = *(uint8_t*)(state + 17);
    if (dismissed != 0) {
        return;
    }

    // Send dismiss help tips message (2138) to page group system
    PostPageGroupMessage(2138, 64, 0, nullptr);

    // Mark as dismissed
    *(uint8_t*)(state + 17) = 1;
}

// ═════════════════════════════════════════════════════════════════════════════
// gmLogicSinglesMatch::stateAnticipationCam — HSM state for pre-serve camera
//
// Vtable @ 0x82030E8C. Inherits from hsmState.
// ═════════════════════════════════════════════════════════════════════════════

// ─────────────────────────────────────────────────────────────────────────────
// stateAnticipationCam::GetName  [vtable slot 13 @ 0x82107708] | size: 0x0C
// Returns the state name string for HSM debugging/identification.
// ─────────────────────────────────────────────────────────────────────────────
const char* stateAnticipationCam_GetName(void* /*self*/) { // @ 0x82107708
    return "AnticipationCam";
}


// ═════════════════════════════════════════════════════════════════════════════
// gmLogicSinglesMatch — Singles match state machine
//
// Anchored by the state-transition log string
//   "gmLogicSinglesMatch's next state was %s, is %s"
// and by
//   "gmLogicSinglesMatch::MidGame(): Unknown PointsPerGame enum value = %d"
//
// The class's state family (from RTTI typeinfos) spans 33 sub-states, grouped
// into: setup (stateInit, statePreMatchSync, statePreMatch, statePreGame,
// stateAnticipationCam, statePrePreServe, statePreServeSpectatorSyncState,
// stateServeBounce, stateServe, ...), mid-game (stateReplay, stateReplayNego-
// tiation(PreSync), statePostPoint, statePostPointCS, statePostGame), and
// closure (statePostMatch, statePostTourney, statePostTourneyMovie,
// statePostPostGame, stateSaveDialog, stateUnlockDialog). All substates
// inherit from hsmState and live in the vtable @ 0x82030CC4 family.
//
// Struct layout (fields actually touched by the vfns below):
//   +0x04  uint32_t  m_flags               (or state count?)
//   +0x08  void**    m_stateArray           (array of hsmState*)
//   +0x0c  int32_t   m_currentStateIndex    (-1 == none)
//   +0x1c  float     m_elapsedTotal         (vfn_11 accumulator)
//   +0x20  uint8_t   m_updateReplayTimer
//   +0x24  float     m_elapsedReplay
//   +0x28  float     m_elapsedBonus         (only if state==3)
//   +0x30  void*     m_pNetworkClient       (nullable)
//   +0x34  uint8_t   m_isTrainingDrill      (enables substate 21)
//   +0x36  uint8_t   m_bFlagB
//   +0x38  uint32_t  m_someCounter
// ═════════════════════════════════════════════════════════════════════════════

// Named externs for the match log/error strings (documented anchors)
extern char g_str_gmLogicSinglesMatch_nextState[];       // "gmLogicSinglesMatch's next state was %s, is %s"
extern char g_str_gmLogicSinglesMatch_replayOnEnter[];   // "gmLogicSinglesMatch::stateReplay::onEnterState"

// External helpers referenced by the vfns below (real PPC recomp names)
extern "C" {
    void  singles_Timer_58E0_h(void* self);                 // +0x821058E0
    void  singles_5860(void* self);                         // +0x82105860 (base_onExit chain)
    void  singles_5B70(void* self);                         // +0x82105B70 (base_onEnter chain)
    void  singles_5D38_dispatch(void* self);                // +0x82105D38
    void* SinglesNetworkClient_25D0_v12(void* netClient);   // +0x823D25D0 — network tick
    void  PostGlobalMessage(int msgId, int mask, int argc, void* args); // PostGameMessage @ 0x8225E6E0 (was pg_E6E0)
    void  fsmMachine_SetNextState(void* self, int stateId);
    bool  CanDispatchTrainingEvent_21(void* self, int evtId); // atSingleton_67E0_g @ 0x821067E0
}

// ─────────────────────────────────────────────────────────────────────────────
// gmLogicSinglesMatch::onReset  [slot 10 @ 0x82105AA8] | size: 0x4C
// Mini-destructor / reset hook. Chains base reset + timer reset + clears
// training-drill flags and counters (+44, +54, +56).
// ─────────────────────────────────────────────────────────────────────────────
void gmLogicSinglesMatch_vfn_10(void* self) { // @ 0x82105AA8
    singles_5860(self);                     // base deinit
    singles_5B70(self);                     // timer/serve reset
    singles_Timer_58E0_h(self);             // secondary timer reset
    *(uint8_t*)((char*)self + 44) = 0;
    *(uint8_t*)((char*)self + 54) = 0;
    *(uint32_t*)((char*)self + 56) = 0;
}

// ─────────────────────────────────────────────────────────────────────────────
// gmLogicSinglesMatch::onPostUpdate  [slot 12 @ 0x821057C0] | size: 0x9C
// Per-frame dispatch. If a network client is attached at +0x30, tick it and,
// if its session is positive, run the internal dispatch chain. Also gates a
// "state 21" (training drill) event on m_isTrainingDrill.
// ─────────────────────────────────────────────────────────────────────────────
void gmLogicSinglesMatch_vfn_12(void* self) { // @ 0x821057C0
    void* netClient = *(void**)((char*)self + 48);
    if (netClient != nullptr) {
        // The game returns vtable@0x82030D60 via the v12 helper, effectively
        // (char*)netClient + 0x0D60 — a subobject handled by SinglesNetwork-
        // Client_25D0_v12. Treat as "if tick returned > 0, run dispatch".
        SinglesNetworkClient_25D0_v12((char*)netClient + 3424);
        int32_t tickResult = *(int32_t*)((char*)netClient + 3424);
        if (tickResult > 0) {
            singles_5D38_dispatch(self);
        }
    }

    // Training-drill pipe: +0x34 flag, sub-state index at +0x0C must be [1,19]
    if (*(uint8_t*)((char*)self + 52) != 0) {
        int32_t idx = *(int32_t*)((char*)self + 12);
        if (idx >= 1 && idx < 20) {
            CanDispatchTrainingEvent_21(self, 21);
        }
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// gmLogicSinglesMatch::vfn_13  [slot 13 @ 0x82105AF8] | size: 0x78
// CanTransitionTo(stateId). Rejects out-of-range ids, fast-paths the training-
// drill virtual state (21), then delegates to the current sub-state's
// vtable slot 15 (CanTransitionTo). Accepts state 3 when no sub-state set.
// ─────────────────────────────────────────────────────────────────────────────
bool gmLogicSinglesMatch_vfn_13(void* self, int stateId) { // @ 0x82105AF8
    int32_t stateCount = *(int32_t*)((char*)self + 4);
    if (stateId >= stateCount) {
        return false;
    }

    // Training-drill virtual state
    if (*(uint8_t*)((char*)self + 52) != 0 && stateId == 21) {
        return true;
    }

    int32_t curIdx = *(int32_t*)((char*)self + 12);
    if (curIdx != -1) {
        void** stateArray = *(void***)((char*)self + 8);
        void* curState = stateArray[curIdx];
        if (curState != nullptr) {
            void** vt = *(void***)curState;
            typedef bool (*CanTransFn)(void*, int);
            return ((CanTransFn)vt[15])(curState, stateId);
        }
    }

    // No active state: only allow transition to state 3 (stateAnticipationCam)
    return stateId == 3;
}

// ─────────────────────────────────────────────────────────────────────────────
// gmLogicSinglesMatch::vfn_20  [slot 20 @ 0x82106788] | size: 0x58
// Teardown / "force exit" hook. If a network client is attached, posts
// event 14372 (MSG_NETWORK_FORCE_EXIT) and nulls the +0x30 pointer.
// ─────────────────────────────────────────────────────────────────────────────
void gmLogicSinglesMatch_vfn_20(void* self) { // @ 0x82106788
    if (*(void**)((char*)self + 48) != nullptr) {
        uint32_t arg = 1;
        PostGlobalMessage(14372, 0, 1, &arg);
        *(void**)((char*)self + 48) = nullptr;
    }
}

extern void* g_pBallPredictManager;     // @ 0x8271A2F8
extern void* g_pPostPointMgr;           // @ 0x8271A2FC
extern void* g_pStatsMgr;               // @ 0x8271A324
extern void* g_pCameraMgr;              // @ 0x8260641C
extern uint32_t g_pReplayMgr;           // @ 0x8271A2EC  guest address of the game data block
extern uint8_t g_pauseFlag;             // @ 0x82606670

extern "C" void stateReplay_B320_fallback(void* self);      // @ 0x8210B320  leaves the state again
extern void game_76A8(void* unk, void* entry);              // @ 0x821676A8
extern void util_CE00(void* gameData);                      // @ 0x821CCE00

namespace {

struct ReplayStateView {
    uint8_t m_unk00[0x10];
    uint8_t m_bReplaying;               // +0x10
    uint8_t m_unk11[3];                 // +0x11
};

// The replay part of the game data block. A guest structure: all pointers in
// it are 32-bit.
struct ReplayDataView {
    uint8_t m_unk00000[0x68CF4];
    uint32_t m_unk68CF4;                // +0x68CF4
    uint8_t m_unk68CF8;
    uint8_t m_unk68CF9;                 // +0x68CF9
    uint8_t m_unk68CFA;
    uint8_t m_unk68CFB;                 // +0x68CFB
    uint8_t m_unk68CFC;                 // +0x68CFC
    uint8_t m_unk68CFD;
    uint8_t m_unk68CFE;                 // +0x68CFE
    uint8_t m_unk68CFF;
    uint32_t m_unk68D00;                // +0x68D00
    uint8_t m_unk68D04[0x0C];
    uint32_t m_entryList;               // +0x68D10  { entries of 16 bytes, u16 count }
};
static_assert(offsetof(ReplayDataView, m_entryList) == 0x68D10, "replay data layout");

template <typename T>
T* FromGuest(uint32_t address) {
    return reinterpret_cast<T*>(static_cast<uintptr_t>(address));
}

template <typename T>
T& FieldAt(void* object, int offset) {
    return *reinterpret_cast<T*>(static_cast<uint8_t*>(object) + offset);
}

}  // namespace

/**
 * gmLogicSinglesMatch::stateReplay::onEnterState @ 0x8210AFD0 | size: 0x168
 *
 * The original computes the entry address the same way when the list is empty
 * or m_unk68CFE is set, giving the 16 bytes in front of the list. Kept.
 */
void gmLogicSinglesMatch_stateReplay_OnEnter(void* self) {
    ReplayStateView* const state = static_cast<ReplayStateView*>(self);

    stateServeBounce_OnEnter(self, 0);
    PostGlobalMessage(0x850, 0x40, 0, nullptr);

    const bool hasReplay = FieldAt<uint8_t>(g_pPostPointMgr, 0x1D) != 0;
    state->m_unk11[0] = 0;
    state->m_unk11[1] = 0;
    state->m_unk11[2] = 0;
    g_pauseFlag = 0;
    game_3860(g_pBallPredictManager, 1, "gmLogicSinglesMatch::stateReplay::onEnterState");

    if (!hasReplay) {
        state->m_bReplaying = 0;
        stateReplay_B320_fallback(self);
        return;
    }

    ReplayDataView* const data = FromGuest<ReplayDataView>(g_pReplayMgr);
    if (!data->m_unk68CFB) {
        uint32_t entryCount = 0;
        if (!data->m_unk68CFE && data->m_entryList != 0) {
            entryCount = *FromGuest<uint16_t>(data->m_entryList + 4);
        }
        const uint32_t entries = *FromGuest<uint32_t>(data->m_entryList);
        game_76A8(FieldAt<void*>(g_pCameraMgr, 0x2C), FromGuest<void>(entries + entryCount * 16 - 16));
    }
    if (data->m_unk68CFC) {
        data->m_unk68D00 = FieldAt<uint32_t>(g_pStatsMgr, 0x110);
    }
    util_CE00(data);
    if (data->m_unk68CF9) {
        data->m_unk68CF4 = 1;
    }

    state->m_bReplaying = 1;
    FieldAt<uint8_t>(g_pPostPointMgr, 0x25) = 1;
}

extern void game_7750(void* ballPrediction, const char* caller);    // @ 0x821D7750  "BallPredictData::Reset()"

/**
 * game_3860 @ 0x821D3860 | size: 0x84
 *
 * Clears the ball prediction kept at +0x14 of the object at 0x8271A2F8. It then
 * stores a member function pointer in it: this object and the empty function.
 */
void game_3860(void* gameState, int, const char* caller) {
    struct Callback {
        uint32_t m_object;
        uint32_t m_function;
        uint32_t m_adjustment;
        uint32_t m_size;
    };
    const uint32_t kEmptyFunction = 0x8240E6D0;     // guest address

    game_7750(FieldAt<void*>(gameState, 0x14), caller);
    FieldAt<Callback>(FieldAt<void*>(gameState, 0x14), 0x27E8) = {
        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(gameState)), kEmptyFunction, 0, 4
    };
}
