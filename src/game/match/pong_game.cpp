/**
 * pong_game.cpp — Game state and context management
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Core game state machine and context classes that manage:
 * - Game state transitions (pongGameState)
 * - Game context and message processing (pongGameContext)
 * - Main game object (pongGame)
 *
 * These classes form the backbone of the game's state management system,
 * handling UI messages, input events, and game flow control.
 *
 * pongGameState vtable layout (HSM base state class):
 *   [0]  ~pongGameState()
 *   [10] Init()
 *   [11] OnEnter(int prevStateIdx)
 *   [12] OnExit(int nextStateIdx)
 *   [13] GetName() — returns const char* state name
 *   [14] ProcessInput()
 *
 * pongGameContext vtable layout (game context / message processor):
 *   [0]  ~pongGameContext()
 *   [12] OnExit()
 *   [14] ProcessInput()
 *   [16] OnUpdate()
 *   [17] OnRender()
 *   [18] OnShutdown()
 *   [22] PostLoadChildren()
 */

#include "pong_game_internal.hpp"

// ────────────────────────────────────────────────────────────────────────────
// pongGameState / pongGameContext / pongGame — declared in pong_game.hpp
// (skeleton, included above). Only non-virtual method bodies live here.
// ────────────────────────────────────────────────────────────────────────────

/**
 * pongGameState::GetName  @ 0x823D5318 | size: 0xc
 *
 * Returns the state's name string (.rdata @ 0x82071844). Emitted as a
 * plain extern-C symbol so the skeleton's pure-virtual slot [13] can
 * resolve without pulling a full vtable implementation.
 */
extern "C" const char* pongGameState_GetName() {
    return "pongGameState";
}

// ────────────────────────────────────────────────────────────────────────────
// pongGameContext — Game context and message processor
// @ vtable 0x82071AEC (primary), 0x82071B50 (secondary - multiple inheritance)
//
// The struct itself is declared in pong_game.hpp (included above); only
// method bodies + file-local view types belong here.
// ────────────────────────────────────────────────────────────────────────────

// ────────────────────────────────────────────────────────────────────────────
// 7 true vtable slots — lifted from 0x823D5328..0x823D5AE8
// ────────────────────────────────────────────────────────────────────────────

/**
 * pongGameContext::Dtor  [0]  @ 0x823D5328 | size: 0x60
 *
 * MI-aware destructor. Writes the primary vtable stamp at +0x00 and the
 * secondary at +0x14 (with a transient intermediate stamp stored first;
 * the two-store sequence at +20 is bit-exact to the original). When the
 * low bit of `flags` is set, hands the object back to rage_free.
 *
 * Stamp encodings (from lis/addi pairs):
 *   0x82072B54  primary stamp   (-32249, +6992)
 *   0x82027B54  intermediate    (-32254, +31540)  — transient
 *   0x820776C4  secondary stamp (-32254, +30404)
 */
void pongGameContext::Dtor(int flags) {
    // Guest VAs stored as uint32_t in the layout; method body records the
    // transient→final vtable stamps exactly as the PPC recomp emits them.
    m_vtableSecondary = 0x82027B54u;  // transient
    m_vtableSecondary = 0x820776C4u;  // final
    vtable            = 0x82072B54u;

    if ((flags & 0x1) != 0) {
        rage_free(this);
    }
}

/**
 * pongGameContext::OnExit  [12]  @ 0x823D5388 | size: 0xB4
 *
 * Tears down the three child HSM-state members (local player / network
 * client / spectator). Each child's slot-0 dtor is invoked with the
 * "also free" flag (r4=1); the slot is then nulled. After the children
 * are gone, atSingleton_ECE0_h de-registers the gameState and rage_free
 * releases the gameState slot.
 */
