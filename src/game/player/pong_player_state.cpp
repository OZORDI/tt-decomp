/**
 * pong_player_state.cpp — Player state queries and the per-frame animation update
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The queries at 0x820CDxxx run on the pongBlender (pongCreature +0xBC) and
 * tell what plays now: a swing, a serve, a junk swing or an emote.
 */

#include "pong_player_internal.hpp"
#include "anim/pcr_anim_blenders.hpp"
#include "anim/pcr_serve_blender.hpp"
#include "anim/pcr_swing_blender.hpp"
#include "game/data/gd_cr_data.hpp"
#include "game/player/player_char_data.hpp"
#include "pong_blender.hpp"

#include <initializer_list>

using namespace pongGuest;

/**
 * pongBlender::IsSwinging @ 0x820CD550 | size: 0x48 (was IsSwingTimerActive)
 *
 * True until the phase of the current swing reaches the end of its blend.
 */
bool pongBlender::IsSwinging() const {
    if (!m_swingBlender) {
        return false;
    }
    return m_swingBlender->IsRunning();
}

/**
 * pongBlender::IsServing @ 0x820CD598 | size: 0x58 (was IsRecovering)
 *
 * True while the serve waits for the ball or its phase is below 1.
 */
bool pongBlender::IsServing() const {
    if (!m_serveBlender) {
        return false;
    }
    if (m_serveBlender->m_isWaiting) {
        return true;
    }
    return !(m_serveBlender->m_phase >= 1.0f);           // NaN counts as serving
}

/**
 * pongBlender::IsJunkSwinging @ 0x820CD5F0 | size: 0x70 (was IsSwingPhaseBlocked)
 *
 * True while a junk swing waits for its start (a NaN counts as waiting) or its
 * player has a clip that runs.
 */
bool pongBlender::IsJunkSwinging() const {
    return m_junkSwingBlender && !m_junkSwingBlender->IsStopped();
}

/**
 * pongBlender::IsEmoting @ 0x820CD660 | size: 0x54 (was IsCreatureStateReady)
 *
 * True in the play mode for emotes once the emote blender has a clip (its
 * virtual function 7).
 */
bool pongBlender::IsEmoting() const {
    if (!m_isEmoteStarted) {
        return false;
    }
    return m_emoteBlender->HasClip();
}

/**
 * pongBlender::IsReactingToPoint @ 0x820CD6B8 | size: 0x80 (was IsCreatureState2Active)
 *
 * True while the post-point blender has a clip (its virtual function 7) that
 * is not over (6).
 */
bool pongBlender::IsReactingToPoint() const {
    if (!m_postPointBlender) {
        return false;
    }
    if (m_postPointBlender->IsStopped()) {
        return false;
    }
    return m_postPointBlender->HasClip();
}

/**
 * pongBlender::UpdateAnimationState @ 0x820CD228 | size: 0x18C
 *
 * Starts the face for the clip after a point when the post-point blender could
 * not start one, updates the pose, then puts every DOF of the frame on the
 * skeleton: of the blended one while the blend weight lies in [0, 1], else of
 * m_frame.
 */
void pongBlender::UpdateAnimationState() {
    if (m_postPointBlender && m_postPointBlender->m_startFailed)
        StartPostPoint();

    UpdateFrame();

    const AnimFrame* frame = &m_frame;
    if (m_blendWeight >= 0.0f && m_blendWeight <= 1.0f) {
        BlendFrame(&m_frame);
        frame = &m_blendFrame;
    }

    AnimSkeleton_ApplyFrame(m_skeleton, frame);
}

/**
 * pongBlender::GetSwingTargetVector @ 0x820CD7B0 | size: 0x154
 *
 * How far the running clip moved the creature:
 *   - swinging: m_motion of the swing blender, negated when the handedness byte
 *     of the character (+0x104 of its data at +0x2C) differs from the side of
 *     the court
 *   - junk swinging: the motion of that clip
 *   - serving: m_motion of the serve blender
 * Otherwise x, y and z are zero; the original leaves the fourth lane unset.
 */
