/**
 * pong_player_state.cpp — Player state queries and the per-frame animation update
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The queries at 0x820CDxxx run on the player state (pongPlayer +0xBC) and
 * decide whether a swing, a recovery or a movement may start.
 */

#include "pong_player_internal.hpp"
#include <cstring>  // memset

using namespace pongGuest;

extern void crAnimBlenderState_Init(void* animSubState);                       // @ 0x8224C810
extern void pcrAnimState_ComputePosition(vec3* out, pongAnimState* animState);   // @ 0x820DC938
extern void pcrFaceAnimBlender_StartPostPoint(void* playerState);              // @ 0x820CC490
extern void game_C5A8(void* playerState, void* animList);                      // @ 0x820CC5A8
struct AnimDof;
extern void AnimSkeleton_ApplyDof(AnimDof* dof, float unused, void* skeleton);          // @ 0x8224C128
extern void AnimSkeleton_ApplyDofRootOnly(AnimDof* dof, float unused, void* skeleton);  // @ 0x8224C288

// ===========================================================================
// State query methods
// ===========================================================================

/**
 * pongPlayerState::IsSwingTimerActive()  @ 0x820CD550 | size: 0x48
 *
 * Returns true while the swing timing sub-state's elapsed time has not yet
 * reached its target duration (i.e. the countdown is still running).
 */
bool pongPlayer::IsSwingTimerActive() const {
    if (!m_pTimingState) {
        return false;
    }
    return m_pTimingState->IsRunning();
}

/**
 * pongPlayerState::IsRecovering()  @ 0x820CD598 | size: 0x58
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
 * pongPlayerState::IsSwingPhaseBlocked()  @ 0x820CD5F0 | size: 0x70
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
 * pongPlayerState::IsCreatureStateReady()  @ 0x820CD660 | size: 0x54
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
 * pongPlayerState::IsCreatureState2Active()  @ 0x820CD6B8 | size: 0x80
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
        game_C5A8(this, locomotionList);

    const uint8_t* list = timerInRange ? timedList : locomotionList;
    const bool useTransition =
        (FieldAt<uint32_t>(ReadGuestPtr<void>(m_pParent, 0x04), 0x14) & 1) != 0;

    const uint32_t* entries = ReadGuestPtr<uint32_t>(list, 0x08);
    const uint16_t  count   = FieldAt<uint16_t>(list, 0x0C);
    for (uint16_t i = 0; i < count; ++i) {
        AnimDof* dof = reinterpret_cast<AnimDof*>(static_cast<uintptr_t>(entries[i]));
        if (useTransition)
            AnimSkeleton_ApplyDofRootOnly(dof, g_kFloatZero, m_pParent);
        else
            AnimSkeleton_ApplyDof(dof, g_kFloatZero, m_pParent);
    }
}

// ===========================================================================
// D7B0: GetSwingTargetVector  @ 0x820CD7B0 | size: 0x154
// ===========================================================================
/**
 * pongPlayerState::GetSwingTargetVector(vec3* out, pongPlayerState* state)
 *   @ 0x820CD7B0
 *
 * Fills *out with the 3D position that the current swing is aimed at.
 * There are three priority-ordered paths:
 *
 *  PATH A — Swing timer running (m_pTimingState->IsRunning()):
 *    Looks up the geometry record for the timing state's m_playerIndex via plrPlayerMgr_GetCharData,
 *    reads a pre-baked vector from the timing state (+80, 16-byte aligned),
 *    optionally flips its sign if a "mirror" flag doesn't match the geometry
 *    record's handedness, then stores the result.
 *
 *  PATH B — Swing phase open (IsSwingPhaseBlocked returns true):
 *    Computes the position analytically via pcrAnimState_ComputePosition(out, m_pAnimState).
 *
 *  PATH C — In recovery (IsRecovering returns true):
 *    Copies the 16-byte vector stored at m_pRecoveryState+0x70 (112) directly.
 *
 *  Fallback: all paths fail → *out is left as the zero-initialised value.
 *
 * TODO(researched): tried resolve_address on 0x820CD868 (returns
 *       pongPlayer_D7B0_g+0xB8 — inside the same function) and struct_fields.txt
 *       searches for the geom record layout; no concrete struct doc found for
 *       the handedness byte at geomRecord[44]+260. Inconclusive because the
 *       geometry record type has no RTTI entry. Leaving semantics intact.
 */
