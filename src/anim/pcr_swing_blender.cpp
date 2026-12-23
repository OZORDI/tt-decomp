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
#include "game/network/pong_net_events.hpp"
#include "game/player/pong_player_internal.hpp"
#include "rage/animation/anim_math.hpp"

extern "C" void nop_8240E6D0(const char* format, ...);  // @ 0x8240E6D0  debug output, empty in this build
extern void rage_crAnimFrame_Dtor(void* frame);         // @ 0x820EB628

using namespace pongGuest;

namespace {

constexpr float kFrameTime = 1.0f / 30.0f;  // @ 0x82079BB8
constexpr float kFrameRate = 30.0f;         // @ 0x82079BBC

enum SwingMessage {
    MESSAGE_SWING_STARTED      = 0x1008,  // "f": speed up to the contact, 1 is that of the clip
    MESSAGE_SWING_ANTICIPATION = 0x1009,
    MESSAGE_SWING_CONTACT      = 0x100A,
    MESSAGE_SWING_ENDED        = 0x100B,
    MESSAGE_SWING_MISS         = 0x100C,  // "i": 1 for a backhand
    MESSAGE_SWING_ABORT        = 0x100D,
    MESSAGE_SWING_FROZEN       = 0x1016,
};

float MatchTime() {
    return FieldAt<float>(g_pongMatchTiming, 0x30);
}

/** 0 to 1; NaN becomes 0. */
float Saturate(float value) {
    const float raised = value >= 0.0f ? value : 0.0f;
    return raised - 1.0f >= 0.0f ? 1.0f : raised;
}

/** A frame of the clip as a fraction of its length; 0 for a clip without length. */
float FrameToPhase(const AnimClip* clip, int32_t frame) {
    return clip->m_duration > 0.0f ? static_cast<float>(frame) * kFrameTime / clip->m_duration : 0.0f;
}

int32_t CountFrames(const AnimClip* clip) {
    return static_cast<int32_t>(clip->m_duration * kFrameRate + 1.0f);
}

/** Number of steps between the frames of the clip, at least 1. */
float CountSteps(const AnimClip* clip) {
    const float steps = clip->m_duration * kFrameRate + 1.0f - 1.0f;
    return 1.0f - steps >= 0.0f ? 1.0f : steps;
}

/** True for a plan that meets the ball. */
bool HasContact(const SwingPlan* plan) {
    return plan->m_timeUntilStart >= 0.0f && !(plan->m_flags & SwingPlan::kMiss);
}

vec3 Negate(const vec3& v) {
    return { 0.0f - v.x, 0.0f - v.y, 0.0f - v.z, 0.0f - v._pad };
}
vec3 Add(const vec3& a, const vec3& b) {
    return { a.x + b.x, a.y + b.y, a.z + b.z, a._pad + b._pad };
}
vec3 Subtract(const vec3& a, const vec3& b) {
    return { a.x - b.x, a.y - b.y, a.z - b.z, a._pad - b._pad };
}
vec3 Scale(const vec3& v, float factor) {
    return { v.x * factor, v.y * factor, v.z * factor, v._pad * factor };
}
bool IsZero(const vec3& v) {
    return v.x == 0.0f && v.y == 0.0f && v.z == 0.0f;
}

const vec3& PlayerPosition(int32_t playerIndex) {
    return FieldAt<vec3>(MatchSlots()->m_pTransform[playerIndex], 0x30);
}

/** Turns a vector by the first three rows of a matrix and moves it. */
vec3 Transform(const vec3& local, const vec3* axes, const vec3& origin) {
    return { axes[0].x * local.x + (axes[2].x * local.z + axes[1].x * local.y) + origin.x,
             axes[0].y * local.x + (axes[2].y * local.z + axes[1].y * local.y) + origin.y,
             axes[0].z * local.x + (axes[2].z * local.z + axes[1].z * local.y) + origin.z,
             local._pad };
}

}  // namespace

/** pcrSwingBlender::~pcrSwingBlender @ 0x820DA170 | size: 0x8C */
pcrSwingBlender::~pcrSwingBlender() {
    rage_crAnimFrame_Dtor(&m_blendFrame);
    rage_crAnimFrame_Dtor(&m_frame);
}

