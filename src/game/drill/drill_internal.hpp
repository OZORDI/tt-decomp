/**
 * drill_internal.hpp — helpers and globals shared by the drill sources
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cmath>
#include <cstdint>

#include "game/data/gd_save_values.hpp"
#include "game/drill/pong_drill.hpp"
#include "game/drill/practice_target.hpp"
#include "ui/hud_training.hpp"
#include "game/network/pong_net_events.hpp"
#include "game/network/pong_net_message_data.hpp"
#include "game/screen_transition.hpp"

extern void rage_debugLog(const char* fmt, ...);    // @ 0x8240E6D0, no-op in the shipped game

/**
 * Events the drills react to. What an event means is inferred from what the
 * drills do with it; the names are not from the original.
 */
enum pongDrillEvent : uint16_t {
    msgBall_kBounceTableA       = 0x0001,
    msgBall_kBounceTableB        = 0x0002,  // counts when the drill has no table targets
    msgBall_kBouncePaddleA         = 0x0003,
    msgBall_kCollideNet        = 0x0007,
    msgBall_kBecomesPhysical        = 0x0025,
    msgBall_kHitTarget   = 0x0027,      // these two count when it has
    msgBall_kMissedTarget  = 0x0028,
    msgGame_kStartServeMeter   = 0x0862,
    msgGame_kRobotShotBall         = 0x0869,
    msgPlyr_kServeChargeStart  = 0x1003,
};

/** Events the drills send. */
enum pongDrillMessage : int {
    msgBall_kDisableCollideAll            = 0x000F,
    msgBall_kEnableCollideAll = 0x0010,
    msgBall_kSetVisible            = 0x0023,
    msgBall_kSetInvisible            = 0x0024,
    msgGame_kReadyServeA           = 0x081E,
    msgPlyr_kFocusMeterCharged   = 0x1020,
    msgAudio_kTimerBeep     = 0x1806,   // at 5, 4, 3, 2 and 1 seconds
    msgTraining_kStartDrill   = 0x5003,
    msgTraining_kEndDrill     = 0x5004,
    msgTraining_kStartTry      = 0x5005,
    msgTraining_kTrySuccessful       = 0x5008,  // argument 0 when a full charge was also reached
    msgTraining_kTryFailed          = 0x5009,
    msgTraining_kHigherRank   = 0x500B,
};

// Seconds left at which the drills with a clock send msgAudio_kTimerBeep.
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
extern void* g_pPlayerMgr;              // @ 0x82606430  the player manager
extern uint8_t g_ballHitData[];         // @ 0x8261A3D0  netPlayerHitRecord of each player
extern uint32_t g_prngState[2];         // @ 0x825CA2C8  value, carry

inline drillPlayerView* ActivePlayer() {
    const auto* manager = static_cast<const drillPlayerManagerView*>(g_pPlayerMgr);
    return manager->m_pPlayers[manager->m_activePlayer];
}
inline const netPlayerHitRecord& LastHit(int playerIndex) {
    return reinterpret_cast<const netPlayerHitRecord*>(g_ballHitData)[playerIndex];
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
