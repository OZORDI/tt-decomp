/**
 * pong_player_recovery.cpp — The serve of a creature, played by pcrServeBlender
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The serve blender (pongBlender +0x80) plays one serve from one of two
 * lists. The serves are guest data, so the overlays below use 32-bit pointers.
 */

#include "pong_player_internal.hpp"

#include "anim/pcr_anim_events.hpp"
#include "anim/pcr_swing_blender.hpp"
#include "game/camera/replay_data.hpp"
#include "game/creature/pong_creature.hpp"
#include "game/match/gm_logic.hpp"
#include "game/match/pong_message_ids.hpp"
#include "game/network/pong_net_message_data.hpp"
#include "rage/animation/anim_frame.hpp"
#include "rage/animation/anim_math.hpp"

using namespace pongGuest;

extern const float g_kFloatOneThirtieth;  // @ 0x82079BB8  1/30, seconds per frame
extern const float g_kFloatMinusOne;      // @ 0x825C5938  -1.0


namespace {

// One serve, read from XML. The four frame numbers are integers; a frame
// divided by 30 and by the clip length gives its fraction of the clip.
struct pcrServeDataLayout {
    uint8_t  _pad00[16];      // +0x00
    int32_t  m_serveType;     // +0x10  1 is stored as a flag in the playback entry
    int32_t  m_releaseFrame;  // +0x14
    int32_t  m_anticipationFrame;  // +0x18
    int32_t  m_contactFrame;  // +0x1C
    int32_t  m_blendOutFrame;  // +0x20
    uint32_t m_pLowClip;      // +0x24  guest pointer, length in seconds at +0x0C
    uint8_t  _pad28[4];       // +0x28
    uint32_t m_pBlends;       // +0x2C  guest array of guest pointers, position at +0x60

