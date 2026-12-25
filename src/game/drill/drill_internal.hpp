/**
 * drill_internal.hpp — helpers and globals shared by the drill sources
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cmath>
#include <cstdint>

#include "game/data/gd_save_values.hpp"
#include "game/ball/pong_ball.hpp"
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
#include "game/match/event_targets.hpp"
#include "rage/math/random.hpp"

extern "C" void rage_DebugLog(const char* format, ...);    // @ 0x8240E6D0, no-op in the shipped game

// The drills react to messages of msgBall, msgGame and msgPlyr, and send those of msgTraining. A drill without table
// targets counts msgBall::kBounceTableB, one with them kHitTarget and kMissedTarget. The argument of
// msgTraining::kTrySuccessful is 0 when a full charge was also reached.

// Seconds left at which the drills with a clock send msgAudio::kTimerBeep.
constexpr float kCountdown[] = {5.0f, 4.0f, 3.0f, 2.0f, 1.0f};

// All drill messages are handled at once.
inline void SendDrillMessage(int message) {
    PostGameMessage(message, kEventSendNow, 0, nullptr);
}

// ── Objects of other modules ─────────────────────────────────────────────

extern void* g_pPlayerMgr;              // @ 0x82606430  the player manager

inline pongPlayer* ActivePlayer() {
    return plrPlayerMgr::GetPlayer(0);
}
inline const pongBallHitData& LastHit(int playerIndex) {
    return g_playerShots[playerIndex].m_hit;
}
/** Kind of the last shot of the player in training. */
inline uint32_t LastShotKind() {
    return LastHit(0).m_swingType;
}

// ── Random numbers ───────────────────────────────────────────────────────

/** 0 to count - 1. */
inline int RandomIndex(int count) {
    return g_random.GetInt() % count;
}
inline float RandomInRange(float lower, float upper) {
    return std::fma((upper - lower) * g_random.GetSteps(), rage::mthRandom::kStep, lower);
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
