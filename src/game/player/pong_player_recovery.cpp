/**
 * pong_player_recovery.cpp — Recovery clips that follow a serve or a swing
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The recovery state (player state +0x80) plays one clip from one of two
 * lists. Clips are guest data, so the overlays below use 32-bit pointers.
 */

#include "pong_player_internal.hpp"

#include "anim/pcr_anim_events.hpp"
#include "anim/pcr_swing_blender.hpp"
#include "game/camera/replay_data.hpp"
#include "game/creature/pong_creature.hpp"
#include "game/network/pong_net_message_data.hpp"
#include "rage/animation/anim_frame.hpp"
#include "rage/animation/anim_math.hpp"

using namespace pongGuest;

extern const float g_kFloatOneThirtieth;  // @ 0x82079BB8  1/30, seconds per frame
extern const float g_kFloatMinusOne;      // @ 0x825C5938  -1.0
extern int32_t     g_gameLogicType;       // @ 0x825C9A2C  -1 in the image; 1 skips a call in pongRecoveryState_Start


namespace {

// Clip of the recovery state. The four frame numbers are integers; a frame
// divided by 30 and by the clip length gives its fraction of the clip.
struct RecoveryClip {
    uint8_t  _pad00[16];      // +0x00
    int32_t  m_kind;          // +0x10  1 is stored as a flag in the playback entry
    int32_t  m_windowStart;   // +0x14
    int32_t  m_windowEnd;     // +0x18
    int32_t  m_frame1C;       // +0x1C
    int32_t  m_endFrame;      // +0x20
    uint32_t m_pAnimation;    // +0x24  guest pointer, length in seconds at +0x0C
    uint8_t  _pad28[4];       // +0x28
    uint32_t m_ppTransforms;  // +0x2C  guest array of guest pointers, position at +0x60

    float Length() const {
        return FieldAt<float>(GuestPtr<void>(m_pAnimation), 0x0C);
    }
    // 0 for a clip without length.
    float Fraction(int32_t frame) const {
        const float length = Length();
        if (!(length > g_kFloatZero))
            return g_kFloatZero;
        return static_cast<float>(frame) * g_kFloatOneThirtieth / length;
    }
};

const RecoveryClip* CurrentClip(const pongRecoveryState* recovery) {
    return static_cast<const RecoveryClip*>(recovery->m_pFollowAction);
}

float MatchClock() {
    return FieldAt<float>(g_pongMatchTiming, 0x30);
}

void* LastClip(void* clips, uint16_t count) {
    return GuestPtr<void>(static_cast<const uint32_t*>(clips)[count - 1]);
}

vec3 AddVec(const vec3& a, const vec3& b) {
    return { a.x + b.x, a.y + b.y, a.z + b.z, a._pad + b._pad };
}

}  // namespace

// ===========================================================================
// SetupRecoverySlots  @ 0x820C7248 | size: 0x19C
// Called from: pongPlayer_StartServe, ServeStartedMessage_5728
//
// Configures the recovery system with two target "slot" vectors — the
// positions the player should move through during a serve recovery arc.
//
// @param pSlotA  First 16-byte target vector (serve aim or return start)
// @param pSlotB  Second 16-byte target vector (serve aim or return end)
//
// Logic:
//  1. If the swing timer is running and this player's control mode is 2, cancel the swing.
//  2. If the timer is still running, stop.
//  3. Copy both vectors into the recovery state and start the recovery clip
//     (0x820DD060), passing the racket position and two flags read from the
//     swing data.  The flags do not gate the copy or the call.
// ===========================================================================
void pongPlayer::SetupRecoverySlots(const vec3* pSlotA, const vec3* pSlotB)
{
    pongPlayerState* ps = m_pPlayerState;

    if (ps->IsSwingTimerActive()
        && MatchSlots()->m_controlModes[m_swingInputSlot] == 2) {
        ps->CancelSwing();
    }

    if (ps->IsSwingTimerActive())
        return;

    vec3 racketPos = {};
    pongPlayer_GetRacketPosition(&racketPos, m_pPhysicsBound);

    const int32_t* swingWords = reinterpret_cast<const int32_t*>(ps->m_pSwingData);
    const bool startClip    = swingWords[7] == 0 && swingWords[9] == 3;  // +0x1C, +0x24
    const bool useAlternate = swingWords[8] == 1;                        // +0x20

    pongRecoveryState* recovery = ps->m_pRecoveryState;
    recovery->m_vec0 = *pSlotA;   // +0x50
    recovery->m_vec1 = *pSlotB;   // +0x60
    pongRecoveryState_Start(recovery, &racketPos, startClip, useAlternate);
}