void pongPlayer::GetSwingTargetVector(vec3* out, pongPlayer* state) const {
    // Zero-initialise output (matches the stfs f0 × 3 prologue in the scaffold).
    memset(out, 0, sizeof(vec3));

    pongTimingState* timing = state->m_pTimingState;

    // PATH A: timer has not reached its target.
    if (timing && timing->IsRunning()) {
        // Retrieve geometry base via singleton lookup.
        uint32_t playerIndex = timing->m_playerIndex;  // +0x88
        void*    geomRecord = plrPlayerMgr_GetCharData(g_pGameData, playerIndex);

        // Read the 16-byte target vector from the timing state (+0x50).
        vec3 target = timing->m_swingTargetVec;

        // Mirror check: if handedness flags don't match, flip the vector sign.
        // geomRecord+44 → pointer; byte at ptr+260 is the handedness flag.
        // NOTE: the `vsubfp128` at 0x820CD868 implements g_hitVectorFlip - target
        //       per lane; g_hitVectorFlip is effectively a sign/scale vector.
        void** geomWords = static_cast<void**>(geomRecord);
        uint8_t* geomSubPtr = static_cast<uint8_t*>(geomWords[11]);  // +44 / 4
        uint8_t geomFlag = geomSubPtr[260];
        uint8_t animFlag = static_cast<uint8_t*>(g_pGameData)[playerIndex + 64];
        if (geomFlag != animFlag) {
            target.x = g_hitVectorFlip.x - target.x;
            target.y = g_hitVectorFlip.y - target.y;
            target.z = g_hitVectorFlip.z - target.z;
        }

        *out = target;
        return;
    }

    // PATH B: swing phase window is open (IsSwingPhaseBlocked returns true here).
    if (state->IsSwingPhaseBlocked()) {
        pcrAnimState_ComputePosition(out, state->m_pAnimState);
        return;
    }

    // PATH C: player is in recovery — use the stored recovery vector.
    if (state->IsRecovering()) {
        *out = state->m_pRecoveryState->m_recoveryVec;  // +0x70 (112)
    }
    // else: output stays zeroed.
}


// ===========================================================================
// C3C8: CanAcceptSwingInput  @ 0x820CC3C8 | size: 0xC8
// ===========================================================================
/**
 * pongPlayer::CanAcceptSwingInput()  @ 0x820CC3C8
 *
 * Returns true when the player's swing subsystem is in a fully neutral state
 * and is ready to register a new swing command.
 *
 * All five conditions must hold simultaneously:
 *   1. Swing phase is NOT blocked (IsSwingPhaseBlocked == false)
 *   2. Swing timer is NOT running: no timing state, OR
 *      currentTime >= targetTime (NaN counts as still running)
 *   3. NOT in recovery (IsRecovering == false)
 *   4. Secondary creature state is NOT active (IsCreatureState2Active == false)
 *   5. Primary creature state is NOT in "ready" state (IsCreatureStateReady == false)
 *
 * Condition 5 is counterintuitive: "ready" here means the creature state
 * machine is in a post-action "ready-for-next" state, which means it is still
 * completing the previous action's resolution. Returning false for "ready"
 * prevents double-queuing.
 *
 * Called from pongPlayer_ProcessSwingInput (the swing-input polling loop) on the inner
 * pongPlayerState object (this = pongPlayer+0xBC).
 */
