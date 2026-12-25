/**
 * pong_player_recovery.cpp — The serve of a creature, played by pcrServeBlender
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The serve blender (pongBlender::m_serveBlender) plays one serve from one of
 * two lists.
 */

#include "pong_player_internal.hpp"

#include "game/match/match_timing.hpp"
#include "anim/pcr_anim_events.hpp"
#include "anim/pcr_serve_blender.hpp"
#include "anim/pcr_swing_blender.hpp"
#include "game/camera/replay_data.hpp"
#include "game/creature/pong_creature.hpp"
#include "game/match/gm_logic.hpp"
#include "game/match/pong_message_ids.hpp"
#include "game/network/pong_net_message_data.hpp"
#include "rage/animation/anim_frame.hpp"
#include "rage/animation/anim_math.hpp"

using namespace pongGuest;

namespace {

constexpr float kSecondsPerFrame = 1.0f / 30.0f;  // @ 0x82079BB8

float MatchClock() {
    return GetMatchTiming()->m_time;
}

vec3 AddVec(const vec3& a, const vec3& b) {
    return { a.x + b.x, a.y + b.y, a.z + b.z, a._pad + b._pad };
}

}  // namespace

/**
 * pcrServeBlender::Reset @ 0x820DCD20 | size: 0x98 (was game_CD20)
 *
 * No serve: phases at 1 (over), no clip, zero positions and no callback that
 * locks.
 */
void pcrServeBlender::Reset() {
    m_previousPhase = 1.0f;
    m_phase = 1.0f;
    m_motion.x = 0.0f;
    m_motion.y = 0.0f;
    m_motion.z = 0.0f;
    m_isWaiting = 0;
    m_startTime = -1.0f;
    m_position = {};
    m_serve = nullptr;
    m_blend = -1;
    m_fixedClip = -1;
    m_reservedAfterFixedClip = 0;
    m_fixedFrame = 0;
    m_isLockedCallback = {};
}

/**
 * pcrServeBlender::Start @ 0x820DD060 | size: 0x160 (was game_D060)
 *
 * Does nothing while a serve runs or waits. The serve is the last one of the
 * main list, or of the alternate list when useAlternate is set. Messages 0x1004
 * and 0x1002 announce the start.
 */
void pcrServeBlender::Start(const vec3* position, bool startClip, bool useAlternate) {
    if (m_isWaiting || !(m_phase >= 1.0f))
        return;

    const uint32_t playerSlot = m_creature->m_playerIndex;
    if (!startClip || IsLocked()) {
        m_isWaiting = 1;
        return;
    }

    m_startTime = MatchClock();
    const atArray<pcrServeData*>& serves = useAlternate ? m_alternateServes : m_serves;
    m_serve = serves[serves.GetCount() - 1];
    m_position = *position;
    FillPlayback();

    m_previousPhase = 0.0f;
    m_phase = 0.0f;
    PostGameMessage(msgPlyr::kServeAnimStart, SlotMask(playerSlot) | 0x40, 0, nullptr);

    if (g_gameLogicType != GAME_LOGIC_TRAINING)
        g_pReplayMgr->StartRecording();

    PostGameMessage(msgPlyr::kServeReady, SlotMask(static_cast<uint32_t>(m_playerIndex)) | 0x40, 0, nullptr);
}

/** pcrServeBlender::GetBlendOutPhase @ 0x820DD238 | size: 0x60 (was pongPlayer_D238_g). 1 when there is no serve. */
float pcrServeBlender::GetBlendOutPhase() const {
    return m_serve ? m_serve->GetPhase(m_serve->m_blendOutFrame) : 1.0f;
}

/**
 * pcrServeBlender::IsAnticipating @ 0x820DD298 | size: 0xEC (was pongPlayer_IsWithinTimingWindow)
 *
 * True from the ReleaseFrame of the running serve up to its AnticipationFrame.
 * False without a serve, or when it is over and none waits.
 */
bool pcrServeBlender::IsAnticipating() const {
    if (!m_serve)
        return false;
    if (!m_isWaiting && m_phase >= 1.0f)
        return false;
    return m_serve->GetPhase(m_serve->m_anticipationFrame) > m_phase
        && m_serve->GetPhase(m_serve->m_releaseFrame) <= m_phase;
}

