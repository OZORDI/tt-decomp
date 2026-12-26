/**
 * pcr_swing_blender.cpp - playing the swing that pcrSwingSolver has chosen
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Up to the contact the phase follows the match clock, so that racket and
 * ball meet whatever the length of the clip. If there is time to spare the
 * creature waits longer at the anticipation frame. After the contact the clip
 * returns to its own speed.
 */

#include "anim/pcr_swing_blender.hpp"

#include "anim/pcr_anim_events.hpp"
#include "game/creature/pong_creature.hpp"
#include "game/match/match_timing.hpp"
#include "game/match/pong_message_ids.hpp"
#include "game/network/pong_net_events.hpp"
#include "game/player/pong_player_internal.hpp"
#include "rage/animation/anim_math.hpp"
#include "rage/debug_log.h"
#include "rage/misc/rage_cm_types.hpp"
#include "game/match/event_targets.hpp"
#include "rage/math/rounded_product.hpp"
#include "rage/time_manager.hpp"

pcrPlayback g_recoveryPlayback[2] = {};  // @ 0x82619990

using namespace pongGuest;

uint32_t g_swingCountFlag = 0;  // @ 0x82606340
uint8_t g_swingInFlightFlag = 0;  // @ 0x8260633C

namespace {

constexpr float kFrameTime = 1.0f / 30.0f;  // @ 0x82079BB8
constexpr float kFrameRate = 30.0f;         // @ 0x82079BBC

float MatchTime() {
    return GetMatchTiming()->m_time;
}

/** 0 to 1; NaN becomes 0. */
float Saturate(float value) {
    const float raised = value >= 0.0f ? value : 0.0f;
    return raised - 1.0f >= 0.0f ? 1.0f : raised;
}

/** A frame of the clip as a fraction of its length; 0 for a clip without length. */
float FrameToPhase(const crAnimation* clip, int32_t frame) {
    return clip->m_duration > 0.0f ? static_cast<float>(frame) * kFrameTime / clip->m_duration : 0.0f;
}

int32_t CountFrames(const crAnimation* clip) {
    return static_cast<int32_t>(clip->m_duration * kFrameRate + 1.0f);
}

/** Number of steps between the frames of the clip, at least 1. */
float CountSteps(const crAnimation* clip) {
    const float steps = clip->m_duration * kFrameRate + 1.0f - 1.0f;
    return 1.0f - steps >= 0.0f ? 1.0f : steps;
}

/** True for a plan that meets the ball. */
bool HasContact(const SwingPlan* plan) {
    return plan->m_timeUntilStart >= 0.0f && !(plan->m_flags & SwingPlan::kMiss);
}

vec3 Negate(const vec3& v) {
    return { 0.0f - v.x, 0.0f - v.y, 0.0f - v.z, 0.0f - v.w };
}
vec3 Add(const vec3& a, const vec3& b) {
    return { a.x + b.x, a.y + b.y, a.z + b.z, a.w + b.w };
}
vec3 Subtract(const vec3& a, const vec3& b) {
    return { a.x - b.x, a.y - b.y, a.z - b.z, a.w - b.w };
}
/** Rounded before anything is added to it, as in the original. */
vec3 Scale(const vec3& v, float factor) {
    return { rage::RoundedProduct(v.x, factor), rage::RoundedProduct(v.y, factor), rage::RoundedProduct(v.z, factor),
             rage::RoundedProduct(v.w, factor) };
}
bool IsZero(const vec3& v) {
    return v.x == 0.0f && v.y == 0.0f && v.z == 0.0f;
}

const vec3& PlayerPosition(int32_t playerIndex) {
    return reinterpret_cast<const vec3&>(MatchSlots()->m_pPlayerMatrices[playerIndex]->m_aRows[3]);
}

/** Turns a vector by the first three rows of a matrix and moves it. */
vec3 Transform(const vec3& local, const vec3* axes, const vec3& origin) {
    return { axes[0].x * local.x + (axes[2].x * local.z + axes[1].x * local.y) + origin.x,
             axes[0].y * local.x + (axes[2].y * local.z + axes[1].y * local.y) + origin.y,
             axes[0].z * local.x + (axes[2].z * local.z + axes[1].z * local.y) + origin.z,
             local.w };
}

}  // namespace