void pongGameContext::OnExit() {
    // Each child field is a guest VA (uint32_t). Cast back to hsmState* to
    // walk its host-visible vtable, matching the PPC recomp semantics.
    if (m_pLocalPlayerState != 0) {
        hsmState* child = reinterpret_cast<hsmState*>(static_cast<uintptr_t>(m_pLocalPlayerState));
        using DtorFn = void(*)(hsmState*, int);
        reinterpret_cast<DtorFn>(child->vtable[0])(child, 1);
    }
    m_pLocalPlayerState = 0;

    if (m_pNetworkClientState != 0) {
        hsmState* child = reinterpret_cast<hsmState*>(static_cast<uintptr_t>(m_pNetworkClientState));
        using DtorFn = void(*)(hsmState*, int);
        reinterpret_cast<DtorFn>(child->vtable[0])(child, 1);
    }
    m_pNetworkClientState = 0;

    if (m_pSpectatorState != 0) {
        hsmState* child = reinterpret_cast<hsmState*>(static_cast<uintptr_t>(m_pSpectatorState));
        using DtorFn = void(*)(hsmState*, int);
        reinterpret_cast<DtorFn>(child->vtable[0])(child, 1);
    }
    m_pSpectatorState = 0;

    void* gs = reinterpret_cast<void*>(static_cast<uintptr_t>(m_pGameState));
    atSingleton_ECE0_h(gs);
    rage_free(gs);
}

// ────────────────────────────────────────────────────────────────────────────
// NOTES
// ────────────────────────────────────────────────────────────────────────────
//
// Class hierarchy:
//   pongGame (root game object)
//     └─> pongGameContext (manages current context/mode)
//           └─> pongGameState (specific state within context)
//
// Key patterns:
// 1. Message-based architecture (16-bit message IDs)
// 2. Global singletons for subsystem access
// 3. State flags stored in game state objects
// 4. Multiple inheritance (pongGameContext has 2 vtables)
// ────────────────────────────────────────────────────────────────────────────

/**
 * game_CheckNetworkAndTransitionToState6 @ 0x823D7788 | size: 0xCC
 *
 * Checks network client status and transitions to state 6 if conditions are met.
 * This function is called from various game state handlers to ensure proper
 * network synchronization before proceeding.
 *
 * Logic flow:
 *   1. Load HSM context from offset +4 of the state object
 *   2. Check if current state (at +12) is not 6
 *   3. If not state 6, set next state to 6 via hsmContext_SetNextState
 *   4. Check network client status (player indices at +16 and +20)
 *   5. If both indices are -1, call utility function with specific parameters
 *   6. Check input object status at offset +332
 *   7. If input is active, call SinglesNetworkClient function with -1 parameter
 *
 * Globals used:
 *   0x8271A320 - Network client pointer 1
 *   0x8271A328 - Network client pointer 2
 *   0x825EAB28 - g_input_obj_ptr
 *   0x8261A0C0 - 16-byte data buffer for util call
 */
void game_CheckNetworkAndTransitionToState6(void* stateObj) {
    // Load HSM context from offset +4
    void* hsmContext = *(void**)((uint8_t*)stateObj + 4);

    // Load current state index from offset +12 of context
    int32_t currentState = *(int32_t*)((uint8_t*)hsmContext + 12);

    // If not in state 6, transition to it
    if (currentState != 6) {
        // Call hsmContext_SetNextState with state index 6
        extern void hsmContext_SetNextState(void* ctx, int32_t stateIdx);
        hsmContext_SetNextState(hsmContext, 6);

        // Load network client pointer from global
        extern void* lbl_8271A320;  // @ 0x8271A320
        void* networkClient = lbl_8271A320;

        // Check player indices at offsets +16 and +20
        int32_t playerIdx1 = *(int32_t*)((uint8_t*)networkClient + 16);
        int32_t playerIdx2 = *(int32_t*)((uint8_t*)networkClient + 20);

        // If both indices are -1, network is not fully initialized
        bool networkNotReady = (playerIdx1 == -1 && playerIdx2 == -1);

        if (!networkNotReady) {
            // Network has at least one player - call utility function
            extern void util_94B8(int32_t param1, int32_t param2, uint64_t* data1, uint64_t* data2);
            extern uint64_t lbl_8261A0C0[2];  // @ 0x8261A0C0 (16-byte buffer)

            // Call with parameters: (2, 1, data, data)
            util_94B8(2, 1, lbl_8261A0C0, lbl_8261A0C0);
        }

        // Check input object status
        extern void* g_input_obj_ptr;  // @ 0x825EAB28
        void* inputObj = g_input_obj_ptr;

        // Load status byte from offset +332
        uint8_t inputActive = *(uint8_t*)((uint8_t*)inputObj + 332);

        if (inputActive != 0) {
            // Input is active - call network client function
            extern void SinglesNetworkClient_1410_g(void* client, int32_t param);
            extern void* lbl_8271A328;  // @ 0x8271A328
            void* networkClient2 = lbl_8271A328;

            SinglesNetworkClient_1410_g(networkClient2, -1);
        }
    }
}