vec3 pongBlender::GetSwingTargetVector() const {
    if (IsSwinging()) {
        const uint32_t playerIndex = m_swingBlender->m_playerIndex;
        vec3 target = m_swingBlender->m_motion;

        const uint8_t facesNegZ = GetPlayerCharData(playerIndex).m_pCreature->m_bFacingDownNegZ;
        if (facesNegZ != MatchSlots()->m_bFarSide[playerIndex]) {
            target.x    = g_hitVectorFlip.x - target.x;
            target.y    = g_hitVectorFlip.y - target.y;
            target.z    = g_hitVectorFlip.z - target.z;
            target._pad = g_hitVectorFlip._pad - target._pad;
        }
        return target;
    }

    if (IsJunkSwinging()) {
        return m_junkSwingBlender->GetMotion();
    }
    if (IsServing())
        return m_serveBlender->m_motion;
    return {};
}

/**
 * pongBlender::CanStartJunkSwing @ 0x820CC3C8 | size: 0xC8 (was CanAcceptSwingInput)
 *
 * True when nothing plays: no junk swing, swing, serve, clip after a point or
 * emote. Only pongCreature_StartJunkSwing asks. IsSwingSystemIdle is the same
 * test in another order.
 */
bool pongBlender::CanStartJunkSwing() const {
    if (IsJunkSwinging())
        return false;

    if (IsSwinging())
        return false;

    if (IsServing())
        return false;

    if (IsReactingToPoint())
        return false;

    if (IsEmoting())
        return false;

    return true;
}

/**
 * pongBlender::CancelSwing @ 0x820CD908 | size: 0x150
 *
 * Stops the swing, the serve and the junk swing, each if it runs. The debug
 * texts give the three blenders their names.
 */
void pongBlender::CancelSwing() {
    if (m_swingBlender)
    {
        if (m_swingBlender->IsRunning()) {
            m_swingBlender->Stop();
            rage_DebugLog("Interrupting Player %d Swing Blender",
                          m_playerIndex);
        }
    }

    if (IsServing())
    {
        m_serveBlender->Reset();
        rage_DebugLog("Interrupting Player %d Serve Blender",
                          m_playerIndex);
    }

    if (IsJunkSwinging())
    {
        m_junkSwingBlender->Reset();
        rage_DebugLog("Interrupting Player %d Junk Swing Blender",
                          m_playerIndex);
    }
}

/**
 * pongBlender::IsPastBlendOut @ 0x820CDA58 | size: 0x27C (was IsSwingApexReached)
 *
 * Whether the running clip has passed its BlendOutFrame, from which on the
 * movement comes back:
 *
 *  1. An emote or a clip after a point: false.
 *  2. A swing with a chosen solver: true without a contact, otherwise the
 *     phase of the swing is compared.
 *  3. A junk swing: false while it waits, otherwise its phase is compared.
 *  4. A serve: false while it waits or without a clip, otherwise its phase is
 *     compared.
 *  5. Nothing plays: true.
 */
bool pongBlender::IsPastBlendOut() const {
    if (IsEmoting() || IsReactingToPoint())
        return false;

    if (IsSwinging() && m_selectedSolver) {
        if (!(m_selectedSolver->m_plan.m_snapshot.m_time > g_kZero))
            return true;

        const float speed = m_selectedSolver->m_plan.m_clips.m_clips[0]->m_duration;
        float clipEnd = g_kZero;
        if (speed > g_kZero)
            clipEnd = (float)m_selectedSolver->m_plan.m_blendOutFrame * g_clipFrameTime / speed;
        return m_swingBlender->m_phase > clipEnd;
    }

    if (IsJunkSwinging()) {
        return m_junkSwingBlender->HasWaited() && m_junkSwingBlender->GetPhase() >= m_junkSwingBlender->GetBlendOutPhase();
    }

    if (!IsServing())
        return true;
    if (m_serveBlender->m_isWaiting || !m_serveBlender->m_serve)
        return false;
    return m_serveBlender->m_phase >= m_serveBlender->GetBlendOutPhase();
}

/**
 * pongBlender::IsAnticipating @ 0x820CDCD8 | size: 0xE8 (was IsBeforeSwingPeak)
 *
 * A swing before its AnticipationFrame, or a serve between its ReleaseFrame and
 * its AnticipationFrame (0x820DD298).
 *
 * The original asks twice whether a swing runs; the second time cannot change
 * the result.
 */
