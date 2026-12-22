/**
 * pong_match_internal.hpp — declarations shared by the match logic files
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "pong_match.hpp"
#include <cstdint>
#include <cstddef>

// Shared engine entry points used by the later lifted match-state routines.
extern "C" void atSingleton_Destructor(void* object, uint32_t deleteFlags);
extern "C" void rage_free(void* object);
extern "C" void nop_8240E6D0(const char* format, ...);
extern void LocomotionStateAnim_Tick(void* locomotion);

// The page-group layer exposes separate fixed-register overloads for these
// payload shapes in rage/swf.cpp.
extern void PostPageGroupMessage(int message, int mask, int stringRef,
                                 int value0, int value1);
extern void PostPageGroupMessage(uint32_t message, uint8_t mask,
                                 uint32_t stringRef, uint32_t value0,
                                 uint32_t value1, uint32_t value2);

inline void VCALL_SLOT(void* object, std::size_t slot) {
    using Function = void (*)(void*);
    auto vtable = *static_cast<void***>(object);
    reinterpret_cast<Function>(vtable[slot])(object);
}

inline void* VCALL_SLOT_RET(void* object, std::size_t slot) {
    using Function = void* (*)(void*);
    auto vtable = *static_cast<void***>(object);
    return reinterpret_cast<Function>(vtable[slot])(object);
}

inline void VCALL_SLOT_ARG(void* object, std::size_t slot, const void* argument) {
    using Function = void (*)(void*, const void*);
    auto vtable = *static_cast<void***>(object);
    reinterpret_cast<Function>(vtable[slot])(object, argument);
}

inline uint8_t VCALL_SLOT_ARG_RET_U8(void* object, std::size_t slot,
                                     void* argument) {
    using Function = uint8_t (*)(void*, void*);
    auto vtable = *static_cast<void***>(object);
    return reinterpret_cast<Function>(vtable[slot])(object, argument);
}

// Forward declarations for external functions
extern "C" {
    void hsmContext_SetNextState(void* context, int stateId);
    int PongNetGameModeCoordinator_GetGameState(void* coordinator);
    void atSingleton_GetValue(void* event, void* typeInfo, void* outValue);
    void nop_LogDebug(const char* message);
}

// External globals
extern uint8_t g_spectatorModeEnabled;
extern void* g_pongGameInstance;
extern void* g_playerDataArray;

// Event type constants
enum GameEventType {
    EVENT_SPECTATOR_MODE_TOGGLE = 2083,
    EVENT_SPECTATOR_EXIT = 2145,
    EVENT_NETWORK_PLAYER_JOINED = 14369,
    EVENT_NETWORK_PLAYER_LEFT = 14370,
    EVENT_RETURN_TO_LOBBY = 14376,
    EVENT_SPECTATOR_READY = 2060
};


// External functions used by statePostGame methods
extern "C" {
    void stateServeBounce_OnEnter_Spectator(void* state); // @ 0x8238D9A8
    void PostPageGroupMessage(int msgCode, int mask,
                              int paramCount, void* params);  // pg_E6E0 @ 0x8225E6E0
    void RemoveNodeFromList(void* container, void* node); // SinglesNetworkClient_F508_g @ 0x823CF508
    void* FindPostPointMessage(void* container);           // statePostPoint_E7E0_g @ 0x823CE7E0
    void ShowUnlockProgressDialog(void* unlockData, int mode, int count,
                                  uint64_t p1, uint64_t p2,
                                  uint64_t p3, uint64_t p4, int flags); // util_94B8 @ 0x823794B8
}

// Globals for post-game logic
extern void* g_input_obj_ptr;      // @ 0x825EAB28 — match context singleton
extern void* g_render_obj_ptr;     // @ 0x825EAB2C — network client singleton
extern void* g_pMatchResultData;   // @ 0x8271A320 — unlock eligibility (+16,+20 = slot IDs)
extern void* g_pTournamentData;    // @ 0x8271A334 — tournament progress (+44=total,+128=current)
extern void* g_pNetworkStateFlags; // @ 0x8271A340 — network session state (+8=mode)

// ExitPostGameMessage class identifier for linked list lookups
extern uint32_t g_exitPostGameMsgClassId; // @ 0x825D1218 — compared against vfn_6 return
// Message handler pool descriptor (+8 = pool manager ptr, 12-byte node stride)
extern char g_messagePoolInfo[];           // @ 0x825D1224
// Dialog parameters (two uint64_t values)
extern uint64_t g_unlockDialogParams[2];   // @ 0x8261A0C0

// Post-game message codes
static constexpr uint16_t MSG_ENTER_POST_GAME     = 8197;
static constexpr uint16_t MSG_EXIT_POST_GAME      = 8200;
static constexpr uint16_t MSG_POST_GAME_SPECTATOR = 10252;
static constexpr uint16_t MSG_EXIT_MATCH          = 2139;
static constexpr uint16_t MSG_FADE_TRANSITION     = 10254;
static constexpr uint16_t MSG_CLEANUP_MATCH       = 2075;

extern "C" {
    void stateServeBounce_OnEnter(void* self, int param);   // @ 0x82106A60
}

// Clears the ball prediction. `caller` is only for the message. @ 0x821D3860
void game_3860(void* gameState, int unused, const char* caller);
