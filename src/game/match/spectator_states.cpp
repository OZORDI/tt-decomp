/**
 * spectator_states.cpp — gmLogicSpectator HSM virtual methods
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * gmLogicSpectator is the client-side HSM that drives viewing of a live online
 * match when the player is not one of the two active competitors. It mirrors
 * gmLogicSinglesMatch without the tournament and save-dialog branches, because
 * spectators do not own the match outcome.
 *
 * vfn_8 (@ 0x8238C230, not lifted here) allocates the 18 states. Their indices,
 * from the RTTI of the vtables it installs:
 *    0 PreInit      5 PreServe      10 ReturnHit    15 PostGame
 *    1 Init         6 ServeToss     11 Scoring      16 MatchEnded
 *    2 PreMatch     7 ServeBounce   12 PostPoint    17 Quit
 *    3 PreGame      8 ServeHit      13 Replay
 *    4 PreGameSync  9 AwaitReturnHit 14 PostPointCS
 *
 * Scaffolds: 0x8238Cxxx / 0x8238D550 / 0x8238D990 in tt-decomp_recomp.18.cpp.
 */

#include <cstddef>
#include <cstdint>

#include "game/match/match_score.hpp"

extern "C" void gmLogic_vfn_3(void* self);                // @ 0x82222A78 — base reset
extern "C" void gmLogic_vfn_4(void* self);                // @ 0x82222B20 — base teardown
extern "C" void atSingleton_CF10_g(void* self, uint32_t arg);  // @ 0x8238CF10
extern "C" void PostPageGroupMessage(int msgCode, int mask, int paramCount,
                                     void* params);       // @ 0x8225E6E0 (was pg_E6E0) — PostGameMessage

extern void* g_pGameData;       // @ 0x825EAB28 — match settings
extern void* g_pMatchData;      // @ 0x825EAB2C — match score
extern void* g_pOptionsData;    // @ 0x8271A364

namespace {

enum SpectatorStateId : int32_t {
    kStateInit      = 1,
    kStatePreMatch  = 2,
    kStateScoring   = 11,
    kStatePostPoint = 12,
    kStateQuit      = 17,
};

// 16-byte block reset by vfn_3 and overwritten as a unit by D550_p46.
struct SpectatorSnapshot {
    int32_t id;         // +0x00  -1 when unset
    uint8_t first;      // +0x04  0xFF when unset
    uint8_t flags[6];   // +0x05
    uint8_t last;       // +0x0B  0xFF when unset
    float   time;       // +0x0C
};
static_assert(sizeof(SpectatorSnapshot) == 16, "SpectatorSnapshot is copied as four words");

// Native view of gmLogicSpectator. Offsets are the PPC32 originals; host
// offsets differ because of pointer width, so always access by member.
struct SpectatorLogic {
    void**            vtable;             // +0x00
    int32_t           stateCount;         // +0x04
    void**            states;             // +0x08
    uint32_t          currentState;       // +0x0C
    uint32_t          field_0x10;         // +0x10
    uint32_t          field_0x14;         // +0x14
    uint32_t          field_0x18;         // +0x18  forwarded by vfn_12
    SpectatorSnapshot snapshot;           // +0x1C
    void*             gameObject;         // +0x2C
    float             elapsedTime;        // +0x30
    uint32_t          field_0x34;         // +0x34
    int32_t           spectatorModeActive;  // +0x38
};

constexpr float kFrameTime = 1.0f / 60.0f;  // @ 0x825CAF0C

// Calls a virtual method by slot index.
template <typename Ret = void, typename... Args>
Ret CallVirtual(void* object, size_t slot, Args... args) {
    void** vtable = *static_cast<void***>(object);
    return reinterpret_cast<Ret (*)(void*, Args...)>(vtable[slot])(object, args...);
}

}  // namespace

// gmLogicSpectator vtable slot 3 @ 0x8238C860 | size: 0x88
// Resets the base logic, the score and the snapshot.
extern "C" void gmLogicSpectator_vfn_3_impl(void* self) {
    gmLogic_vfn_3(self);

    uint8_t* score = static_cast<uint8_t*>(g_pMatchData);
    *reinterpret_cast<int32_t*>(score + 292) = -1;
    *reinterpret_cast<int32_t*>(score + 296) = -1;
    *reinterpret_cast<int32_t*>(score + 300) = -1;
    static_cast<MatchScore*>(g_pMatchData)->Reset();

    static_cast<SpectatorLogic*>(self)->snapshot = {-1, 0xFF, {0, 0, 0, 0, 0, 0}, 0xFF, 0.0f};
}

// gmLogicSpectator vtable slot 4 @ 0x8238C1E0 | size: 0x50
extern "C" void gmLogicSpectator_vfn_4_impl(void* self) {
    void* gameObject = static_cast<SpectatorLogic*>(self)->gameObject;
    if (gameObject) CallVirtual(gameObject, 2);
    gmLogic_vfn_4(self);
}