/** pcrSwingBlender::~pcrSwingBlender @ 0x820DA170 | size: 0x8C */
pcrSwingBlender::~pcrSwingBlender() {
}

/** pcrSwingBlender::Start @ 0x820DA200 | size: 0x4EC */
void pcrSwingBlender::Start(const SwingPlan* plan, const vec3* targetPosition) {
    const crAnimation* clip = plan->m_clips.m_clips[0];

    m_blendEndPhase = plan->m_blendEndFrame + 1 == CountFrames(clip)
        ? 1.0f : FrameToPhase(clip, plan->m_blendEndFrame);
    if (m_blendEndPhase > 1.0f) {
        rage_DebugLog("Invalid blend end phase! (phase==%f, frame==%d)", m_blendEndPhase, plan->m_blendEndFrame);
        m_blendEndPhase = 1.0f;
    }

    m_contactTime = plan->m_snapshot.m_time > 0.0f ? plan->m_snapshot.m_time : MatchTime() + 1.0f;
    m_startTime = MatchTime() - plan->m_elapsedTime + plan->m_startDelay;
    m_contactPhase = FrameToPhase(clip, plan->m_contactFrame);
    m_anticipationPhase = FrameToPhase(clip, plan->m_anticipationFrame);
    m_previousPhase = 0.0f;
    m_phase = 0.0f;
    m_catchUpPhase = 1.0f;
    m_hasAnticipation = m_contactTime - plan->m_contactFrame * kFrameTime > m_startTime;

    // Without time to spare the swing is as fast as needed.
    float speed = 1.0f;
    if (HasContact(plan) && !m_hasAnticipation) {
        speed = plan->m_contactFrame * kFrameTime / (m_contactTime - m_startTime);
        const float phase = FrameToPhase(clip, m_catchUpFrames) + m_contactPhase;
        const float later = phase - m_contactPhase >= 0.0f ? phase : m_contactPhase;
        m_catchUpPhase = later - 1.0f >= 0.0f ? 1.0f : later;
    }

    if (HasContact(plan)) {
        const float frames = static_cast<float>(plan->m_contactFrame - plan->m_anticipationFrame);
        m_anticipationTime = m_contactTime - frames / speed * kFrameTime;
    } else {
        m_anticipationTime = plan->m_anticipationFrame * kFrameTime + m_startTime;
    }

    m_targetPosition = plan->m_flags & SwingPlan::kAbort ? PlayerPosition(m_playerIndex) : *targetPosition;
    FillPlayback(plan);

    const uint32_t playerBit = 1u << (m_playerIndex & 0x3F);
    PostGameMessagef(msgPlyr::kSwingAnimStart, (playerBit & 0xFF) | kEventSendNow, "f", speed);
    if (plan->m_flags & SwingPlan::kAbort) {
        PostGameMessage(msgPlyr::kSwingAbort, (playerBit & 0x7F) | kEventToEveryone, 0, nullptr);
    } else if (plan->m_flags & SwingPlan::kMiss) {
        const bool isBackhand = plan->m_hitZone >= HIT_ZONE_BH && plan->m_hitZone <= HIT_ZONE_BH + 7;
        PostGameMessagef(msgPlyr::kSwingMiss, (playerBit & 0x7F) | kEventToEveryone, "i", isBackhand ? 1 : 0);
    }
}

/**
 * pcrSwingBlender::UpdatePhase @ 0x820DA6F0 | size: 0x22C
 *
 * A miss or a broken-off swing never reaches the end: its last pose is held.
 */
void pcrSwingBlender::UpdatePhase(const SwingPlan* plan) {
    m_reservedAfterAnticipation = 0;
    if (plan->m_clips.CountClips() <= 0) {
        m_phase = 1.0f;
        return;
    }

    if (MatchTime() < m_startTime) {
        m_phase = 0.0f;
    } else if (!HasContact(plan)) {
        m_phase += g_timeManager.m_frameTime / CountSteps(plan->m_clips.m_clips[0]) * kFrameRate;
    } else if (m_hasAnticipation) {
        UpdatePhaseWithAnticipation(plan);
    } else {
        UpdatePhaseToContact(plan);
    }
    m_phase = Saturate(m_phase);

    if ((plan->m_flags & (SwingPlan::kMiss | SwingPlan::kAbort)) && m_phase == 1.0f) {
        if (m_phase > m_previousPhase) {
            rage_DebugLog("pcrSwingBlender::UpdatePhase--anim %s is kAnimFrozenAtEnd\n",
                          plan->m_clips.GetHeaviestClip()->m_name);
            PostGameMessage(msgPlyr::kAnimFrozenAtEnd, kEventSendNow, 0, nullptr);
        }
        m_phase -= 0.0001f;
    }
}

