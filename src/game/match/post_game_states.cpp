/**
 * post_game_states.cpp — states after a game and after a match
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "pong_match_internal.hpp"
#include "game/match/match_score.hpp"

// ═════════════════════════════════════════════════════════════════════════════
// statePostGame — Post-game state machine functions
//
// Shared between gmLogicSinglesMatch::statePostGame [vtable @ 0x8203168C]
// and gmLogicSpectator::statePostGame [vtable @ 0x8206BDDC].
// Both vtables point to the same function addresses.
//
// statePostGame struct layout:
//   +0x00: void** vtable
//   +0x04: void*  m_pHsmContext      — owning HSM context for state transitions
//   +0x08: void*  m_pParentLogic     — owning gmLogic instance
//   +0x10: uint8_t m_bScoresProcessed — post-game scores submitted
//   +0x11: uint8_t m_bExitReady       — ready to transition out
// ═════════════════════════════════════════════════════════════════════════════

// Forward declarations for batch functions
void* statePostGame_FindExitMessage(void* container);   // E948_g
void  statePostGame_RemoveExitMessage(void* gameObj);    // CC58
void* statePostGame_AllocateMessageNode();               // 9820_g

// ─────────────────────────────────────────────────────────────────────────────
// statePostGame::GetName  [vtable slot 13 @ 0x8210BD48] | size: 0x0C
// Returns the state name string for HSM debugging/identification.
// ─────────────────────────────────────────────────────────────────────────────
const char* statePostGame_GetName(void* /*self*/) { // @ 0x8210BD48
    return "PostGame";
}

// ─────────────────────────────────────────────────────────────────────────────
// statePostGame::CanTransitionTo  [vtable slot 15 @ 0x8210BD20] | size: 0x28
// Returns true if this state accepts transitions to the given target state.
// Singles match variant: accepts PostMatch(28), PostTourney(29), MainMenu(30).
// ─────────────────────────────────────────────────────────────────────────────
bool statePostGame_CanTransitionTo(void* /*self*/, int targetStateId) { // @ 0x8210BD20
    return (targetStateId == 28 || targetStateId == 29 || targetStateId == 30);
}

// ─────────────────────────────────────────────────────────────────────────────
// statePostGame::CanTransitionTo (spectator)  [vtable slot 15 @ 0x82390258] | size: 0x28
// Spectator variant: accepts states 3, 16, 17.
// ─────────────────────────────────────────────────────────────────────────────
bool statePostGame_CanTransitionTo_Spectator(void* /*self*/, int targetStateId) { // @ 0x82390258
    return (targetStateId == 16 || targetStateId == 3 || targetStateId == 17);
}

// ─────────────────────────────────────────────────────────────────────────────
// statePostGame_FindExitMessage @ 0x823CE948 | size: 0x74
// Searches the message handler linked list (at container+92) for an
// ExitPostGameMessage node. Returns the handler object if found, else nullptr.
// ─────────────────────────────────────────────────────────────────────────────
void* statePostGame_FindExitMessage(void* container) { // @ 0x823CE948
    // Linked list head at container+92
    // Node layout: +0=handler object ptr, +12=next node ptr
    void* node = *(void**)((char*)container + 92);

    while (node != nullptr) {
        void* handler = *(void**)node;

        // Call vfn_6 (GetClassId) on the handler object
        void** vtable = *(void***)handler;
        typedef uint32_t (*GetClassIdFn)(void*);
        uint32_t classId = ((GetClassIdFn)vtable[6])(handler);

        if (classId == g_exitPostGameMsgClassId) {
            return handler;
        }

        node = *(void**)((char*)node + 12);
    }
    return nullptr;
}

