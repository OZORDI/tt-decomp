/**
 * pong_player_state.cpp — Player state queries and the per-frame animation update
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The queries at 0x820CDxxx run on the player state (pongPlayer +0xBC) and
 * decide whether a swing, a recovery or a movement may start.
 */

#include "pong_player_internal.hpp"
#include "anim/pcr_swing_blender.hpp"
#include "pong_blender.hpp"
#include "platform/host_address.h"

#include <initializer_list>

using namespace pongGuest;

extern void crAnimBlenderState_Init(void* animSubState);                       // @ 0x8224C810
extern void pcrAnimState_ComputePosition(vec3* out, pongAnimState* animState);   // @ 0x820DC938
extern bool pcrFaceAnimBlender_StartPostPoint(void* playerState);              // @ 0x820CC490
struct AnimDof;
extern void AnimSkeleton_ApplyDof(AnimDof* dof, float unused, void* skeleton);          // @ 0x8224C128
extern void AnimSkeleton_ApplyDofRootOnly(AnimDof* dof, float unused, void* skeleton);  // @ 0x8224C288

/**
 * pongPlayerState::IsSwingTimerActive @ 0x820CD550 | size: 0x48
 *
 * True until the phase of the current swing reaches the end of its blend.
 */
bool pongPlayer::IsSwingTimerActive() const {
    if (!m_pSwingBlender) {
        return false;
    }
    return m_pSwingBlender->IsRunning();
}

/**
 * pongPlayerState::IsRecovering @ 0x820CD598 | size: 0x58
 *
 * Returns true when the player is locked in a post-swing recovery phase.
 * Either a force-block flag is set, or the recovery timer has not yet
 * counted up to the global threshold.
 */
bool pongPlayer::IsRecovering() const {
    if (!m_pRecoveryState) {
        return false;
    }
    if (m_pRecoveryState->m_bForceBlock) {
        return true;
    }
    return !(m_pRecoveryState->m_recoveryTimer >= g_recoveryTimerThreshold);  // NaN counts as recovering
}

/**
 * pongPlayerState::IsSwingPhaseBlocked @ 0x820CD5F0 | size: 0x70
 *
 * Returns true when the swing phase is above the threshold or NaN, or when
 * bit 0 of the anim state's halfword at +0x5A is set.
 */
bool pongPlayer::IsSwingPhaseBlocked() const {
    if (!m_pAnimState) {
        return false;
    }
    if (!(m_pAnimState->m_swingPhase <= g_swingPhaseThreshold)) {
        return true;
    }
    return (m_pAnimState->m_phaseFlags & 0x1) != 0;
}

/**
 * pongPlayerState::IsCreatureStateReady @ 0x820CD660 | size: 0x54
 *
 * Compound gate: requires the state to be active (m_bActive != 0) AND the
 * creature-state sub-object to return true from its virtual IsReady (slot 7).
 */
bool pongPlayer::IsCreatureStateReady() const {
    if (!m_bActive) {
        return false;
    }
    return m_pCreatureState->IsReady();   // vtable slot 7
}

/**
 * pongPlayerState::IsCreatureState2Active @ 0x820CD6B8 | size: 0x80
 *
 * True when the secondary creature state exists, its virtual slot 6 returns
 * false and its virtual slot 7 returns true.
 */
bool pongPlayer::IsCreatureState2Active() const {
    if (!m_pCreatureState2) {
        return false;
    }
    if (m_pCreatureState2->IsActive()) {  // vtable slot 6
        return false;
    }
    return m_pCreatureState2->IsReady();   // vtable slot 7
}

/**
 * pongPlayer::UpdateAnimationState @ 0x820CD228 | size: 0x18C
 *
 * Runs on the player state. Starts the post-point face animation when the
 * second creature state asks for it, updates the locomotion state, then
 * advances every node of one of the two embedded animation lists: the one at
 * +0x50 while the animation timer lies in [0, 1], else the one at +0x20.
 */