bool pongPlayer::CanAcceptSwingInput() const
{
    // Gate 1: swing phase must not be blocked (anim hasn't passed the window).
    if (IsSwingPhaseBlocked())
        return false;

    // Gate 2: timing state — timer must be expired (currentTime >= targetTime).
    // An absent timing state is treated as expired (timer never started).
    if (m_pTimingState) {
        // NaN counts as still running: the original's bns only keeps the
        // "expired" result for an ordered comparison.
        bool timerExpired = m_pTimingState->m_currentTime >= m_pTimingState->m_targetTime;
        if (!timerExpired)
            return false;
    }

    // Gate 3: recovery window must have elapsed.
    if (IsRecovering())
        return false;

    // Gate 4: secondary creature state must not be in mid-action.
    if (IsCreatureState2Active())
        return false;

    // Gate 5: primary creature state must NOT be in the "ready" sentinel state.
    // "Ready" = state machine just completed something and is waiting; return
    // false to prevent immediate re-entry into the swing path.
    if (IsCreatureStateReady())
        return false;

    return true;
}


// ===========================================================================
// D908: CancelSwing  @ 0x820CD908 | size: 0x150
// ===========================================================================
/**
 * pongPlayer::CancelSwing()  @ 0x820CD908
 *
 * Aborts the currently-pending swing and resets all associated state.
 * Safe to call even when no swing is active (guards protect all paths).
 *
 * Three independent cleanup paths (each only runs if the relevant subsystem
 * is currently active):
 *
 *  PATH A — Timing state active (timer running):
 *    Zero-fills the timing state's position/velocity data (12 floats across
 *    three vector slots), restores currentTime fields to g_kZero, clears the
 *    global "swing in flight" flag, and clears the m_bComplete byte.
 *    Debug-logs the creature pointer.
 *
 *  PATH B — In recovery (IsRecovering):
 *    Calls game_CD20 on the recovery state to flush queued recovery callbacks,
 *    then debug-logs the creature pointer.
 *
 *  PATH C — Swing phase blocked (IsSwingPhaseBlocked):
 *    Loads the anim state, calls crAnimBlenderState_Init at anim+16 (resets the anim
 *    "phase blocked" sub-system), zeroes the swing-phase float (m_swingPhase
 *    at +412), then debug-logs the creature pointer.
 *
 * All three paths are independent — multiple can fire in one call if several
 * subsystems are simultaneously active.
 */
void pongPlayer::CancelSwing()
{
    const float kZero = g_kZero;

    // ── PATH A: abort active swing timer ────────────────────────────────
    if (m_pTimingState)
    {
        if (m_pTimingState->IsRunning()) {
            m_pTimingState->m_targetX      = kZero;
            m_pTimingState->m_targetY      = kZero;
            m_pTimingState->m_targetZ      = kZero;
            m_pTimingState->m_currentTime2 = kZero;
            m_pTimingState->m_peakTime     = kZero;
            m_pTimingState->m_unk18        = g_recoveryTimerThreshold;  // 1.0
            m_pTimingState->m_currentTime  = g_recoveryTimerThreshold;  // 1.0
            g_swingInFlightFlag            = 0;
            m_pTimingState->m_vel0         = kZero;
            m_pTimingState->m_vel1         = kZero;
            m_pTimingState->m_vel2         = kZero;
            m_pTimingState->m_swingTargetVec.x = kZero;
            m_pTimingState->m_swingTargetVec.y = kZero;
            g_swingCountFlag               = 0;
            m_pTimingState->m_swingTargetVec.z = kZero;
            m_pTimingState->m_bComplete    = 0;
            rage_debugLog("pongPlayer::CancelSwing() timing reset", (uintptr_t)m_pCreature);
        }
    }

    // ── PATH B: flush recovery callbacks ────────────────────────────────
    if (IsRecovering())
    {
        game_CD20(m_pRecoveryState);     // flush recovery state @ 0x820DCD20
        rage_debugLog("pongPlayer::CancelSwing() recovery flush", (uintptr_t)m_pCreature);
    }

    // ── PATH C: reset anim phase-blocked state ───────────────────────────
    if (IsSwingPhaseBlocked())
    {
        pongAnimState* anim = m_pAnimState;
        // pongAnimState::m_pAnimSubState lives at +16 — pass its address.
        crAnimBlenderState_Init(&anim->m_pAnimSubState);   // reset phase-blocked sub-system @ 0x8224C810
        anim->m_swingPhase = kZero;        // clear swing phase progress (+412)
        rage_debugLog("pongPlayer::CancelSwing() anim reset", (uintptr_t)m_pCreature);
    }
}


