/**
 * pong_player_state.cpp — Player state queries and the per-frame animation update
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The queries at 0x820CDxxx run on the pongBlender (pongCreature +0xBC) and
 * tell what plays now: a swing, a serve, a junk swing or an emote.
 */

#include "pong_player_internal.hpp"
#include "anim/pcr_anim_blenders.hpp"
#include "anim/pcr_swing_blender.hpp"
#include "game/data/gd_cr_data.hpp"
#include "game/player/player_char_data.hpp"
#include "pong_blender.hpp"
#include "platform/host_address.h"

#include <initializer_list>

using namespace pongGuest;

extern bool pcrFaceAnimBlender_StartPostPoint(void* playerState);              // @ 0x820CC490
struct AnimDof;
extern void AnimSkeleton_ApplyDof(AnimDof* dof, float unused, void* skeleton);          // @ 0x8224C128
extern void AnimSkeleton_ApplyDofRootOnly(AnimDof* dof, float unused, void* skeleton);  // @ 0x8224C288

/**
 * pongBlender::IsSwinging @ 0x820CD550 | size: 0x48 (was IsSwingTimerActive)
 *
 * True until the phase of the current swing reaches the end of its blend.
 */
bool pongPlayer::IsSwinging() const {
    if (!m_pSwingBlender) {
        return false;
    }
    return m_pSwingBlender->IsRunning();
}

/**
 * pongBlender::IsServing @ 0x820CD598 | size: 0x58 (was IsRecovering)
 *
 * True while the serve waits for the ball or its phase is below 1.
 */
bool pongPlayer::IsServing() const {
    if (!m_pServeBlender) {
        return false;
    }
    if (m_pServeBlender->m_isWaiting) {
        return true;
    }
    return !(m_pServeBlender->m_phase >= g_recoveryTimerThreshold);           // NaN counts as serving
}

/**
 * pongBlender::IsJunkSwinging @ 0x820CD5F0 | size: 0x70 (was IsSwingPhaseBlocked)
 *
 * True while a junk swing waits for its start (a NaN counts as waiting) or its
 * player has a clip that runs.
 */
bool pongPlayer::IsJunkSwinging() const {
    return m_pJunkSwingBlender && !m_pJunkSwingBlender->IsStopped();
}

/**
 * pongBlender::IsEmoting @ 0x820CD660 | size: 0x54 (was IsCreatureStateReady)
 *
 * True in the play mode for emotes once the emote blender has a clip (its
 * virtual function 7).
 */
bool pongPlayer::IsEmoting() const {
    if (!m_isEmoteStarted) {
        return false;
    }
    return m_pEmoteBlender->HasClip();
}

/**
 * pongBlender::IsReactingToPoint @ 0x820CD6B8 | size: 0x80 (was IsCreatureState2Active)
 *
 * True while the post-point blender has a clip (its virtual function 7) that
 * is not over (6).
 */
bool pongPlayer::IsReactingToPoint() const {
    if (!m_pPostPointBlender) {
        return false;
    }
    if (m_pPostPointBlender->IsStopped()) {
        return false;
    }
    return m_pPostPointBlender->HasClip();
}

/**
 * pongBlender::UpdateAnimationState @ 0x820CD228 | size: 0x18C
 *
 * Starts the face for the clip after a point when the post-point blender could
 * not start one, updates the pose, then puts every DOF of the frame on the
 * skeleton: of the one at +0x50 while the blend weight lies in [0, 1], else of
 * the one at +0x20.
 */