void pongPlayer::UpdateAnimationState() {
    if (m_pCreatureState2 && m_pCreatureState2->m_postPointFlag)
        pcrFaceAnimBlender_StartPostPoint(this);

    pongPlayer_UpdateLocomotionState(this);

    uint8_t* const locomotionList = reinterpret_cast<uint8_t*>(&m_unk020);
    uint8_t* const timedList      = reinterpret_cast<uint8_t*>(&m_unk050);

    // A NaN timer is outside the range.
    const bool timerInRange = m_animTimer >= g_kFloatZero
                           && m_animTimer <= g_kFloatOne;
    if (timerInRange)
        pongBlender_BlendFrame(static_cast<pongPlayerState*>(this), reinterpret_cast<AnimFrame*>(locomotionList));

    const uint8_t* list = timerInRange ? timedList : locomotionList;
    const bool useTransition =
        (FieldAt<uint32_t>(ReadGuestPtr<void>(m_pParent, 0x04), 0x14) & 1) != 0;

    const uint32_t* entries = ReadGuestPtr<uint32_t>(list, 0x08);
    const uint16_t  count   = FieldAt<uint16_t>(list, 0x0C);
    for (uint16_t i = 0; i < count; ++i) {
        AnimDof* dof = static_cast<AnimDof*>(HostPointer(entries[i]));
        if (useTransition)
            AnimSkeleton_ApplyDofRootOnly(dof, g_kFloatZero, m_pParent);
        else
            AnimSkeleton_ApplyDof(dof, g_kFloatZero, m_pParent);
    }
}

/**
 * pongPlayer::GetSwingTargetVector @ 0x820CD7B0 | size: 0x154
 *
 * Runs on the player state. The position the current action aims at:
 *   - swing timer running: the vector at +0x50 of the timing state, negated
 *     when the handedness byte of the character (+0x104 of its data at +0x2C)
 *     differs from the player's court side
 *   - swing phase blocked: the position of the junk swing animation
 *   - recovering: the vector stored at +0x70 of the recovery state
 * Otherwise x, y and z are zero; the original leaves the fourth lane unset.
 */
vec3 pongPlayer::GetSwingTargetVector() const {
    if (IsSwingTimerActive()) {
        const uint32_t playerIndex = m_pSwingBlender->m_playerIndex;
        vec3 target = m_pSwingBlender->m_motion;

        const void* character = plrPlayerMgr_GetCharData(g_pGameData, playerIndex);
        const uint8_t handedness = FieldAt<uint8_t>(ReadGuestPtr<void>(character, 0x2C), 0x104);
        if (handedness != MatchSlots()->m_unk40[playerIndex]) {
            target.x    = g_hitVectorFlip.x - target.x;
            target.y    = g_hitVectorFlip.y - target.y;
            target.z    = g_hitVectorFlip.z - target.z;
            target._pad = g_hitVectorFlip._pad - target._pad;
        }
        return target;
    }

    if (IsSwingPhaseBlocked()) {
        vec3 position;
        pcrAnimState_ComputePosition(&position, m_pAnimState);
        return position;
    }
    if (IsRecovering())
        return m_pRecoveryState->m_recoveryVec;
    return {};
}

/**
 * pongPlayer::CanAcceptSwingInput @ 0x820CC3C8 | size: 0xC8
 *
 * Runs on the player state. Whether a new swing may be started: no swing,
 * recovery or creature state is under way.
 */
bool pongPlayer::CanAcceptSwingInput() const {
    if (IsSwingPhaseBlocked())
        return false;

    if (IsSwingTimerActive())
        return false;

    if (IsRecovering())
        return false;

    if (IsCreatureState2Active())
        return false;

    if (IsCreatureStateReady())
        return false;

    return true;
}

/**
 * pongPlayer::CancelSwing @ 0x820CD908 | size: 0x150
 *
 * Runs on the player state. Ends the swing, the serve and the junk swing,
 * each if it is under way.
 */