/**
 * pongRecoveryState_Reset @ 0x820DCD20 (was game_CD20) | size: 0x98
 *
 * Returns the recovery state to idle: timers at 1 (finished), no clip, zero
 * positions, and the second target set to the zero vector.
 */
void pongRecoveryState_Reset(void* recoveryState) {
    pongRecoveryState* recovery = static_cast<pongRecoveryState*>(recoveryState);

    recovery->m_unkA8         = g_kFloatOne;
    recovery->m_recoveryTimer = g_kFloatOne;
    recovery->m_recoveryVec.x = g_kFloatZero;
    recovery->m_recoveryVec.y = g_kFloatZero;
    recovery->m_recoveryVec.z = g_kFloatZero;
    recovery->m_bForceBlock   = 0;
    recovery->m_startTime     = g_kFloatMinusOne;
    recovery->m_startPosition = {};
    recovery->m_pFollowAction = nullptr;
    recovery->m_transformIndex = -1;
    recovery->m_unkC8 = -1;
    recovery->m_unkCC = 0;
    recovery->m_unkD0 = 0;
    recovery->m_vec1  = *reinterpret_cast<const vec3*>(g_zeroVector);
}

/**
 * pongRecoveryState_Start @ 0x820DD060 (was game_D060) | size: 0x160
 *
 * Starts a recovery clip at `position`. Does nothing while a recovery is in
 * progress or blocked. If startClip is false, or the event callback at +0x60
 * reports a result, it only sets the force-block byte.
 *
 * The clip is the last one of the main list, or of the alternate list when
 * useAlternate is set. Messages 0x1004 and 0x1002 announce the start.
 */
void pongRecoveryState_Start(void* recoveryState, const vec3* position,
                             bool startClip, bool useAlternate) {
    pongRecoveryState* recovery = static_cast<pongRecoveryState*>(recoveryState);

    if (recovery->m_bForceBlock || !(recovery->m_recoveryTimer >= g_kFloatOne))
        return;

    const uint32_t playerSlot = FieldAt<uint32_t>(recovery->m_pCreature, 0xCC);
    if (!startClip || pongRecoveryState_InvokeCallback(recovery)) {
        recovery->m_bForceBlock = 1;
        return;
    }

    recovery->m_startTime = MatchClock();
    recovery->m_pFollowAction = useAlternate
        ? LastClip(recovery->m_pAlternateClips, recovery->m_alternateClipCount)
        : LastClip(recovery->m_pClips, recovery->m_clipCount);
    recovery->m_startPosition = *position;
    pongRecoveryState_RecordForReplay(recovery);

    recovery->m_unkA8         = g_kFloatZero;
    recovery->m_recoveryTimer = g_kFloatZero;
    PostGameMessage(0x1004, SlotMask(playerSlot) | 0x40, 0, nullptr);

    if (g_gameLogicType != 1)
        GuestPtr<gdReplayMgr>(g_pReplayMgr)->StartRecording();

    PostGameMessage(0x1002, SlotMask(static_cast<uint32_t>(recovery->m_playerIndex)) | 0x40,
                    0, nullptr);
}