void pongPlayer::UpdateAnimationState() {
    if (m_pPostPointBlender && m_pPostPointBlender->m_startFailed)
        pcrFaceAnimBlender_StartPostPoint(this);

    pongBlender_UpdateFrame(this);

    uint8_t* const locomotionList = reinterpret_cast<uint8_t*>(&m_animFrame);
    uint8_t* const timedList      = reinterpret_cast<uint8_t*>(&m_blendFrame);

    // A NaN timer is outside the range.
    const bool timerInRange = m_blendWeight >= g_kFloatZero
                           && m_blendWeight <= g_kFloatOne;
    if (timerInRange)
        pongBlender_BlendFrame(static_cast<pongBlender*>(this), reinterpret_cast<AnimFrame*>(locomotionList));

    const uint8_t* list = timerInRange ? timedList : locomotionList;
    const bool useTransition =
        (FieldAt<uint32_t>(ReadGuestPtr<void>(m_pSkeleton, 0x04), 0x14) & 1) != 0;

    const uint32_t* entries = ReadGuestPtr<uint32_t>(list, 0x08);
    const uint16_t  count   = FieldAt<uint16_t>(list, 0x0C);
    for (uint16_t i = 0; i < count; ++i) {
        AnimDof* dof = static_cast<AnimDof*>(HostPointer(entries[i]));
        if (useTransition)
            AnimSkeleton_ApplyDofRootOnly(dof, g_kFloatZero, m_pSkeleton);
        else
            AnimSkeleton_ApplyDof(dof, g_kFloatZero, m_pSkeleton);
    }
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
vec3 pongPlayer::GetSwingTargetVector() const {
    if (IsSwinging()) {
        const uint32_t playerIndex = m_pSwingBlender->m_playerIndex;
        vec3 target = m_pSwingBlender->m_motion;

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
        return m_pJunkSwingBlender->GetMotion();
    }
    if (IsServing())
        return m_pServeBlender->m_motion;
    return {};
}

/**
 * pongBlender::CanStartJunkSwing @ 0x820CC3C8 | size: 0xC8 (was CanAcceptSwingInput)
 *
 * True when nothing plays: no junk swing, swing, serve, clip after a point or
 * emote. Only pongCreature_StartJunkSwing asks. IsSwingSystemIdle is the same
 * test in another order.
 */
bool pongPlayer::CanStartJunkSwing() const {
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
void pongPlayer::CancelSwing() {
    if (m_pSwingBlender)
    {
        if (m_pSwingBlender->IsRunning()) {
            m_pSwingBlender->Stop();
            rage_DebugLog("Interrupting Player %d Swing Blender",
                          static_cast<const pongBlender*>(this)->PlayerIndex());
        }
    }

    if (IsServing())
    {
        pcrServeBlender_Reset(m_pServeBlender);
        rage_DebugLog("Interrupting Player %d Serve Blender",
                          static_cast<const pongBlender*>(this)->PlayerIndex());
    }

    if (IsJunkSwinging())
    {
        m_pJunkSwingBlender->Reset();
        rage_DebugLog("Interrupting Player %d Junk Swing Blender",
                          static_cast<const pongBlender*>(this)->PlayerIndex());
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
bool pongPlayer::IsPastBlendOut() const {
    if (IsEmoting() || IsReactingToPoint())
        return false;

    if (IsSwinging() && m_pSelectedSolver) {
        if (!(m_pSelectedSolver->m_plan.m_snapshot.m_time > g_kZero))
            return true;

        const float speed = m_pSelectedSolver->m_plan.m_clips.m_clips[0]->m_duration;
        float clipEnd = g_kZero;
        if (speed > g_kZero)
            clipEnd = (float)m_pSelectedSolver->m_plan.m_blendOutFrame * g_kSwingScaleFactor / speed;
        return m_pSwingBlender->m_phase > clipEnd;
    }

    if (IsJunkSwinging()) {
        return m_pJunkSwingBlender->HasWaited() && m_pJunkSwingBlender->GetPhase() >= m_pJunkSwingBlender->GetBlendOutPhase();
    }

    if (!IsServing())
        return true;
    if (m_pServeBlender->m_isWaiting || !m_pServeBlender->m_pServe)
        return false;
    return m_pServeBlender->m_phase >= pcrServeBlender_GetBlendOutPhase(m_pServeBlender);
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
bool pongPlayer::IsAnticipating() const {
    if (IsSwinging())
        return m_pSwingBlender->m_anticipationPhase > m_pSwingBlender->m_phase;

    if (IsServing())
        return pcrServeBlender_IsAnticipating(m_pServeBlender);

    return false;
}

/**
 * pongBlender::IsSwingSystemIdle @ 0x820CDDC0 | size: 0xD4
 *
 * True when nothing plays: no junk swing, swing, emote, clip after a point or
 * serve. The same test as CanStartJunkSwing in another order.
 */
bool pongPlayer::IsSwingSystemIdle() const {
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
bool pongPlayer::IsInReturnPosition() const {
    if (IsSwinging()) {
        const uint8_t flags = m_pSelectedSolver->m_plan.m_flags;  // SwingPlan::Flags
        if ((flags & 0x8) || (flags & 0x4))
            return false;
        if (SwingPlan_CanHitBall(&m_pSelectedSolver->m_plan))
            return false;

        const float speed = m_pSelectedSolver->m_plan.m_clips.m_clips[0]->m_duration;
        float clipEnd = g_kZero;
        if (speed > g_kZero)
            clipEnd = (float)m_pSelectedSolver->m_plan.m_blendOutFrame * g_kSwingScaleFactor / speed;
        return m_pSwingBlender->m_phase >= clipEnd;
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
    pcrSwingSolver* swing = m_creature->m_blender->m_pSelectedSolver;
    return swing && SwingPlan_CanHitBall(&swing->m_plan);
}

/**
 * pongPlayer_IsInReturnPosition @ 0x820CDE98 (was pongPlayer_DE98_g)
 *
 * Free-function form of pongPlayer::IsInReturnPosition, for callers that hold
 * the blender as a plain pointer.
 */
bool pongPlayer_IsInReturnPosition(void* playerState) {
    return static_cast<const pongPlayer*>(playerState)->IsInReturnPosition();
}

/**
 * pongBlender_GetPlannedContact @ 0x820CE000 | size: 0x8C (was pongPlayerState_GetActiveSwing)
 *
 * The ball at the contact that the running swing plans, null without a swing
 * or a contact. The first word is the time.
 */
extern "C" void* pongBlender_GetPlannedContact(pongPlayer* self) {
    if (!self->IsSwinging() || !self->m_pSelectedSolver) {
        return nullptr;
    }
    float* progress = &self->m_pSelectedSolver->m_plan.m_snapshot.m_time;
    return *progress > g_kZero ? progress : nullptr;
}

/**
 * pongBlender_GetSolver @ 0x820CE3F0 | size: 0x64 (was pongPlayerState_GetSwing)
 *
 * Swing solver `index` (0..4), null when the index is out of range.
 */
extern "C" void* pongBlender_GetSolver(pongPlayer* self, uint32_t index) {
    return index <= 4 ? self->m_pSwingSolvers[index] : nullptr;
}

/**
 * pongBlender_SetSwingTarget @ 0x820CD468 | size: 0x94 (was pongPlayerState_SetSwingTarget)
 *
 * Stores the target position in every solver. During a swing nothing changes:
 * there the original loads the position of the chosen solver and writes it
 * back.
 */
void pongBlender_SetSwingTarget(void* playerState, vec3* targetPosition) {
    pongPlayer* state = static_cast<pongPlayer*>(playerState);

    if (state->IsSwinging() && state->m_pSelectedSolver)
        return;

    for (pcrSwingSolver* swing : state->m_pSwingSolvers) {
        if (swing)
            swing->m_targetPosition = *targetPosition;
    }
}