void pongPlayer::CancelSwing() {
    const float kZero = g_kZero;

    if (m_pSwingBlender)
    {
        if (m_pSwingBlender->IsRunning()) {
            m_pSwingBlender->Stop();
            nop_8240E6D0("Interrupting Player %d Swing Blender",
                         static_cast<const pongPlayerState*>(this)->PlayerIndex());
        }
    }

    if (IsRecovering())
    {
        pongRecoveryState_Reset(m_pRecoveryState);
        nop_8240E6D0("Interrupting Player %d Serve Blender",
                         static_cast<const pongPlayerState*>(this)->PlayerIndex());
    }

    if (IsSwingPhaseBlocked())
    {
        pongAnimState* anim = m_pAnimState;
        crAnimBlenderState_Init(&anim->m_pAnimSubState);
        anim->m_swingPhase = kZero;
        nop_8240E6D0("Interrupting Player %d Junk Swing Blender",
                         static_cast<const pongPlayerState*>(this)->PlayerIndex());
    }
}

/**
 * pongPlayer::IsSwingApexReached @ 0x820CDA58 | size: 0x27C
 *
 * Runs on the player state. Whether what is under way has come to the point
 * where its clip may be blended out. False while one of the creature states is
 * in use, true when nothing is under way.
 */
bool pongPlayer::IsSwingApexReached() const {
    if (IsCreatureStateReady() || IsCreatureState2Active())
        return false;

    if (IsSwingTimerActive() && m_pSwingSubState) {
        if (!(m_pSwingSubState->m_plan.m_snapshot.m_time > g_kZero))
            return true;

        const float speed = m_pSwingSubState->m_plan.m_clips.m_clips[0]->m_duration;
        float clipEnd = g_kZero;
        if (speed > g_kZero)
            clipEnd = (float)m_pSwingSubState->m_plan.m_blendOutFrame * g_kSwingScaleFactor / speed;
        return m_pSwingBlender->m_phase > clipEnd;
    }

    if (IsSwingPhaseBlocked()) {
        if (!(m_pAnimState->m_swingPhase <= g_kZero))
            return false;

        // Frame entry: +16 = clip record (float at +12 = speed), +56 = int32 frame count.
        void** frameArray = static_cast<void**>(m_pAnimState->m_pFrameArray);
        const uint32_t* frame = static_cast<const uint32_t*>(frameArray[m_pAnimState->m_frameIndex]);
        const float speed = static_cast<const float*>(HostPointer(frame[4]))[3];
        float clipEnd = g_kZero;
        if (speed > g_kZero)
            clipEnd = (float)static_cast<int32_t>(frame[14]) * g_kSwingScaleFactor / speed;
        return m_pAnimState->m_animProgress >= clipEnd;
    }

    if (!IsRecovering())
        return true;
    if (m_pRecoveryState->m_bForceBlock || !m_pRecoveryState->m_pFollowAction)
        return false;
    return m_pRecoveryState->m_recoveryTimer >= pongRecoveryState_GetEndFraction(m_pRecoveryState);
}

/**
 * pongPlayer::IsBeforeSwingPeak @ 0x820CDCD8 | size: 0xE8
 *
 * Runs on the player state. The original repeats the test of the swing timer,
 * which cannot change the result.
 */
bool pongPlayer::IsBeforeSwingPeak() const {
    if (IsSwingTimerActive())
        return m_pSwingBlender->m_anticipationPhase > m_pSwingBlender->m_phase;

    if (IsRecovering())
        return pongPlayer_IsWithinTimingWindow(m_pRecoveryState);

    return false;
}

/**
 * pongPlayer::IsSwingSystemIdle @ 0x820CDDC0 | size: 0xD4
 *
 * Runs on the player state. The same tests as CanAcceptSwingInput, in another
 * order.
 */
bool pongPlayer::IsSwingSystemIdle() const {
    if (IsSwingPhaseBlocked())
        return false;

    if (IsSwingTimerActive())
        return false;

    if (IsCreatureStateReady())
        return false;

    if (IsCreatureState2Active())
        return false;

    if (IsRecovering())
        return false;

    return true;
}

/**
 * pongPlayer::IsInReturnPosition @ 0x820CDE98 | size: 0x168
 *
 * Runs on the player state. During a swing: whether its clip may be blended
 * out, never while the plan has flag 4 or 8 or is ready (0x820D6AA0).
 * Otherwise whether neither a junk swing nor a recovery is under way.
 */