/**
 * pongRecoveryState_GetEndFraction @ 0x820DD238 (was pongPlayer_D238_g) | size: 0x60
 *
 * End of the current recovery clip as a fraction of its length: 1 when there
 * is no clip, 0 when the clip has no length.
 */
float pongRecoveryState_GetEndFraction(void* recoveryState) {
    const RecoveryClip* clip = CurrentClip(static_cast<pongRecoveryState*>(recoveryState));
    return clip ? clip->Fraction(clip->m_endFrame) : g_kFloatOne;
}

/**
 * pongPlayer_IsWithinTimingWindow @ 0x820DD298 | size: 0xEC
 *
 * True while the recovery timer lies in the clip's window [+0x14, +0x18).
 * False without a clip, or when the recovery is over and not force-blocked.
 */
bool pongPlayer_IsWithinTimingWindow(void* recoveryState) {
    const pongRecoveryState* recovery = static_cast<const pongRecoveryState*>(recoveryState);
    const RecoveryClip* clip = CurrentClip(recovery);
    if (!clip)
        return false;
    if (!recovery->m_bForceBlock && recovery->m_recoveryTimer >= g_kFloatOne)
        return false;

    const float progress = recovery->m_recoveryTimer;
    return clip->Fraction(clip->m_windowEnd) > progress
        && clip->Fraction(clip->m_windowStart) <= progress;
}

/**
 * pongRecoveryState_InvokeCallback @ 0x820DD388 | size: 0x60 (was game_D388)
 *
 * Runs the event callback stored at +0x60 and tells whether it reported a
 * non-zero result. False when no callback is set (kind at +0x6C is 0).
 */
bool pongRecoveryState_InvokeCallback(const void* recoveryState) {
    if (FieldAt<int32_t>(recoveryState, 0x6C) == 0)
        return false;

    int32_t result;
    FieldAt<netCallback>(recoveryState, 0x60).Invoke(&result);
    return result != 0;
}

/**
 * pongRecoveryState_Update @ 0x820DCDB8 | size: 0x2A8 (was LocomotionStateAnim_CDB8_g)
 *
 * Starts a serve that was held back, once its callback allows it. Then moves
 * the clip on by one step: samples its pose, finds the movement of the step
 * and lets the observer send the events of the clip.
 */
void pongRecoveryState_Update(pongRecoveryState* recovery, bool startClip, bool useAlternate) {
    const int32_t slot = static_cast<const pongCreature*>(recovery->m_pCreature)->m_playerIndex;
    if (recovery->m_bForceBlock && startClip && !pongRecoveryState_InvokeCallback(recovery)) {
        recovery->m_bForceBlock = 0;
        pongRecoveryState_Start(recovery, &FieldAt<vec3>(MatchSlots()->GetPlayerMatrix(slot), 0x30), startClip, useAlternate);
    }
    if (recovery->m_bForceBlock)
        return;

    recovery->m_unkA8 = recovery->m_recoveryTimer;
    if (recovery->m_unkC8 >= 0) {
        // The original takes the clip from address 0x24 here, a null pointer it
        // must have found at compile time. m_unkC8 is not known to be ever set.
        const uint32_t animation = *GuestPtr<const volatile uint32_t>(0x24);
        const float length = FieldAt<float>(GuestPtr<void>(animation), 0x0C);
        recovery->m_recoveryTimer = length > g_kFloatZero
            ? static_cast<float>(static_cast<int32_t>(recovery->m_unkD0)) * g_kFloatOneThirtieth / length
            : g_kFloatZero;
    } else {
        const RecoveryClip* const clip = CurrentClip(recovery);
        if (recovery->m_startTime != MatchClock()) {
            const float frames = (clip->Length() * 30.0f + 1.0f) - 1.0f;
            const float step = g_cm_frameTime / (1.0f - frames >= 0.0f ? 1.0f : frames);
            recovery->m_recoveryTimer = ClampToRange(step * 30.0f + recovery->m_recoveryTimer, 0.0f, 1.0f);
        }
        const float start = clip->Fraction(clip->m_windowStart);
        if (recovery->m_unkA8 < start && recovery->m_recoveryTimer >= start)
            FieldAt<netCallback>(recovery, 0x50).Invoke(nullptr);
    }

    const uint32_t* const stacks = GuestPtr<uint32_t>(CurrentClip(recovery)->m_ppTransforms);
    const ClipStack* const clips = GuestPtr<ClipStack>(stacks[recovery->m_transformIndex]);
    AnimFrame* const frame = &FieldAt<AnimFrame>(recovery, 0x80);
    clips->Sample(recovery->m_unkA8, recovery->m_recoveryTimer, frame, &FieldAt<AnimFrame>(recovery, 0x94));

    recovery->m_recoveryVec = {};
    alignas(16) QuatPose motion;
    AnimFrame_GetPose(frame, kAnimDofMoverTranslation, kAnimDofMoverRotation, 0, &motion);
    recovery->m_recoveryVec = reinterpret_cast<const vec3&>(motion.m_translation);
    if (!MatchSlots()->m_unk40[slot]) {
        const vec3 movement = recovery->m_recoveryVec;
        recovery->m_recoveryVec = { g_hitVectorFlip.x - movement.x, g_hitVectorFlip.y - movement.y,
                                    g_hitVectorFlip.z - movement.z, g_hitVectorFlip._pad - movement._pad };
    }

    static_cast<const pongCreature*>(recovery->m_pCreature)->m_animObserver->OnClipPlayed(
        clips->GetHeaviestClip()->m_name, recovery->m_unkA8, recovery->m_recoveryTimer);
}

