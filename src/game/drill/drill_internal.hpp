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
#include "game/match/pong_message_ids.hpp"
#include "game/network/pong_net_events.hpp"
#include "game/network/pong_net_message_data.hpp"
#include "game/screen_transition.hpp"
#include "game/data/player_slots.hpp"
#include "game/player/pong_player.hpp"
#include "graphics/fx_reticle.hpp"

extern "C" void rage_DebugLog(const char* format, ...);    // @ 0x8240E6D0, no-op in the shipped game

// The drills react to messages of msgBall, msgGame and msgPlyr, and send those of msgTraining. A drill without table
// targets counts msgBall::kBounceTableB, one with them kHitTarget and kMissedTarget. The argument of
// msgTraining::kTrySuccessful is 0 when a full charge was also reached.

// Seconds left at which the drills with a clock send msgAudio::kTimerBeep.
constexpr float kCountdown[] = {5.0f, 4.0f, 3.0f, 2.0f, 1.0f};

// All drill messages are handled at once.
constexpr int kSendNow = 0x40;

inline void SendDrillMessage(int message) {
    PostGameMessage(message, kSendNow, 0, nullptr);
}

// ── Objects of other modules ─────────────────────────────────────────────

extern void* g_pPlayerMgr;              // @ 0x82606430  the player manager
extern uint8_t g_ballHitData[];         // @ 0x8261A3D0  netPlayerHitRecord of each player
extern uint32_t g_prngState[2];         // @ 0x825CA2C8  value, carry

inline pongPlayer* ActivePlayer() {
    return reinterpret_cast<pongPlayer*>(plrPlayerMgr::GetPlayer(0));
}
inline const netPlayerHitRecord& LastHit(int playerIndex) {
    return reinterpret_cast<const netPlayerHitRecord*>(g_ballHitData)[playerIndex];
}
/** Kind of the last shot of the player in training. */
inline uint32_t LastShotKind() {
    return LastHit(0).m_hit.m_swingType;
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