// gmLogicSpectator vtable slot 11 @ 0x8238C0E8 | size: 0xB4
//
// Advances the elapsed time by one 60 Hz frame and mirrors it into the match
// context at +144. The context's +13 flag is then set only if its +12 flag is
// set and at least one of these holds: the score's +0x66 flag is set, the
// match is over, or spectator mode is active.
extern "C" void gmLogicSpectator_vfn_11_impl(void* self) {
    SpectatorLogic* logic = static_cast<SpectatorLogic*>(self);
    logic->elapsedTime += kFrameTime;

    uint8_t* context = static_cast<uint8_t*>(g_pGameData);
    *reinterpret_cast<float*>(context + 144) = logic->elapsedTime;

    bool running = false;
    if (context[12] != 0) {
        const MatchScore* score = static_cast<const MatchScore*>(g_pMatchData);
        running = score->m_unk66 != 0 || score->IsMatchOver() ||
                  logic->spectatorModeActive != 0;
    }
    context[13] = running ? 1 : 0;
}

// gmLogicSpectator vtable slot 12 @ 0x8238C1A0 | size: 0x40
// While spectating, forwards to CF10 during states PreMatch..ReturnHit.
extern "C" void gmLogicSpectator_vfn_12_impl(void* self) {
    SpectatorLogic* logic = static_cast<SpectatorLogic*>(self);
    if (logic->spectatorModeActive == 0) return;

    const int32_t state = static_cast<int32_t>(logic->currentState);
    if (state < kStatePreMatch || state >= kStateScoring) return;

    atSingleton_CF10_g(self, logic->field_0x18);
}

// gmLogicSpectator vtable slot 13 @ 0x8238C958 | size: 0x94
//
// Returns whether the HSM may move to `target`. Scoring is always allowed, and
// PostPoint is allowed while spectating. Otherwise the current state decides
// (its slot 15); with no current state, only Init is allowed.
extern "C" int32_t gmLogicSpectator_vfn_13_impl(void* self, int32_t target) {
    SpectatorLogic* logic = static_cast<SpectatorLogic*>(self);
    if (target >= logic->stateCount) return 0;

    if (logic->spectatorModeActive != 0 && target == kStatePostPoint) return 1;
    if (target == kStateScoring) return 1;

    if (logic->currentState <= static_cast<uint32_t>(kStateQuit)) {
        void* state = logic->states[logic->currentState];
        if (state) return CallVirtual<int32_t>(state, 15, target);
    }
    return target == kStateInit;
}

// gmLogicSpectator vtable slot 17 @ 0x8238C8E8 | size: 0x6C
// Calls slot 14 on the current state, then slot 3 on the game object and drops it.
extern "C" void gmLogicSpectator_vfn_17_impl(void* self) {
    SpectatorLogic* logic = static_cast<SpectatorLogic*>(self);
    CallVirtual(logic->states[logic->currentState], 14);

    if (logic->gameObject) {
        CallVirtual(logic->gameObject, 3);
        logic->gameObject = nullptr;
    }
}

// gmLogicSpectator vtable slot 20 @ 0x8238D990 | size: 0x18
// Drops the game object without calling it.
extern "C" void gmLogicSpectator_vfn_20_impl(void* self) {
    static_cast<SpectatorLogic*>(self)->gameObject = nullptr;
}

// gmLogicSpectator_D550_p46 @ 0x8238D550 | size: 0x3C
// Stores a new snapshot and posts message 14376 (0x3828).
extern "C" void gmLogicSpectator_D550_p46_impl(void* self, const void* snapshot) {
    static_cast<SpectatorLogic*>(self)->snapshot = *static_cast<const SpectatorSnapshot*>(snapshot);
    PostPageGroupMessage(14376, 64, 0, nullptr);
}

/**
 * gmLogicSpectator_FindServingPlayer @ 0x8238CE10 | size: 0xFC (was game_CE10)
 *
 * Works out who serves from the score that has just arrived with the match data. The
 * serve changes after a number of points and with every game. Which of the two players
 * began depends on which one this machine calls the host.
 */
void gmLogicSpectator_FindServingPlayer(void* self) {
    constexpr int kMatchDataKind = 0xF00;   // SpectatorNetworkClient
    constexpr int kWithScore = 2;
    constexpr int kMatchLength = 0x18;      // in the options
    constexpr int kIsHost = 0x14D;          // in the match settings, bool
    constexpr int kServingPlayer = 0x128;   // in the match

    auto* client = static_cast<const uint8_t*>(static_cast<SpectatorLogic*>(self)->gameObject);
    if (client == nullptr || *reinterpret_cast<const int32_t*>(client + kMatchDataKind) != kWithScore) {
        return;
    }
    const auto* score = static_cast<const MatchScore*>(g_pMatchData);
    const int points = score->m_points[0] + score->m_points[1];
    const int games = score->m_games[0] + score->m_games[1];
    const auto matchLength = *reinterpret_cast<const uint32_t*>(
        static_cast<const uint8_t*>(g_pOptionsData) + kMatchLength);
    const int servesPerTurn = matchLength == 1 ? 5 : 2;

    const bool isFirstTurn = points / servesPerTurn % 2 == 0;
    const bool isFirstGame = games % 2 == 0;
    bool isBeginner = isFirstTurn == isFirstGame;
    if (*(static_cast<const uint8_t*>(g_pGameData) + kIsHost) == 0) {
        isBeginner = !isBeginner;
    }
    *reinterpret_cast<int32_t*>(static_cast<uint8_t*>(g_pMatchData) + kServingPlayer) = isBeginner ? 0 : 1;
}