bool pongBlender::IsAnticipating() const {
    if (IsSwinging())
        return m_swingBlender->m_anticipationPhase > m_swingBlender->m_phase;

    if (IsServing())
        return m_serveBlender->IsAnticipating();

    return false;
}

/**
 * pongBlender::IsSwingSystemIdle @ 0x820CDDC0 | size: 0xD4
 *
 * True when nothing plays: no junk swing, swing, emote, clip after a point or
 * serve. The same test as CanStartJunkSwing in another order.
 */
bool pongBlender::IsSwingSystemIdle() const {
    if (IsJunkSwinging())
        return false;

    if (IsSwinging())
        return false;

    if (IsEmoting())
        return false;

    if (IsReactingToPoint())
        return false;

    if (IsServing())
        return false;

    return true;
}

/**
 * pongBlender::IsInReturnPosition @ 0x820CDE98 | size: 0x168
 *
 * Called from pcrPostPointBlender::Start.
 *
 * During a swing: false for a plan that aborts, misses or can still hit the
 * ball (0x820D6AA0); otherwise whether the swing has passed its BlendOutFrame.
 * Without a swing: true unless a junk swing or a serve plays.
 */
bool pongBlender::IsInReturnPosition() const {
    if (IsSwinging()) {
        const uint8_t flags = m_selectedSolver->m_plan.m_flags;  // SwingPlan::Flags
        if ((flags & 0x8) || (flags & 0x4))
            return false;
        if (SwingPlan_CanHitBall(&m_selectedSolver->m_plan))
            return false;

        const float speed = m_selectedSolver->m_plan.m_clips.m_clips[0]->m_duration;
        float clipEnd = g_kZero;
        if (speed > g_kZero)
            clipEnd = (float)m_selectedSolver->m_plan.m_blendOutFrame * g_clipFrameTime / speed;
        return m_swingBlender->m_phase >= clipEnd;
    }

    return !IsJunkSwinging() && !IsServing();
}

/**
 * pongPlayer::CanWalk @ 0x82195890 | size: 0x80 (was CheckOpponentSwingApex)
 *
 * True when the mover of the creature is switched on (bit 0 of its flags), the
 * running clip is past its blend-out and no emote has been started.
 */
bool pongPlayer::CanWalk() const {
    const pongCreature* const creature = m_creature;
    return (creature->m_mover->m_flags & 1) != 0
        && creature->m_blender->IsPastBlendOut()
        && creature->m_isEmoteStarted == 0
        && creature->m_isPointOver == 0;
}

/**
 * pongPlayer::CanHitBall @ 0x82192578 | size: 0x54 (was IsLocomotionReady)
 *
 * Whether the plan of the chosen swing can still hit the ball. False when no
 * swing is chosen.
 */
bool pongPlayer::CanHitBall() const {
    pcrSwingSolver* swing = m_creature->m_blender->m_selectedSolver;
    return swing && SwingPlan_CanHitBall(&swing->m_plan);
}

/** pongBlender::GetPlannedContact @ 0x820CE000 | size: 0x8C (was pongPlayerState_GetActiveSwing) */
const gdBallPredictSample* pongBlender::GetPlannedContact() const {
    if (!IsSwinging() || !m_selectedSolver)
        return nullptr;
    const gdBallPredictSample* const contact = &m_selectedSolver->m_plan.m_snapshot;
    return contact->m_time > 0.0f ? contact : nullptr;
}

/** pongBlender::GetSolver @ 0x820CE3F0 | size: 0x64 (was pongPlayerState_GetSwing) */
pcrSwingSolver* pongBlender::GetSolver(uint32_t index) const {
    return index <= 4 ? m_swingSolvers[index] : nullptr;
}

/** pongBlender::SetSwingTarget @ 0x820CD468 | size: 0x94 (was pongPlayerState_SetSwingTarget) */
void pongBlender::SetSwingTarget(const vec3* targetPosition) {
    if (IsSwinging() && m_selectedSolver)
        return;  // the original writes the position of the chosen solver back unchanged

    for (pcrSwingSolver* solver : m_swingSolvers) {
        if (solver)
            solver->m_targetPosition = *targetPosition;
    }
}