/** pcrSwingBlender::Start @ 0x820DA200 | size: 0x4EC (was pg_A200) */
void pcrSwingBlender::Start(const SwingPlan* plan, const vec3* targetPosition) {
    const AnimClip* clip = plan->m_clips.m_clips[0];

    m_blendEndPhase = plan->m_blendEndFrame + 1 == CountFrames(clip)
        ? 1.0f : FrameToPhase(clip, plan->m_blendEndFrame);
    if (m_blendEndPhase > 1.0f) {
        nop_8240E6D0("Invalid blend end phase! (phase==%f, frame==%d)", m_blendEndPhase, plan->m_blendEndFrame);
        m_blendEndPhase = 1.0f;
    }

    m_contactTime = plan->m_snapshot.m_time > 0.0f ? plan->m_snapshot.m_time : MatchTime() + 1.0f;
    m_startTime = MatchTime() - plan->m_unk128 + plan->m_unk12C;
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
    PostGameMessagef(MESSAGE_SWING_STARTED, (playerBit & 0xFF) | 0x40, "f", speed);
    if (plan->m_flags & SwingPlan::kAbort) {
        PostGameMessage(MESSAGE_SWING_ABORT, (playerBit & 0x7F) | 0x80, 0, nullptr);
    } else if (plan->m_flags & SwingPlan::kMiss) {
        const bool isBackhand = plan->m_hitZone >= HIT_ZONE_BACKHAND && plan->m_hitZone <= HIT_ZONE_BACKHAND + 7;
        PostGameMessagef(MESSAGE_SWING_MISS, (playerBit & 0x7F) | 0x80, "i", isBackhand ? 1 : 0);
    }
}

/**
 * pcrSwingBlender::UpdatePhase @ 0x820DA6F0 | size: 0x22C
 *
 * A miss or a broken-off swing never reaches the end: its last pose is held.
 */