/**
 * pcrSwingBlender::UpdatePhaseWithAnticipation @ 0x820DA920 | size: 0x17C
 *
 * To the anticipation frame, on to the contact frame, then at normal speed.
 */
void pcrSwingBlender::UpdatePhaseWithAnticipation(const SwingPlan* plan) {
    const crAnimation* clip = plan->m_clips.m_clips[0];
    const float now = MatchTime();

    if (now <= m_anticipationTime) {
        const float part = (now - m_startTime) / (m_anticipationTime - m_startTime);
        m_phase = FrameToPhase(clip, plan->m_anticipationFrame) * part;
    } else if (now <= m_contactTime) {
        const float part = (now - m_anticipationTime) / (m_contactTime - m_anticipationTime);
        const float from = FrameToPhase(clip, plan->m_anticipationFrame);
        m_phase = (FrameToPhase(clip, plan->m_contactFrame) - from) * part + from;
    } else {
        m_phase = g_timeManager.m_frameTime / CountSteps(clip) * kFrameRate + m_phase;
    }
}

/**
 * pcrSwingBlender::UpdatePhaseToContact @ 0x820DAAA0 | size: 0x19C
 *
 * Evenly to the contact frame. The speed then changes to that of the clip,
 * which it has at m_catchUpPhase.
 */
void pcrSwingBlender::UpdatePhaseToContact(const SwingPlan* plan) {
    const crAnimation* clip = plan->m_clips.m_clips[0];
    const float now = MatchTime();
    const float contactPhase = FrameToPhase(clip, plan->m_contactFrame);

    if (now <= m_contactTime) {
        m_phase = contactPhase * ((now - m_startTime) / (m_contactTime - m_startTime));
        return;
    }
    const float clipSpeed = kFrameRate / CountSteps(clip);
    const float contactSpeed = plan->m_contactFrame * kFrameTime / (m_contactTime - m_startTime) * clipSpeed;
    const float part = Saturate((m_phase - contactPhase) / (m_catchUpPhase - contactPhase));
    m_phase = ((clipSpeed - contactSpeed) * part + contactSpeed) * g_timeManager.m_frameTime + m_phase;
}

/**
 * pcrSwingBlender::UpdatePose @ 0x820DAC40 | size: 0x180
 *
 * If the swing is blended out before the clip ends, the movement of the part
 * that is cut off is spread over the time from the contact to the blend.
 */
void pcrSwingBlender::UpdatePose(const SwingPlan* plan) {
    if (plan->m_clips.CountClips() <= 0) {
        m_motion = { 0.0f, 0.0f, 0.0f };
        return;
    }

    plan->m_clips.Sample(m_previousPhase, m_phase, &m_frame.m_dofs, &m_blendFrame.m_dofs);
    alignas(16) QuatPose pose = {};
    AnimFrame_GetPose(&m_frame.m_dofs, kAnimDofMoverTranslation, kAnimDofMoverRotation, 0, &pose);
    vec3 motion = { pose.m_translation[0], pose.m_translation[1], pose.m_translation[2], pose.m_translation[3] };

    if (m_phase > m_contactPhase && m_blendEndPhase < 1.0f) {
        const vec3 rest = plan->m_clips.GetMotion(m_blendEndPhase, 1.0f);
        const float to = m_phase - m_blendEndPhase >= 0.0f ? m_blendEndPhase : m_phase;
        const float from = m_previousPhase - m_contactPhase >= 0.0f ? m_previousPhase : m_contactPhase;
        motion = Add(motion, Scale(rest, (to - from) / (m_blendEndPhase - m_contactPhase)));
    }

    alignas(16) vec3 correction = { 0.0f, 0.0f, 0.0f };
    if (GetContactCorrection(plan, &correction)) {
        motion = Add(motion, correction);
    }
    m_motion = motion;
}