// ===========================================================================
// DA58: IsSwingApexReached  @ 0x820CDA58 | size: 0x27C
// ===========================================================================
/**
 * pongPlayer::IsSwingApexReached()  @ 0x820CDA58
 *
 * Tests whichever swing subsystem is live against the end time of its clip
 * (frame count / 30 / clip speed).  Checked in this order:
 *
 *  1. Creature state ready, or secondary creature state active → false.
 *  2. Swing timer running and a swing sub-state exists → true when its
 *     progress is not above zero, otherwise currentTime > clip end.
 *  3. Swing phase blocked → false when the phase is above zero (or NaN),
 *     otherwise the anim position >= clip end.
 *  4. Recovering → false when force-blocked or without a follow-up action,
 *     otherwise the recovery timer >= the action's end time.
 *  5. Nothing live → true.
 */
bool pongPlayer::IsSwingApexReached() const
{
    if (IsCreatureStateReady() || IsCreatureState2Active())
        return false;

    if (IsSwingTimerActive() && m_pSwingSubState) {
        if (!(m_pSwingSubState->m_swingProgress > g_kZero))
            return true;

        const float speed = static_cast<const float*>(m_pSwingSubState->m_pVelRecord)[3];  // +12
        float clipEnd = g_kZero;
        if (speed > g_kZero)
            clipEnd = (float)m_pSwingSubState->m_swingSubFrame * g_kSwingScaleFactor / speed;
        return m_pTimingState->m_currentTime > clipEnd;
    }

    if (IsSwingPhaseBlocked()) {
        if (!(m_pAnimState->m_swingPhase <= g_kZero))
            return false;

        // Frame entry: +16 = clip record (float at +12 = speed), +56 = int32 frame count.
        void** frameArray = static_cast<void**>(m_pAnimState->m_pFrameArray);
        const uint32_t* frame = static_cast<const uint32_t*>(frameArray[m_pAnimState->m_frameIndex]);
        const float speed = reinterpret_cast<const float*>(static_cast<uintptr_t>(frame[4]))[3];
        float clipEnd = g_kZero;
        if (speed > g_kZero)
            clipEnd = (float)static_cast<int32_t>(frame[14]) * g_kSwingScaleFactor / speed;
        return m_pAnimState->m_animProgress >= clipEnd;
    }

    if (!IsRecovering())
        return true;
    if (m_pRecoveryState->m_bForceBlock || !m_pRecoveryState->m_pFollowAction)
        return false;
    return m_pRecoveryState->m_recoveryTimer >= pongPlayer_D238_g(m_pRecoveryState);
}


// ===========================================================================
// DCD8: IsBeforeSwingPeak  @ 0x820CDCD8 | size: 0xE8
// ===========================================================================
/**
 * pongPlayer::IsBeforeSwingPeak()  @ 0x820CDCD8
 *
 * While the swing timer is running, returns peakTime > currentTime.
 * Otherwise, while recovering, returns whether the recovery clip is inside
 * its timing window (0x820DD298).  Otherwise false.
 *
 * The original repeats the timer test after the first one passes; the second
 * test cannot change the result.
 */
bool pongPlayer::IsBeforeSwingPeak() const
{
    if (IsSwingTimerActive())
        return m_pTimingState->m_peakTime > m_pTimingState->m_currentTime;

    if (IsRecovering())
        return pongPlayer_IsWithinTimingWindow(m_pRecoveryState);

    return false;
}


// ===========================================================================
// DDC0: IsSwingSystemIdle  @ 0x820CDDC0 | size: 0xD4
// ===========================================================================
/**
 * pongPlayer::IsSwingSystemIdle()  @ 0x820CDDC0
 *
 * Returns true when the entire swing subsystem is completely at rest and
 * no residual state is blocking the next action.
 *
 * This is a stricter version of CanAcceptSwingInput(): it requires ALL
 * subsystems to be inactive simultaneously, with NO exceptions.
 *
 * Returns false (not idle) if ANY of:
 *   - IsSwingPhaseBlocked()         — anim phase window still open
 *   - Swing timer running           — m_pTimingState->IsRunning()
 *   - IsCreatureStateReady()        — creature in post-action "ready" state
 *   - IsCreatureState2Active()      — secondary creature state is active
 *   - IsRecovering()                — recovery timer still counting
 *
 * Returns true only when ALL return false.
 *
 * Used as a pre-condition for serve/reset operations where the player
 * must be fully neutral before any new sequence begins.
 */
