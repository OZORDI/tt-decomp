/**
 * drill_internal.hpp — helpers and globals shared by the drill sources
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cmath>
#include <cstdint>

#include "game/drill/pong_drill.hpp"
#include "game/drill/table_targets.hpp"
#include "game/drill/training_hud_values.hpp"
#include "game/network/pong_net_events.hpp"
#include "game/network/pong_net_message_data.hpp"

extern void rage_debugLog(const char* fmt, ...);    // @ 0x8240E6D0, no-op in the shipped game

/**
 * Events the drills react to. What an event means is inferred from what the
 * drills do with it; the names are not from the original.
 */
enum pongDrillEvent : uint16_t {
    EVENT_SERVE_BOUNCE       = 0x0001,
    EVENT_SHOT_LANDED        = 0x0002,  // counts when the drill has no table targets
    EVENT_PLAYER_HIT         = 0x0003,
    EVENT_SERVE_ENDED        = 0x0007,
    EVENT_POINT_ENDED        = 0x0025,
    EVENT_TABLE_TARGET_HIT   = 0x0027,  // these two count when it has
    EVENT_TABLE_TARGET_MISS  = 0x0028,
    EVENT_SHOW_SERVE_METER   = 0x0862,
    EVENT_SHOW_TRIES         = 0x0869,
    EVENT_RESET_MATCH_CLOCK  = 0x1003,
};

/** Events the drills send. */
enum pongDrillMessage : int {
    MESSAGE_0F            = 0x000F,
    MESSAGE_TIMER_EXPIRED = 0x0010,
    MESSAGE_23            = 0x0023,
    MESSAGE_24            = 0x0024,
    MESSAGE_81E           = 0x081E,
    MESSAGE_FULL_CHARGE   = 0x1020,
    MESSAGE_COUNTDOWN     = 0x1806,     // at 5, 4, 3, 2 and 1 seconds
    MESSAGE_DRILL_BEGIN   = 0x5003,
    MESSAGE_DRILL_END     = 0x5004,
    MESSAGE_NEXT_TRY      = 0x5005,
    MESSAGE_SUCCESS       = 0x5008,     // argument 0 when a full charge was also reached
    MESSAGE_MISS          = 0x5009,
    MESSAGE_BEST_RATING   = 0x500B,
};

// Seconds left at which the drills with a clock send MESSAGE_COUNTDOWN.
constexpr float kCountdown[] = {5.0f, 4.0f, 3.0f, 2.0f, 1.0f};

// All drill messages are handled at once.
constexpr int kSendNow = 0x40;

inline void SendDrillMessage(int message) {
    PostGameMessage(message, kSendNow, 0, nullptr);
}

// ── Views of objects of other modules ────────────────────────────────────

struct drillPlayerView {
    uint8_t m_pad0000[0x1D0];
    int32_t m_playerIndex;              // +0x1D0
    uint8_t m_pad01D4[0x1840 - 0x1D4];
    struct Reticle {
        uint8_t m_pad00[0x18];
        uint8_t m_isEnabled;            // +0x18
    }* m_pReticle;                      // +0x1840
};
struct drillPlayerManagerView {
    uint8_t m_pad00[0x74];
    drillPlayerView* m_pPlayers[4];     // +0x74
    int32_t m_activePlayer;             // +0x84
};
/** Best rating of every drill for each controller, part of the saved game. */
struct drillRatingTable {
    int32_t m_unk00[3];                 // +0x00
    int32_t m_ratings[4][12];           // +0x0C  by controller and pongDrillType
};
/** Full-screen fade. */
struct drillFadeView {
    uint8_t m_pad00[0x10];
    int32_t m_unk10;                    // +0x10  -1 in both when no fade is running
    int32_t m_unk14;                    // +0x14

    bool IsRunning() const { return m_unk10 != -1 || m_unk14 != -1; }
};

extern void* g_pPlayerMgr;              // @ 0x82606430  the player manager
extern void* lbl_8271A320;              // @ 0x8271A320  full-screen fade
extern void* g_pTrainingSaveData;       // @ 0x8271A35C
extern uint8_t lbl_8261A3D0[];          // @ 0x8261A3D0  netPlayerHitRecord of each player
extern uint32_t g_prngState[2];         // @ 0x825CA2C8  value, carry

inline drillPlayerView* ActivePlayer() {
    const auto* manager = static_cast<const drillPlayerManagerView*>(g_pPlayerMgr);
    return manager->m_pPlayers[manager->m_activePlayer];
}
inline const drillFadeView* ScreenFade() {
    return static_cast<const drillFadeView*>(lbl_8271A320);
}
inline const netPlayerHitRecord& LastHit(int playerIndex) {
    return reinterpret_cast<const netPlayerHitRecord*>(lbl_8261A3D0)[playerIndex];
}
/** Kind of the last shot of the player in training. */
inline uint32_t LastShotKind() {
    return LastHit(0).m_hit.m_unk8C;
}
/** Byte at +0x182 of a hit record. The focus shot drill needs it set. */
inline bool IsFocusHit(const netPlayerHitRecord& record) {
    return record.m_unk106[0x182 - 0x106] != 0;
}

// ── Random numbers ───────────────────────────────────────────────────────

/** Next value of the game's multiply-with-carry generator. */
inline uint32_t NextRandom() {
    const uint64_t product = static_cast<uint64_t>(g_prngState[0]) * 0x5CDCFAA7u + g_prngState[1];
    g_prngState[0] = static_cast<uint32_t>(product);
    g_prngState[1] = static_cast<uint32_t>(product >> 32);
    return g_prngState[0];
}
/** 0 to count - 1. */
inline int RandomIndex(int count) {
    return static_cast<int>(NextRandom() & 0x7FFFFFFF) % count;
}
constexpr float kRandomScale = 1.1920929e-07f;      // @ 0x82079E68  2^-23

/** Whole number from 0 to 2^23 - 1. */
inline float RandomSteps() {
    return static_cast<float>(NextRandom() & 0x7FFFFF);
}
/** 0 up to but not including 1. */
inline float RandomFraction() {
    return RandomSteps() * kRandomScale;
}
inline float RandomInRange(float lower, float upper) {
    return std::fma((upper - lower) * RandomSteps(), kRandomScale, lower);
}
/** One of 0 to count - 1 except `excluded`. The original picks from three when `excluded` is outside. */
inline int RandomIndexExcept(int count, int excluded) {
    int candidates[4];
    int candidateCount = 0;
    for (int i = 0; i < count; i++) {
        if (i != excluded) {
            candidates[candidateCount++] = i;
        }
    }
    return candidates[RandomIndex(count - 1)];
}

/** Nearest integer, halves away from zero. @ 0x8210CB88 */
int RoundToInt(float value);

/** Whether the last shot of the player has the spin that is asked for. */
bool HasRequestedSpin(int spinGoal, float minSpin, const char* unknownGoalMessage);