/** pcrSwingBlender::PostEvents @ 0x820DADC0 | size: 0x1BC */
void pcrSwingBlender::PostEvents(const SwingPlan* plan) {
    if (g_swingInFlightFlag != 0) {
        return;
    }

    const int targets = ((1u << (m_playerIndex & 0x3F)) & 0xFF) | kEventSendNow;
    if (!IsRunning()) {
        PostGameMessage(msgPlyr::kSwingAnimDone, targets, 0, nullptr);
    } else if (plan->HasSnapshot()) {
        const crAnimation* clip = plan->m_clips.m_clips[0];
        const float anticipation = FrameToPhase(clip, plan->m_anticipationFrame);
        const float contact = FrameToPhase(clip, plan->m_contactFrame);
        if (m_previousPhase < anticipation && m_phase >= anticipation) {
            PostGameMessage(msgPlyr::kSwingAnimSwing, targets, 0, nullptr);
        }
        if (m_previousPhase < contact && m_phase >= contact) {
            PostGameMessage(msgPlyr::kSwingAnimContact, targets, 0, nullptr);
        }
    }

    if (const crAnimation* clip = plan->m_clips.GetHeaviestClip()) {
        m_creature->m_animObserver->OnClipPlayed(clip->m_name, m_previousPhase, m_phase);
    }
}

/**
 * pcrSwingBlender::GetContactCorrection @ 0x820DAF80 | size: 0x1B4
 *
 * The creature is at m_targetPosition when the clip starts, but may stand
 * elsewhere. The difference is made up for evenly until the contact. False
 * if there is nothing to correct.
 */
bool pcrSwingBlender::GetContactCorrection(const SwingPlan* plan, vec3* outMotion) const {
    if (!(m_contactPhase > 0.0f) || !(m_previousPhase < m_contactPhase) || !(m_phase > 0.0f)
        || IsZero(m_targetPosition)) {
        return false;
    }

    // Clips are made for one side of the table.
    const bool isMirrored = MatchSlots()->m_bFarSide[m_playerIndex] == 0;
    vec3 motion = plan->m_clips.GetMotion(0.0f, m_previousPhase);
    plan->m_clips.GetMotion(0.0f, m_contactPhase);  // the original does not use the result
    if (isMirrored) {
        motion = Negate(motion);
    }
    vec3 difference = Subtract(Add(m_targetPosition, motion), PlayerPosition(m_playerIndex));
    if (IsZero(difference)) {
        return false;
    }
    if (isMirrored) {
        difference = Negate(difference);
    }

    const float to = m_contactPhase - m_phase >= 0.0f ? m_phase : m_contactPhase;
    *outMotion = Scale(difference, (to - m_previousPhase) / (m_contactPhase - m_previousPhase));
    return true;
}

/** pcrSwingBlender::FillPlayback @ 0x820DB138 | size: 0x320 */
void pcrSwingBlender::FillPlayback(const SwingPlan* plan) const {
    pcrPlayback* playback = PlaybackOf(m_playerIndex);
    const vec3* axes = reinterpret_cast<const vec3*>(MatchSlots()->GetPlayerMatrix(m_playerIndex));
    const crAnimation* clip = plan->m_clips.m_clips[0];

    const vec3 motion = plan->m_clips.GetMotion(0.0f, 1.0f);

    playback->m_isServe = 0;
    playback->m_isKindOne = 0;
    playback->m_hitZone = plan->m_hitZone;
    playback->m_endPosition = Transform(motion, axes, m_targetPosition);
    playback->m_contactPosition = Transform(plan->m_clips.m_contactPoint, axes,
                                            m_targetPosition);
    playback->m_anticipationTime = m_anticipationTime;

    if (HasContact(plan)) {
        const int32_t framesLeft = CountFrames(clip) - plan->m_contactFrame;
        playback->m_contactTime = m_contactTime;
        playback->m_endTime = (static_cast<float>(framesLeft) - 0.5f) * kFrameTime + m_contactTime;
    } else {
        playback->m_endTime = clip->m_duration + MatchTime();
        playback->m_contactTime = plan->m_contactFrame * kFrameTime + MatchTime();
    }
}