/**
 * pongRecoveryState_RecordForReplay @ 0x820DD3E8 (was game_D3E8) | size: 0x180
 *
 * Fills the player's entry of the recovery playback table from the current
 * clip: when it ends, when its frame +0x1C is due, and where the player
 * stands at the start and at that frame.
 */
void pongRecoveryState_RecordForReplay(const void* recoveryState) {
    const pongRecoveryState* recovery = static_cast<const pongRecoveryState*>(recoveryState);
    const RecoveryClip* clip = CurrentClip(recovery);
    const int32_t player = recovery->m_playerIndex;
    pcrPlayback* entry = PlaybackOf(player);

    entry->m_isKindOne   = clip->m_kind == 1;
    entry->m_endTime     = clip->Length() + MatchClock();
    entry->m_isServe     = 1;
    entry->m_contactTime = recovery->m_startTime
                         + static_cast<float>(clip->m_frame1C) * g_kFloatOneThirtieth;

    const uint32_t* transforms = GuestPtr<uint32_t>(clip->m_ppTransforms);
    void* transform = GuestPtr<void>(transforms[recovery->m_transformIndex]);
    const vec3 position = FieldAt<vec3>(MatchSlots()->GetPlayerMatrix(player), 0x30);
    entry->m_endPosition = AddVec(FieldAt<vec3>(transform, 0x60), position);

    alignas(16) vec3 result;
    const vec3* const offset = ClipStack_GetMotion(&result, static_cast<const ClipStack*>(transform), g_kFloatZero,
                                                   clip->Fraction(clip->m_frame1C));
    entry->m_contactPosition = AddVec(*offset, position);
}

/**
 * pongPlayer::IsActionComplete @ 0x820C7890 | size: 0x100
 *
 * True for state codes 2 and 3. Otherwise true while the player recovers and
 * the recovery timer has not reached the clip's window start (+0x14).
 */
bool pongPlayer::IsActionComplete() const {
    if (m_swingInputResult == 3 || m_swingInputResult == 2)
        return true;
    if (!m_pPlayerState->IsRecovering())
        return false;

    const pongRecoveryState* recovery = m_pPlayerState->m_pRecoveryState;
    const RecoveryClip* clip = CurrentClip(recovery);
    return clip && recovery->m_recoveryTimer < clip->Fraction(clip->m_windowStart);
}