// ────────────────────────────────────────────────────────────────────────────
// Net-exhibition quit shims — both tail-call pg_6B40_w(this=input, r4=1)
// to drive the PongNetExhibitionCoordinator probe and enqueue UI event
// 2144 or 2145 via pg_E6E0. Only the gating differs.
// ────────────────────────────────────────────────────────────────────────────

extern "C" {
    // pg_6B40_w(flag) — NetExhibitionCoordinator probe that writes
    // g_input_obj_ptr+48 = flag, then dispatches UI event 2144/2145 via
    // pg_E6E0 and sets g_input_obj_ptr+27 = 1. Body lives outside this
    // partition.
    void pg_6B40_w(int32_t flag);
}

// g_pongGlobalMode already extern'd at line 85.

/**
 * pongGameContext_6BD0_p46  @ 0x823D6BD0 | size: 0x20
 *
 * Gated net-exhibition quit entry: only fires when g_pongGlobalMode == 1
 * (single-player / offline). Tails pg_6B40_w(flag=1).
 */
extern "C" void pongGameContext_6BD0_p46() {
    if (g_pongGlobalMode != 1) {
        return;
    }
    pg_6B40_w(/*flag=*/1);
}

/**
 * pongGameContext_6BF0_p46  @ 0x823D6BF0 | size: 0x08
 *
 * Unconditional net-exhibition quit entry (slot [1] scalar-dtor-style
 * thunk on the primary vtable path, per pass5 alias to
 * pongGameState_vfn_0). Always tails pg_6B40_w(flag=1).
 */
extern "C" void pongGameContext_6BF0_p46() {
    pg_6B40_w(/*flag=*/1);
}

// ────────────────────────────────────────────────────────────────────────────
// Secondary-vtable RTTI thunk  @ 0x823D7928 | size: 0x08
//
// When an rtti/dynamic-cast path hits pongGameContext through the
// secondary vtable @ 0x82071B50 (offset +0x14 inside the object), the
// incoming `this` is displaced by the MI offset. The thunk subtracts
// 20 bytes to recover the primary-base `this` and tail-calls
// pongGameContext::Dtor (slot 0 @ 0x823D5328) with whatever scalar-dtor
// flag is in r4. Mirrors the pass5 PPC_FUNC_IMPL exactly.
// ────────────────────────────────────────────────────────────────────────────

extern "C" void pongGameContext_rtti_1B50_0(void* secondaryThis, int32_t flags) {
    // Adjust back to primary-base `this`. The secondary vtable sits at
    // +0x14 inside the object; displacing -20 (-0x14) lands on the start
    // of the primary layout where Dtor expects r3.
    uint8_t* raw = reinterpret_cast<uint8_t*>(secondaryThis) - 20;
    auto*    primary = reinterpret_cast<pongGameContext*>(raw);
    primary->Dtor(flags);
}