    float Length() const {
        return FieldAt<float>(GuestPtr<void>(m_pLowClip), 0x0C);
    }
    // 0 for a clip without length.
    float Fraction(int32_t frame) const {
        const float length = Length();
        if (!(length > g_kFloatZero))
            return g_kFloatZero;
        return static_cast<float>(frame) * g_kFloatOneThirtieth / length;
    }
};

const pcrServeDataLayout* CurrentClip(const pcrServeBlenderLayout* recovery) {
    return static_cast<const pcrServeDataLayout*>(recovery->m_pServe);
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

/**
 * pcrServeBlender_Reset @ 0x820DCD20 (was game_CD20) | size: 0x98
 *
 * No serve: phases at 1 (over), no clip, zero positions and no callback that
 * locks.
 */
void pcrServeBlender_Reset(void* recoveryState) {
    pcrServeBlenderLayout* recovery = static_cast<pcrServeBlenderLayout*>(recoveryState);

    recovery->m_previousPhase = g_kFloatOne;
    recovery->m_phase = g_kFloatOne;
    recovery->m_motion.x = g_kFloatZero;
    recovery->m_motion.y = g_kFloatZero;
    recovery->m_motion.z = g_kFloatZero;
    recovery->m_isWaiting     = 0;
    recovery->m_startTime     = g_kFloatMinusOne;
    recovery->m_startPosition = {};
    recovery->m_pServe = nullptr;
    recovery->m_blend = -1;
    recovery->m_fixedClip = -1;
    recovery->m_unkCC = 0;
    recovery->m_fixedFrame = 0;
    recovery->m_isLockedCallback = *reinterpret_cast<const vec3*>(g_zeroVector);
}

/**
 * pcrServeBlender_Start @ 0x820DD060 (was game_D060) | size: 0x160
 *
 * Starts a serve at `position`. Does nothing while a serve runs or waits. If
 * startClip is false, or the callback at +0x60 says that the serve is locked,
 * the serve only starts to wait.
 *
 * The serve is the last one of the main list, or of the alternate list when
 * useAlternate is set. Messages 0x1004 and 0x1002 announce the start.
 */
void pcrServeBlender_Start(void* recoveryState, const vec3* position,
                           bool startClip, bool useAlternate) {
    pcrServeBlenderLayout* recovery = static_cast<pcrServeBlenderLayout*>(recoveryState);

    if (recovery->m_isWaiting || !(recovery->m_phase >= g_kFloatOne))
        return;

    const uint32_t playerSlot = FieldAt<uint32_t>(recovery->m_pCreature, 0xCC);
    if (!startClip || pongRecoveryState_InvokeCallback(recovery)) {
        recovery->m_isWaiting = 1;
        return;
    }

    recovery->m_startTime = MatchClock();
    recovery->m_pServe = useAlternate
        ? LastClip(recovery->m_pAlternateServes, recovery->m_alternateServeCount)
        : LastClip(recovery->m_pServes, recovery->m_serveCount);
    recovery->m_startPosition = *position;
    pcrServeBlender_FillPlayback(recovery);

    recovery->m_previousPhase = g_kFloatZero;
    recovery->m_phase = g_kFloatZero;
    PostGameMessage(msgPlyr::kServeAnimStart, SlotMask(playerSlot) | 0x40, 0, nullptr);

    if (g_gameLogicType != GAME_LOGIC_TRAINING)
        g_pReplayMgr->StartRecording();

    PostGameMessage(msgPlyr::kServeReady, SlotMask(static_cast<uint32_t>(recovery->m_playerIndex)) | 0x40,
                    0, nullptr);
}

/**
 * pcrServeBlender_GetBlendOutPhase @ 0x820DD238 (was pongPlayer_D238_g) | size: 0x60
 *
 * BlendOutFrame of the running serve as a fraction of its clip: 1 when there is
 * no serve, 0 when the clip has no length.
 */
float pcrServeBlender_GetBlendOutPhase(void* recoveryState) {
    const pcrServeDataLayout* clip = CurrentClip(static_cast<pcrServeBlenderLayout*>(recoveryState));
    return clip ? clip->Fraction(clip->m_blendOutFrame) : g_kFloatOne;
}

/**
 * pcrServeBlender_IsAnticipating @ 0x820DD298 | size: 0xEC (was pongPlayer_IsWithinTimingWindow)
 *
 * True from the ReleaseFrame of the running serve up to its AnticipationFrame.
 * False without a serve, or when it is over and none waits.
 */
bool pcrServeBlender_IsAnticipating(void* recoveryState) {
    const pcrServeBlenderLayout* recovery = static_cast<const pcrServeBlenderLayout*>(recoveryState);
    const pcrServeDataLayout* clip = CurrentClip(recovery);
    if (!clip)
        return false;
    if (!recovery->m_isWaiting && recovery->m_phase >= g_kFloatOne)
        return false;

    const float progress = recovery->m_phase;
    return clip->Fraction(clip->m_anticipationFrame) > progress
        && clip->Fraction(clip->m_releaseFrame) <= progress;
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
 * pcrServeBlender_Update @ 0x820DCDB8 | size: 0x2A8 (was LocomotionStateAnim_CDB8_g)
 *
 * Starts a serve that was held back, once its callback allows it. Then moves
 * the clip on by one step: samples its pose, finds the movement of the step
 * and lets the observer send the events of the clip.
 */
void pcrServeBlender_Update(pcrServeBlenderLayout* recovery, bool startClip, bool useAlternate) {
    const int32_t slot = static_cast<const pongCreature*>(recovery->m_pCreature)->m_playerIndex;
    if (recovery->m_isWaiting && startClip && !pongRecoveryState_InvokeCallback(recovery)) {
        recovery->m_isWaiting = 0;
        pcrServeBlender_Start(recovery, &FieldAt<vec3>(MatchSlots()->GetPlayerMatrix(slot), 0x30), startClip, useAlternate);
    }
    if (recovery->m_isWaiting)
        return;

    recovery->m_previousPhase = recovery->m_phase;
    if (recovery->m_fixedClip >= 0) {
        // The original takes the clip from address 0x24 here, a null pointer it
        // must have found at compile time. m_unkC8 is not known to be ever set.
        const uint32_t animation = *GuestPtr<const volatile uint32_t>(0x24);
        const float length = FieldAt<float>(GuestPtr<void>(animation), 0x0C);
        recovery->m_phase = length > g_kFloatZero
            ? static_cast<float>(static_cast<int32_t>(recovery->m_fixedFrame)) * g_kFloatOneThirtieth / length
            : g_kFloatZero;
    } else {
        const pcrServeDataLayout* const clip = CurrentClip(recovery);
        if (recovery->m_startTime != MatchClock()) {
            const float frames = (clip->Length() * 30.0f + 1.0f) - 1.0f;
            const float step = g_cm_frameTime / (1.0f - frames >= 0.0f ? 1.0f : frames);
            recovery->m_phase = ClampToRange(step * 30.0f + recovery->m_phase, 0.0f, 1.0f);
        }
        const float start = clip->Fraction(clip->m_releaseFrame);
        if (recovery->m_previousPhase < start && recovery->m_phase >= start)
            FieldAt<netCallback>(recovery, 0x50).Invoke(nullptr);
    }

    const uint32_t* const stacks = GuestPtr<uint32_t>(CurrentClip(recovery)->m_pBlends);
    const ClipStack* const clips = GuestPtr<ClipStack>(stacks[recovery->m_blend]);
    AnimFrame* const frame = &FieldAt<AnimFrame>(recovery, 0x80);
    clips->Sample(recovery->m_previousPhase, recovery->m_phase, frame, &FieldAt<AnimFrame>(recovery, 0x94));

    recovery->m_motion = {};
    alignas(16) QuatPose motion;
    AnimFrame_GetPose(frame, kAnimDofMoverTranslation, kAnimDofMoverRotation, 0, &motion);
    recovery->m_motion = reinterpret_cast<const vec3&>(motion.m_translation);
    if (!MatchSlots()->m_bFarSide[slot]) {
        const vec3 movement = recovery->m_motion;
        recovery->m_motion = { g_hitVectorFlip.x - movement.x, g_hitVectorFlip.y - movement.y,
                                    g_hitVectorFlip.z - movement.z, g_hitVectorFlip._pad - movement._pad };
    }

    static_cast<const pongCreature*>(recovery->m_pCreature)->m_animObserver->OnClipPlayed(
        clips->GetHeaviestClip()->m_name, recovery->m_previousPhase, recovery->m_phase);
}

/**
 * pcrServeBlender_FillPlayback @ 0x820DD3E8 (was game_D3E8) | size: 0x180
 *
 * Fills the player's entry of the playback table from the running serve: when
 * it ends, when its ContactFrame is due, and where the player stands at the
 * start and at that frame.
 */
void pcrServeBlender_FillPlayback(const void* recoveryState) {
    const pcrServeBlenderLayout* recovery = static_cast<const pcrServeBlenderLayout*>(recoveryState);
    const pcrServeDataLayout* clip = CurrentClip(recovery);
    const int32_t player = recovery->m_playerIndex;
    pcrPlayback* entry = PlaybackOf(player);

    entry->m_isKindOne   = clip->m_serveType == 1;
    entry->m_endTime     = clip->Length() + MatchClock();
    entry->m_isServe     = 1;
    entry->m_contactTime = recovery->m_startTime
                         + static_cast<float>(clip->m_contactFrame) * g_kFloatOneThirtieth;

    const uint32_t* transforms = GuestPtr<uint32_t>(clip->m_pBlends);
    void* transform = GuestPtr<void>(transforms[recovery->m_blend]);
    const vec3 position = FieldAt<vec3>(MatchSlots()->GetPlayerMatrix(player), 0x30);
    entry->m_endPosition = AddVec(FieldAt<vec3>(transform, 0x60), position);

    alignas(16) vec3 result;
    const vec3* const offset = ClipStack_GetMotion(&result, static_cast<const ClipStack*>(transform), g_kFloatZero,
                                                   clip->Fraction(clip->m_contactFrame));
    entry->m_contactPosition = AddVec(*offset, position);
}

/**
 * pongCreature::IsHoldingBall @ 0x820C7890 | size: 0x100 (was IsActionComplete)
 *
 * True in the play modes 2 and 3, before a serve. Otherwise true while a serve
 * has not reached its ReleaseFrame, at which the ball leaves the hand.
 */
bool pongCreature::IsHoldingBall() const {
    if (m_playMode == PLAY_MODE_RESTING || m_playMode == PLAY_MODE_SERVE)
        return true;
    if (!m_blender->IsServing())
        return false;

    const pcrServeBlenderLayout* recovery = m_blender->m_pServeBlender;
    const pcrServeDataLayout* clip = CurrentClip(recovery);
    return clip && recovery->m_phase < clip->Fraction(clip->m_releaseFrame);
}