bool pongPlayer::IsInReturnPosition() const {
    if (IsSwingTimerActive()) {
        const uint8_t flags = m_pSwingSubState->m_plan.m_flags;  // loco state +0x138
        if ((flags & 0x8) || (flags & 0x4))
            return false;
        if (pongPlayer_IsLocoStateReady(&m_pSwingSubState->m_plan))
            return false;

        const float speed = m_pSwingSubState->m_plan.m_clips.m_clips[0]->m_duration;
        float clipEnd = g_kZero;
        if (speed > g_kZero)
            clipEnd = (float)m_pSwingSubState->m_plan.m_blendOutFrame * g_kSwingScaleFactor / speed;
        return m_pSwingBlender->m_phase >= clipEnd;
    }

    return !IsSwingPhaseBlocked() && !IsRecovering();
}

/**
 * pongPlayer::CheckOpponentSwingApex @ 0x82195890 | size: 0x80
 *
 * True when the opponent's bound has bit 0 of +0x40 set, the opponent's swing
 * is past its apex, and neither of its two swing commit bytes is set.
 */
bool pongPlayer::CheckOpponentSwingApex() const {
    const pongPlayer* opponent = m_pOpponent;
    return (FieldAt<uint8_t>(opponent->m_pPhysicsBound, 0x40) & 1) != 0
        && opponent->m_pPlayerState->IsSwingApexReached()
        && opponent->m_bSwingCommit1 == 0
        && opponent->m_bSwingCommit2 == 0;
}

/**
 * pongPlayer::IsLocomotionReady @ 0x82192578 | size: 0x54
 *
 * Tests the locomotion state of the opponent's selected swing with
 * pongPlayer_IsLocoStateReady. False when the opponent has none selected.
 */
bool pongPlayer::IsLocomotionReady() const {
    pcrSwingSolver* swing = m_pOpponent->m_pPlayerState->m_pSwingSubState;
    return swing && pongPlayer_IsLocoStateReady(&swing->m_plan);
}

/**
 * pongPlayer_IsInReturnPosition @ 0x820CDE98 (was pongPlayer_DE98_g)
 *
 * Free-function form of pongPlayer::IsInReturnPosition, for callers that hold
 * the player state as a plain pointer.
 */
bool pongPlayer_IsInReturnPosition(void* playerState) {
    return static_cast<const pongPlayer*>(playerState)->IsInReturnPosition();
}

/**
 * pongPlayerState_GetActiveSwing @ 0x820CE000 (was pongPlayer_E000_g) | size: 0x8C
 *
 * The snapshot of the ball in the plan of the running swing, null without a
 * swing or while the time of the snapshot is not above zero.
 */
extern "C" void* pongPlayerState_GetActiveSwing(pongPlayer* self) {
    if (!self->IsSwingTimerActive() || !self->m_pSwingSubState) {
        return nullptr;
    }
    float* progress = &self->m_pSwingSubState->m_plan.m_snapshot.m_time;
    return *progress > g_kZero ? progress : nullptr;
}

/**
 * pongPlayerState_GetSwing @ 0x820CE3F0 (was pongPlayer_E3F0_p45) | size: 0x64
 *
 * Returns swing slot `index` (0..4) of the player state, null when the index
 * is out of range.
 */
extern "C" void* pongPlayerState_GetSwing(pongPlayer* self, uint32_t index) {
    return index <= 4 ? self->m_pSwingSlots[index] : nullptr;
}

/**
 * pongPlayerState_SetSwingTarget @ 0x820CD468 (was game_D468) | size: 0x94
 *
 * Stores the target position in every filled swing slot. While the swing
 * timer is running with a swing selected nothing changes: there the original
 * loads the selected swing's own position and writes it back.
 */
void pongPlayerState_SetSwingTarget(void* playerState, vec3* targetPosition) {
    pongPlayer* state = static_cast<pongPlayer*>(playerState);

    if (state->IsSwingTimerActive() && state->m_pSwingSubState)
        return;

    for (pcrSwingSolver* swing : state->m_pSwingSlots) {
        if (swing)
            swing->m_targetPosition = *targetPosition;
    }
}