/** pcrServeBlender::IsLocked @ 0x820DD388 | size: 0x60 (was game_D388). Asks the callback; false when there is none. */
bool pcrServeBlender::IsLocked() const {
    if (m_isLockedCallback.m_kind == netCallback::kNone)
        return false;

    int32_t result;
    m_isLockedCallback.Invoke(&result);
    return result != 0;
}

/**
 * pcrServeBlender::Update @ 0x820DCDB8 | size: 0x2A8 (was LocomotionStateAnim_CDB8_g)
 *
 * Starts a serve that was held back, once its callback allows it. Then moves
 * the clip on by one step: samples its pose, finds the movement of the step
 * and lets the observer send the events of the clip.
 */
void pcrServeBlender::Update(bool startClip, bool useAlternate) {
    const int32_t slot = m_creature->m_playerIndex;
    if (m_isWaiting && startClip && !IsLocked()) {
        m_isWaiting = 0;
        Start(&FieldAt<vec3>(MatchSlots()->GetPlayerMatrix(slot), 0x30), startClip, useAlternate);
    }
    if (m_isWaiting)
        return;

    m_previousPhase = m_phase;
    if (m_fixedClip >= 0) {
        // The original takes the clip from address 0x24 here, a null pointer it
        // must have found at compile time. m_fixedClip is not known to be ever set.
        const uint32_t animation = *GuestPtr<const volatile uint32_t>(0x24);
        const float length = FieldAt<float>(GuestPtr<void>(animation), 0x0C);
        m_phase = length > 0.0f
            ? static_cast<float>(static_cast<int32_t>(m_fixedFrame)) * kSecondsPerFrame / length
            : 0.0f;
    } else {
        if (m_startTime != MatchClock()) {
            const float frames = (m_serve->m_lowClip->m_duration * 30.0f + 1.0f) - 1.0f;
            const float step = g_cm_frameTime / (1.0f - frames >= 0.0f ? 1.0f : frames);
            m_phase = ClampToRange(step * 30.0f + m_phase, 0.0f, 1.0f);
        }
        const float release = m_serve->GetPhase(m_serve->m_releaseFrame);
        if (m_previousPhase < release && m_phase >= release)
            m_onRelease.Invoke(nullptr);
    }

    const pcrSwingBlend* const clips = m_serve->m_blends[m_blend];
    clips->Sample(m_previousPhase, m_phase, &m_frame.m_dofs, &m_blendFrame.m_dofs);

    m_motion = {};
    alignas(16) QuatPose motion;
    AnimFrame_GetPose(&m_frame.m_dofs, kAnimDofMoverTranslation, kAnimDofMoverRotation, 0, &motion);
    m_motion = reinterpret_cast<const vec3&>(motion.m_translation);
    if (!MatchSlots()->m_bFarSide[slot]) {
        const vec3 movement = m_motion;
        m_motion = { g_hitVectorFlip.x - movement.x, g_hitVectorFlip.y - movement.y,
                     g_hitVectorFlip.z - movement.z, g_hitVectorFlip._pad - movement._pad };
    }

    m_creature->m_animObserver->OnClipPlayed(clips->GetHeaviestClip()->m_name, m_previousPhase, m_phase);
}

/**
 * pcrServeBlender::FillPlayback @ 0x820DD3E8 | size: 0x180 (was game_D3E8)
 *
 * When the serve ends, when its ContactFrame is due, and where the player
 * stands at the end and at that frame.
 */
void pcrServeBlender::FillPlayback() const {
    pcrPlayback* const entry = PlaybackOf(m_playerIndex);
    entry->m_isKindOne   = m_serve->m_serveType == 1;
    entry->m_endTime     = m_serve->m_lowClip->m_duration + MatchClock();
    entry->m_isServe     = 1;
    entry->m_contactTime = m_startTime + static_cast<float>(m_serve->m_contactFrame) * kSecondsPerFrame;

    const pcrSwingBlend* const clips = m_serve->m_blends[m_blend];
    const vec3 position = FieldAt<vec3>(MatchSlots()->GetPlayerMatrix(m_playerIndex), 0x30);
    entry->m_endPosition = AddVec(clips->m_totalMoverTranslation, position);
    entry->m_contactPosition = AddVec(clips->GetMotion(0.0f, m_serve->GetPhase(m_serve->m_contactFrame)), position);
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

    const pcrServeBlender* const serveBlender = m_blender->m_serveBlender;
    const pcrServeData* const serve = serveBlender->m_serve;
    return serve && serveBlender->m_phase < serve->GetPhase(serve->m_releaseFrame);
}