bool pongPlayer::IsSwingSystemIdle() const
{
    // Any blocked phase → not idle.
    if (IsSwingPhaseBlocked())
        return false;

    // Timer still running → not idle.
    if (IsSwingTimerActive())
        return false;

    // Creature state in post-action resolution → not idle.
    if (IsCreatureStateReady())
        return false;

    // Secondary creature state still active → not idle.
    if (IsCreatureState2Active())
        return false;

    // Still in recovery window → not idle.
    if (IsRecovering())
        return false;

    return true;
}


// ===========================================================================
// DE98: IsInReturnPosition  @ 0x820CDE98 | size: 0x168
// ===========================================================================
/**
 * pongPlayer::IsInReturnPosition()  @ 0x820CDE98
 *
 * Called from pcrPostPointBlender_vfn_5.
 *
 *  Swing timer running: false while the embedded locomotion state has flag
 *  0x8 or 0x4 set or reports ready (0x820D6AA0); otherwise whether
 *  currentTime has reached the clip end (frame count / 30 / clip speed).
 *
 *  Swing timer not running: true only when the swing phase is not blocked
 *  and the player is not recovering.
 */
bool pongPlayer::IsInReturnPosition() const
{
    if (IsSwingTimerActive()) {
        const uint8_t flags = m_pSwingSubState->m_locoFlags;  // loco state +0x138
        if ((flags & 0x8) || (flags & 0x4))
            return false;
        if (pongPlayer_IsLocoStateReady(m_pSwingSubState->m_locoState))
            return false;

        const float speed = static_cast<const float*>(m_pSwingSubState->m_pVelRecord)[3];  // +12
        float clipEnd = g_kZero;
        if (speed > g_kZero)
            clipEnd = (float)m_pSwingSubState->m_swingSubFrame * g_kSwingScaleFactor / speed;
        return m_pTimingState->m_currentTime >= clipEnd;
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
    pongTimingSubState* swing = m_pOpponent->m_pPlayerState->m_pSwingSubState;
    return swing && pongPlayer_IsLocoStateReady(swing->m_locoState);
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

// ---------------------------------------------------------------------------
// pongPlayer_E000_g  @ 0x820CE000 | size: 0x8C (140 bytes)
//
// Returns the address of the swing sub-state's progress record (+0xA0) while
// the swing timer is running and that progress is above zero, else null.
// Callers read further fields through the returned pointer.
// ---------------------------------------------------------------------------
extern "C" void* pongPlayer_E000_g(pongPlayer* self) {
    if (!self->IsSwingTimerActive() || !self->m_pSwingSubState) {
        return nullptr;
    }
    float* progress = &self->m_pSwingSubState->m_swingProgress;
    return *progress > g_kZero ? progress : nullptr;
}

/**
 * pongPlayer_E3F0_p45 @ 0x820CE3F0 | size: 0x64
 *
 * Returns swing slot `index` (0..4) of the player state, null when the index
 * is out of range.
 */
extern "C" void* pongPlayer_E3F0_p45(pongPlayer* self, uint32_t index) {
    return index <= 4 ? self->m_pSwingSlots[index] : nullptr;
}

/**
 * game_D468 @ 0x820CD468 | size: 0x94
 *
 * Stores the target position in every filled swing slot. While the swing
 * timer is running with a swing selected nothing changes: there the original
 * loads the selected swing's own position and writes it back.
 */
void game_D468(void* playerState, vec3* targetPosition) {
    pongPlayer* state = static_cast<pongPlayer*>(playerState);

    if (state->IsSwingTimerActive() && state->m_pSwingSubState)
        return;

    for (pongTimingSubState* swing : state->m_pSwingSlots) {
        if (swing)
            swing->m_targetPosition = *targetPosition;
    }
}