// ─────────────────────────────────────────────────────────────────────────────
// statePostGame_RemoveExitMessage @ 0x823CCC58 | size: 0x7C
// Finds the ExitPostGameMessage handler in the game object's driver list,
// calls its cleanup virtual (vfn_4), and removes it from the linked list.
// ─────────────────────────────────────────────────────────────────────────────
void statePostGame_RemoveExitMessage(void* gameObj) { // @ 0x823CCC58
    char* container = (char*)gameObj + 4364;
    void* node = *(void**)((char*)container + 92);

    while (node != nullptr) {
        void* handler = *(void**)node;

        void** vtable = *(void***)handler;
        typedef uint32_t (*GetClassIdFn)(void*);
        uint32_t classId = ((GetClassIdFn)vtable[6])(handler);

        if (classId == g_exitPostGameMsgClassId) {
            // Cleanup the handler via vfn_4
            typedef void (*CleanupFn)(void*);
            ((CleanupFn)vtable[4])(handler);

            // Remove node from the linked list
            RemoveNodeFromList(container, node);
            return;
        }

        node = *(void**)((char*)node + 12);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// statePostGame_AllocateMessageNode @ 0x823B9820 | size: 0x8C
// Allocates a node from the ExitPostGameMessage pool. The pool uses an
// intrusive free list with uint16_t indices and 12-byte node stride.
// Returns the allocated node address, or nullptr if pool is empty.
// ─────────────────────────────────────────────────────────────────────────────
void* statePostGame_AllocateMessageNode() { // @ 0x823B9820
    // Pool manager pointer is at g_messagePoolInfo+8
    char* poolMgr = *(char**)(g_messagePoolInfo + 8);

    // Free list head index at poolMgr+28
    uint16_t freeHead = *(uint16_t*)(poolMgr + 28);
    if (freeHead == 0xFFFF) {
        return nullptr;
    }

    // Compute node address: poolMgr + freeHead * 12
    char* node = poolMgr + (uint32_t)freeHead * 12;

    // Read the next free index from node+10
    uint16_t nextFree = *(uint16_t*)(node + 10);

    // Update free list head
    *(uint16_t*)(poolMgr + 28) = nextFree;

    // If next free node exists, clear its prev-link
    if (nextFree != 0xFFFF) {
        char* nextNode = poolMgr + (uint32_t)nextFree * 12;
        *(uint16_t*)(nextNode + 8) = 0xFFFF;
    }

    // Clear this node's next-free link
    *(uint16_t*)(node + 10) = 0xFFFF;

    // Decrement free count at poolMgr+24
    *(uint16_t*)(poolMgr + 24) -= 1;

    return node;
}

// ─────────────────────────────────────────────────────────────────────────────
// statePostGame::OnEvent (spectator)  [vtable slot 16 @ 0x823901A0] | size: 0xB8
// Handles MSG_EXIT_POST_GAME (8200) events in spectator context.
// If the match is over, transitions to state 16 (MatchEnded). Otherwise sends
// three messages and transitions to state 3 (PreGame).
// ─────────────────────────────────────────────────────────────────────────────
void statePostGame_OnEvent_Spectator(void* self, void* event) { // @ 0x823901A0
    uint16_t eventType = *(uint16_t*)event;

    if (eventType != MSG_EXIT_POST_GAME) {
        return;
    }

    if (static_cast<const MatchScore*>(g_render_obj_ptr)->IsMatchOver()) {
        void* hsmContext = *(void**)((char*)self + 0x04);
        hsmContext_SetNextState(hsmContext, 16);
    } else {
        // Another game follows.
        PostPageGroupMessage(MSG_EXIT_MATCH, 64, 0, nullptr);

        uint32_t fadeParam = 1;
        PostPageGroupMessage(MSG_FADE_TRANSITION, 64, 1, &fadeParam);

        PostPageGroupMessage(MSG_CLEANUP_MATCH, 64, 0, nullptr);

        void* hsmContext = *(void**)((char*)self + 0x04);
        hsmContext_SetNextState(hsmContext, 3);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Helper: process ExitPostGameMessage dispatching for spectator states.
// Shared logic between OnEnter_Spectator and Update_Spectator.
// ─────────────────────────────────────────────────────────────────────────────
static void ProcessExitPostGameDrivers(void* self) {
    // Access the match object through parentLogic: *(parentLogic+44)
    void* parentLogic = *(void**)((char*)self + 0x08);
    void* matchObj = *(void**)((char*)parentLogic + 44);

    if (matchObj == nullptr) {
        return;
    }

    char* driverContainer = (char*)matchObj + 4364;

    // Check if ExitPostGameMessage handler already exists
    void* exitHandler = statePostGame_FindExitMessage(driverContainer);

    if (exitHandler != nullptr) {
        // Handler exists — clean it up and remove it
        statePostGame_RemoveExitMessage(matchObj);
        return;
    }

    // No exit handler yet — check if a PostPoint handler exists
    void* postPointHandler = FindPostPointMessage(driverContainer);
    if (postPointHandler == nullptr) {
        return;
    }

    // Allocate a new message node and dispatch it
    void* newNode = statePostGame_AllocateMessageNode();
    if (newNode == nullptr) {
        return;
    }

    // Initialize via vfn_4, then process via vfn_5
    void** vtable = *(void***)newNode;
    typedef void (*VoidFn)(void*);
    ((VoidFn)vtable[4])(newNode);
    ((VoidFn)vtable[5])(newNode);
}

// ─────────────────────────────────────────────────────────────────────────────
// statePostGame::Update (spectator)  [vtable slot 10 @ 0x823900D8] | size: 0xC4
// Per-frame update for spectator post-game state. Processes pending
// ExitPostGameMessage handlers in the driver list.
// ─────────────────────────────────────────────────────────────────────────────
void statePostGame_Update_Spectator(void* self) { // @ 0x823900D8
    ProcessExitPostGameDrivers(self);
}

// ─────────────────────────────────────────────────────────────────────────────
// statePostGame::OnEnter (spectator)  [vtable slot 11 @ 0x8238FFD0] | size: 0x108
// State entry for spectator post-game. Initializes parent state, sends
// post-game UI messages, and processes ExitPostGameMessage driver setup.
// ─────────────────────────────────────────────────────────────────────────────
void statePostGame_OnEnter_Spectator(void* self) { // @ 0x8238FFD0
    // Call parent state's OnEnter (spectator variant)
    stateServeBounce_OnEnter_Spectator(self);

    // Send "enter post-game" message
    PostPageGroupMessage(MSG_ENTER_POST_GAME, 64, 0, nullptr);

    // If not in network mode, also send the spectator-specific message
    void* networkFlags = g_pNetworkStateFlags;
    int networkMode = *(int*)((char*)networkFlags + 8);
    if (networkMode == 0) {
        PostPageGroupMessage(MSG_POST_GAME_SPECTATOR, 64, 0, nullptr);
    }

    // Process ExitPostGameMessage driver setup
    ProcessExitPostGameDrivers(self);
}

// ─────────────────────────────────────────────────────────────────────────────
// statePostGame::PostGameCheck @ 0x8210C738 | size: 0x134
// Determines post-game unlock/progression state. Called as vfn_14 in the
// singles match context. Checks whether the player won the final game of a
// tournament, has pending unlocks, or needs a progression dialog shown.
// Always sets m_bExitReady when complete.
// ─────────────────────────────────────────────────────────────────────────────
void statePostGame_PostGameCheck(void* self) { // @ 0x8210C738
    // Skip if already processed
    uint8_t* pExitReady = (uint8_t*)((char*)self + 0x11);
    if (*pExitReady) {
        return;
    }

    void* matchCtx = g_input_obj_ptr;
    int gameMode = *(int*)((char*)matchCtx + 8);

    bool isFinalGameWinner = false;

    // In network mode (gameMode==3), check if player won the final game
    if (gameMode == 3) {
        void* netClient = g_render_obj_ptr;
        int player1Score = *(int*)((char*)netClient + 28);
        int player2Score = *(int*)((char*)netClient + 32);

        if (player1Score > player2Score) {
            // Player 1 won this game — check if it's the final game
            void* tournamentData = g_pTournamentData;
            int totalGames = *(int*)((char*)tournamentData + 44);
            int currentGame = *(int*)((char*)tournamentData + 128);

            if (currentGame == totalGames - 1) {
                isFinalGameWinner = true;
            }
        }
    }

    if (!isFinalGameWinner) {
        // Check unlock eligibility: two slot IDs at +16 and +20
        void* unlockData = g_pMatchResultData;
        int unlockSlot1 = *(int*)((char*)unlockData + 16);
        int unlockSlot2 = *(int*)((char*)unlockData + 20);

        // If either slot has content (not -1), pending unlocks exist
        bool hasUnlockPending = !(unlockSlot1 == -1 && unlockSlot2 == -1);

        if (hasUnlockPending) {
            // Content to unlock — will be handled by subsequent state
        } else {
            // No unlocks pending — show progression/continue dialog
            ShowUnlockProgressDialog(
                unlockData, 2, 1,
                g_unlockDialogParams[0], g_unlockDialogParams[1],
                g_unlockDialogParams[0], g_unlockDialogParams[1],
                0);
        }
    }

    // Mark post-game check as complete
    *pExitReady = 1;
}


// ═════════════════════════════════════════════════════════════════════════════
// gmLogicSinglesMatch::statePostMatch — HSM state after match completion
//
// Vtable @ 0x82031844. Inherits from hsmState.
// State struct layout:
//   +0x00: void** vtable
//   +0x04: void*  m_pHsmContext      — owning HSM context
//   +0x08: void*  m_pParentLogic     — owning gmLogicSinglesMatch instance
//   +0x10: uint8_t m_bReadyToExit    — set when exit event received
//   +0x11: uint8_t m_bReturnToLobby  — set when returning to lobby
// ═════════════════════════════════════════════════════════════════════════════

// External functions for statePostMatch
extern "C" {
    void statePostMatch_ProcessExit(void* self);    // pg_C5B0 @ 0x8210C5B0
    void statePostMatch_ProcessReturn(void* self);  // statePostGame_C738_p46 @ 0x8210C738
}

// External globals for statePostMatch
// g_input_obj_ptr @ 0x825EAB28 — already declared above
// g_render_obj_ptr @ 0x825EAB2C — already declared above
// g_pNetworkStateFlags @ 0x8271A340 — already declared above

// Player data array with per-player state blocks
extern char g_playerDataArray2[]; // lbl_8261A3D0 @ 0x8261A3D0 (832 bytes)

// ─────────────────────────────────────────────────────────────────────────────
// statePostMatch::GetName  [vtable slot 13 @ 0x8210C5A0] | size: 0x0C
// Returns the state name string for HSM debugging/identification.
// ─────────────────────────────────────────────────────────────────────────────
const char* statePostMatch_GetName(void* /*self*/) { // @ 0x8210C5A0
    return "PostMatch";
}

// ─────────────────────────────────────────────────────────────────────────────
// statePostMatch::CanTransitionTo  [vtable slot 15 @ 0x8210C588] | size: 0x18
// Returns true if the target state ID is 33 (return to main menu / lobby).
// ─────────────────────────────────────────────────────────────────────────────
bool statePostMatch_CanTransitionTo(void* /*self*/, int targetStateId) { // @ 0x8210C588
    return (targetStateId == 33);
}

// ─────────────────────────────────────────────────────────────────────────────
// statePostMatch::OnEvent  [vtable slot 16 @ 0x8210C558] | size: 0x2C
// Handles event MSG_EXIT_POST_MATCH (8201). Sets the m_bReadyToExit flag
// so the Update function knows to begin exit processing.
// ─────────────────────────────────────────────────────────────────────────────
void statePostMatch_OnEvent(void* self, void* event) { // @ 0x8210C558
    uint16_t eventType = *(uint16_t*)event;

    if (eventType != 8201) {
        return;
    }

    // Signal that exit was requested
    *(uint8_t*)((char*)self + 16) = 1;
}

// ─────────────────────────────────────────────────────────────────────────────
// statePostMatch::Update  [vtable slot 10 @ 0x8210C530] | size: 0x24
// Checks exit flags each frame. If m_bReturnToLobby (+17) is set, processes
// the lobby return. If m_bReadyToExit (+16) is set, processes the exit.
// ─────────────────────────────────────────────────────────────────────────────
void statePostMatch_Update(void* self) { // @ 0x8210C530
    uint8_t returnToLobby = *(uint8_t*)((char*)self + 17);
    if (returnToLobby != 0) {
        statePostMatch_ProcessExit(self);
        return;
    }

    uint8_t readyToExit = *(uint8_t*)((char*)self + 16);
    if (readyToExit == 0) {
        return;
    }

    statePostMatch_ProcessReturn(self);
}

// ─────────────────────────────────────────────────────────────────────────────
// statePostMatch::OnEnter  [vtable slot 11 @ 0x8210C368] | size: 0x1C4
// Enters the post-match state. Calls the base OnEnter (stateServeBounce_vfn_11),
// clears the exit flags, determines whether it's a network match (mode 4 or 5),
// sends match-end page group messages, and configures per-player state blocks.
// ─────────────────────────────────────────────────────────────────────────────
void statePostMatch_OnEnter(void* self) { // @ 0x8210C368
    // Call base OnEnter with param=0
    void* origR3 = self;
    // Reuse self as r3, r4=0 for stateServeBounce_vfn_11
    stateServeBounce_OnEnter(self, 0);

    // Clear exit flags
    char* state = (char*)origR3;
    *(uint8_t*)(state + 16) = 0;
    *(uint8_t*)(state + 17) = 0;

    // Check network game mode from g_input_obj_ptr
    void* inputObj = g_input_obj_ptr;
    int gameMode = *(int*)((char*)inputObj + 8);

    // Determine if this is a network match (mode 4 or 5)
    bool isNetworkMatch = (gameMode == 4) || (gameMode == 5);

    // Send match completion message (2130) to page group system
    PostPageGroupMessage(2130, 64, 0, nullptr);

    // Re-read game mode for post-match logic
    void* inputObj2 = g_input_obj_ptr;
    int gameMode2 = *(int*)((char*)inputObj2 + 8);

    // Check if mode 4 or 5 (network modes)
    bool isNetworkMode = (gameMode2 == 4) || (gameMode2 == 5);

    if (!isNetworkMode) {
        // Check if mode 3 (local exhibition match)
        bool isExhibition = (gameMode2 == 3);

        if (isExhibition) {
            // For exhibition mode, check tournament progress
            void* renderObj = g_render_obj_ptr;
            int currentRound = *(int*)((char*)renderObj + 28);
            int totalRounds = *(int*)((char*)renderObj + 32);

            // Only show match stats if not the final round winner
            if (currentRound <= totalRounds) {
                isExhibition = false;
            }
        }

        if (!isExhibition) {
            // Non-network, non-final-exhibition: show match stats
            isNetworkMode = true;
        }
    }

    // Configure per-player result fields in the match context
    // inputObj2+25 = show result banner flag
    // inputObj2+24 = result submitted flag
    // inputObj2+48 = post-match UI mode
    *(uint8_t*)((char*)inputObj2 + 25) = isNetworkMode ? 0 : 1;
    *(uint8_t*)((char*)inputObj2 + 24) = 0;

    if (isNetworkMatch) {
        // Network match: set UI mode to 4 (network post-match)
        *(uint32_t*)((char*)inputObj2 + 48) = 4;
    } else {
        // Local/offline match: set UI mode to 1 (local post-match)
        *(uint32_t*)((char*)inputObj2 + 48) = 1;
    }

    // Send post-match enter message (8198) to page group
    PostPageGroupMessage(8198, 64, 0, nullptr);

    // Check network session state
    void* networkState = g_pNetworkStateFlags;
    uint8_t networkMode = *(uint8_t*)((char*)networkState + 8);

    if (networkMode == 0) {
        // Offline mode: also send spectator dismiss message (10253)
        PostPageGroupMessage(10253, 64, 0, nullptr);
    }

    // Configure per-player data blocks
    // Block 1 at g_playerDataArray2 + 260/261
    g_playerDataArray2[261] = 0;    // clear secondary flag
    g_playerDataArray2[260] = 1;    // set primary flag

    // Block 2 at g_playerDataArray2 + 676/677
    g_playerDataArray2[677] = 0;    // clear secondary flag
    g_playerDataArray2[676] = 1;    // set primary flag
}