void pcrSwingBlender::UpdatePhase(const SwingPlan* plan) {
    m_unk8D = 0;
    if (plan->m_clips.CountClips() <= 0) {
        m_phase = 1.0f;
        return;
    }

    if (MatchTime() < m_startTime) {
        m_phase = 0.0f;
    } else if (!HasContact(plan)) {
        m_phase += g_cm_frameTime / CountSteps(plan->m_clips.m_clips[0]) * kFrameRate;
    } else if (m_hasAnticipation) {
        UpdatePhaseWithAnticipation(plan);
    } else {
        UpdatePhaseToContact(plan);
    }
    m_phase = Saturate(m_phase);

    if ((plan->m_flags & (SwingPlan::kMiss | SwingPlan::kAbort)) && m_phase == 1.0f) {
        if (m_phase > m_previousPhase) {
            nop_8240E6D0("pcrSwingBlender::UpdatePhase--anim %s is kAnimFrozenAtEnd\n",
                         plan->m_clips.GetHeaviestClip()->m_name);
            PostGameMessage(MESSAGE_SWING_FROZEN, 0x40, 0, nullptr);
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
    const AnimClip* clip = plan->m_clips.m_clips[0];
    const float now = MatchTime();

    if (now <= m_anticipationTime) {
        const float part = (now - m_startTime) / (m_anticipationTime - m_startTime);
        m_phase = FrameToPhase(clip, plan->m_anticipationFrame) * part;
    } else if (now <= m_contactTime) {
        const float part = (now - m_anticipationTime) / (m_contactTime - m_anticipationTime);
        const float from = FrameToPhase(clip, plan->m_anticipationFrame);
        m_phase = (FrameToPhase(clip, plan->m_contactFrame) - from) * part + from;
    } else {
        m_phase = g_cm_frameTime / CountSteps(clip) * kFrameRate + m_phase;
    }
}

/**
 * pcrSwingBlender::UpdatePhaseToContact @ 0x820DAAA0 | size: 0x19C
 *
 * Evenly to the contact frame. The speed then changes to that of the clip,
 * which it has at m_catchUpPhase.
 */
void pcrSwingBlender::UpdatePhaseToContact(const SwingPlan* plan) {
    const AnimClip* clip = plan->m_clips.m_clips[0];
    const float now = MatchTime();
    const float contactPhase = FrameToPhase(clip, plan->m_contactFrame);

    if (now <= m_contactTime) {
        m_phase = contactPhase * ((now - m_startTime) / (m_contactTime - m_startTime));
        return;
    }
    const float clipSpeed = kFrameRate / CountSteps(clip);
    const float contactSpeed = plan->m_contactFrame * kFrameTime / (m_contactTime - m_startTime) * clipSpeed;
    const float part = Saturate((m_phase - contactPhase) / (m_catchUpPhase - contactPhase));
    m_phase = ((clipSpeed - contactSpeed) * part + contactSpeed) * g_cm_frameTime + m_phase;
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

    plan->m_clips.Sample(m_previousPhase, m_phase, &m_frame, &m_blendFrame);
    alignas(16) QuatPose pose = {};
    AnimFrame_GetPose(&m_frame, kAnimDofMoverTranslation, kAnimDofMoverRotation, 0, &pose);
    vec3 motion = { pose.m_translation[0], pose.m_translation[1], pose.m_translation[2], pose.m_translation[3] };

    if (m_phase > m_contactPhase && m_blendEndPhase < 1.0f) {
        alignas(16) vec3 rest;
        ClipStack_GetMotion(&rest, &plan->m_clips, m_blendEndPhase, 1.0f);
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

    const int targets = ((1u << (m_playerIndex & 0x3F)) & 0xFF) | 0x40;
    if (!IsRunning()) {
        PostGameMessage(MESSAGE_SWING_ENDED, targets, 0, nullptr);
    } else if (plan->HasSnapshot()) {
        const AnimClip* clip = plan->m_clips.m_clips[0];
        const float anticipation = FrameToPhase(clip, plan->m_anticipationFrame);
        const float contact = FrameToPhase(clip, plan->m_contactFrame);
        if (m_previousPhase < anticipation && m_phase >= anticipation) {
            PostGameMessage(MESSAGE_SWING_ANTICIPATION, targets, 0, nullptr);
        }
        if (m_previousPhase < contact && m_phase >= contact) {
            PostGameMessage(MESSAGE_SWING_CONTACT, targets, 0, nullptr);
        }
    }

    if (const AnimClip* clip = plan->m_clips.GetHeaviestClip()) {
        m_creature->m_animObserver->OnClipPlayed(clip->m_name, m_previousPhase, m_phase);
    }
}

/**
 * pcrSwingBlender::GetContactCorrection @ 0x820DAF80 | size: 0x1B4
 *
 * The creature is at m_targetPosition when the clip starts, but may stand
 * elsewhere. The difference is made up for evenly until the contact. False
 * if there is nothing to correct. The original also works out the movement
 * up to the contact, without using it.
 */
bool pcrSwingBlender::GetContactCorrection(const SwingPlan* plan, vec3* outMotion) const {
    if (!(m_contactPhase > 0.0f) || !(m_previousPhase < m_contactPhase) || !(m_phase > 0.0f)
        || IsZero(m_targetPosition)) {
        return false;
    }

    // Clips are made for one side of the table.
    const bool isMirrored = MatchSlots()->m_side[m_playerIndex] == 0;
    alignas(16) vec3 motion;
    ClipStack_GetMotion(&motion, &plan->m_clips, 0.0f, m_previousPhase);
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
    const vec3* axes = static_cast<const vec3*>(MatchSlots()->m_pTransform[m_playerIndex]);
    const AnimClip* clip = plan->m_clips.m_clips[0];

    alignas(16) vec3 motion;
    ClipStack_GetMotion(&motion, &plan->m_clips, 0.0f, 1.0f);

    playback->m_isServe = 0;
    playback->m_isKindOne = 0;
    playback->m_hitZone = plan->m_hitZone;
    playback->m_endPosition = Transform(motion, axes, m_targetPosition);
    playback->m_contactPosition = Transform(reinterpret_cast<const vec3&>(plan->m_clips.m_unk30[0]), axes,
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
