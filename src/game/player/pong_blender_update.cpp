/**
 * pong_blender_update.cpp - The pose of a player in one step
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "pong_blender.hpp"

#include "anim/pcr_anim_blenders.hpp"
#include "anim/pcr_face_anim_blender.hpp"
#include "anim/pcr_serve_blender.hpp"
#include "anim/pcr_swing.hpp"
#include "anim/pcr_swing_blender.hpp"
#include "physics/ph_bound_layout.hpp"
#include "pong_player_internal.hpp"
#include "rage/animation/anim_frame.hpp"
#include "rage/misc/rage_cm_types.hpp"

using namespace pongGuest;

extern "C" const float g_identityMatrix[16];     // @ 0x825CB800
extern float ph_ClampAndSin(float t);            // @ 0x820CB6A0  the sine of a quarter turn

uint8_t g_blendsInByBodyPart = 0;  // @ 0x82606334
int32_t g_blendInCurve       = 0;  // @ 0x82606330  1 slow at first, 2 slow at the end, 3 both

namespace {

constexpr float kFrameTime      = 1.0f / 30.0f;  // @ 0x82079BB8
constexpr float kMovementPhase  = 0.4f;          // @ 0x825C9A40  the legs follow the movement again from here on
constexpr float kPostPointFade  = 0.26666668f;   // @ 0x82079D38  seconds

/** The clip that covers the movement and how far it has come. */
struct ActionPhase {
    bool  m_isBlended;     // the movement shows at both ends
    float m_phase;
    float m_fadeInEnd;
    float m_fadeOutStart;
    float m_end;
};

void CopyFrame(AnimFrame* frame, const AnimFrame* source) {
    AnimFrame_Blend(frame, source, nullptr, nullptr, nullptr, 0.0f, AnimDof_CopyCallback, 0);
}

bool WasPassed(float phase, float previousPhase, float limit) {
    return phase >= limit && previousPhase < limit;
}

/** 0 for a clip without length. */
float Fraction(const AnimClip* clip, int32_t frame) {
    return clip->m_duration > 0.0f ? static_cast<float>(frame) * kFrameTime / clip->m_duration : 0.0f;
}

void StopMovement(pongBlender* blender) {
    blender->m_locomotion->m_isEnabled = false;
}

/** The movement goes on from a place, in one of the poses that it can be entered with. */
void StartMovement(pongBlender* blender, const phMat44* place, int entryPose) {
    blender->m_locomotion->Start(1, &place->row[0].x, entryPose);
    blender->m_locomotion->m_isEnabled = true;
}

/** Starts the movement where a clip has brought the player, facing as at the start of a point. */
void StartMovementAfterClip(pongBlender* blender, const AnimFrame* frame) {
    alignas(16) phMat44 place = *reinterpret_cast<const phMat44*>(MatchSlots()->GetPlayerMatrix(blender->m_playerIndex));
    for (int row = 0; row < 3; ++row) {
        place.row[row].x = row == 0 ? 1.0f : 0.0f;
        place.row[row].y = row == 1 ? 1.0f : 0.0f;
        place.row[row].z = row == 2 ? 1.0f : 0.0f;
    }
    alignas(16) float translation[4];
    AnimFrame_GetRootTranslation(frame, 0, translation);
    place.row[3].x += translation[0];
    place.row[3].y += translation[1];
    place.row[3].z += translation[2];
    place.row[3].w += translation[3];
    StartMovement(blender, &place, 0);
}

/** Runs an emote blender and takes its pose. */
void UpdateEmote(pcrEmoteBlender* emoteBlender, AnimFrame* frame) {
    emoteBlender->Update();
    emoteBlender->SamplePose(frame);
}

void UpdateServe(pongBlender* blender, ActionPhase* action) {
    pcrServeBlender* const serve = blender->m_serveBlender;
    if (blender->m_locomotion && WasPassed(serve->m_phase, serve->m_previousPhase, action->m_fadeInEnd))
        StopMovement(blender);

    const pongLocomotionController* const movement = blender->m_locomotion;
    serve->Update(movement->m_mode == 0 && movement->m_action == 3, movement->m_side == 1);

    const float end = serve->GetBlendOutPhase();
    if (WasPassed(serve->m_phase, serve->m_previousPhase, end) && blender->m_locomotion)
        StartMovementAfterClip(blender, &serve->m_frame.m_dofs);

    if (serve->m_isWaiting) {
        CopyFrame(&blender->m_frame, &blender->m_locomotion->m_frame);
        return;
    }
    CopyFrame(&blender->m_frame, &serve->m_frame.m_dofs);
    action->m_isBlended    = true;
    action->m_phase        = serve->m_phase;
    action->m_fadeOutStart = serve->GetBlendOutPhase();
}

void UpdateJunkSwing(pongBlender* blender, ActionPhase* action) {
    pcrJunkSwingBlender* const swing = blender->m_junkSwingBlender;
    if (blender->m_locomotion && WasPassed(swing->GetPhase(), swing->GetPreviousPhase(), action->m_fadeInEnd))
        StopMovement(blender);

    swing->Update();
    if (blender->m_locomotion) {
        const float end = swing->GetBlendOutPhase();
        if (WasPassed(swing->GetPhase(), swing->GetPreviousPhase(), end))
            StartMovementAfterClip(blender, &swing->m_frame.m_dofs);
    }

    CopyFrame(&blender->m_frame, &swing->m_frame.m_dofs);
    action->m_isBlended    = !blender->m_isInServeMode;
    action->m_phase        = swing->GetPhase();
    action->m_fadeOutStart = swing->GetBlendOutPhase();
}

/** Returns whether an emote after the point is to be blended in. */
bool UpdateSwing(pongBlender* blender, ActionPhase* action) {
    pcrSwingBlender* const swing = blender->m_swingBlender;
    if (blender->m_locomotion && WasPassed(swing->m_phase, swing->m_previousPhase, action->m_fadeInEnd))
        StopMovement(blender);

    if (g_swingInFlightFlag)
        blender->m_selectedSolver = blender->m_swingSolvers[0];
    const SwingPlan* const plan = &blender->m_selectedSolver->m_plan;
    swing->m_previousPhase = swing->m_phase;
    swing->UpdatePhase(plan);
    swing->UpdatePose(plan);
    swing->PostEvents(plan);

    const AnimClip* const clip = plan->m_clips.m_clips[0];
    if (blender->m_faceBlender && !g_swingInFlightFlag) {
        pcrFaceAnimBlender* const face = blender->m_faceBlender;
        face->m_contactPhase = Fraction(clip, plan->m_contactFrame);
        face->m_swingPhase = swing->m_phase;
    }

    const float blendOut = Fraction(clip, plan->m_blendOutFrame);
    if (WasPassed(swing->m_phase, swing->m_previousPhase, blendOut) && blender->m_locomotion) {
        alignas(16) phMat44 place = *reinterpret_cast<const phMat44*>(g_identityMatrix);
        place.row[3] = reinterpret_cast<const phVec4&>(PlaybackOf(blender->m_playerIndex)->m_endPosition);
        StartMovement(blender, &place, plan->m_entryPose);
    }

    CopyFrame(&blender->m_frame, &swing->m_frame.m_dofs);
    action->m_isBlended = !blender->m_isInServeMode && !g_swingInFlightFlag;
    action->m_phase     = swing->m_phase;
    if (plan->m_snapshot.m_time > 0.0f) {
        action->m_fadeOutStart = blendOut;
        action->m_end          = swing->m_blendEndPhase;
    }
    const bool showsEmote = blender->IsReactingToPoint() && action->m_phase > action->m_fadeOutStart;
    if (swing->m_phase >= swing->m_blendEndPhase)
        blender->m_selectedSolver = nullptr;
    return showsEmote;
}

void UpdatePostPoint(pongBlender* blender, ActionPhase* action) {
    if (blender->m_locomotion)
        StopMovement(blender);
    UpdateEmote(blender->m_postPointBlender, &blender->m_frame);
    if (blender->IsSwinging())
        return;

    const rage::crAnimPlayer& player = blender->m_postPointBlender->m_player;
    const float duration = player.GetClip()->m_duration;
    action->m_phase        = player.m_phase;
    action->m_fadeInEnd    = duration > 0.0f ? kPostPointFade / duration : 0.0f;
    action->m_fadeOutStart = 1.0f;
    action->m_isBlended    = action->m_phase < action->m_fadeInEnd;
}

/** Weight of the movement at the start of a clip. */
float GetFadeInWeight(float weight) {
    switch (g_blendInCurve) {
    case 1:  return rage::cmEaseIn(weight);
    case 2:  return ph_ClampAndSin(weight);
    case 3:  return rage::cmEaseInOut(weight);
    default: return weight;
    }
}

/** Mixes the movement into the first and the last part of a clip. */
void BlendMovement(pongBlender* blender, const ActionPhase& action) {
    AnimBoneSlotWeightFilter* const bodyParts = blender->m_bodyPartFilter;
    float& movementWeight = blender->m_movementWeight;
    AnimDofFilterFn filter = nullptr;
    float weight;

    if (action.m_fadeOutStart < 1.0f && action.m_phase > action.m_fadeOutStart) {
        const float faded = (action.m_phase - action.m_fadeOutStart) / (action.m_end - action.m_fadeOutStart);
        const float late = faded < kMovementPhase ? 0.0f
                                                  : ClampToRange((faded - kMovementPhase) * 1.6666666f, 0.0f, 1.0f);
        float* const weights = const_cast<float*>(bodyParts->m_slotWeights);
        weights[2] = faded;
        weights[0] = late;
        weights[1] = late;
        movementWeight = faded;
        filter = AnimFilter_BoneSlotWeight;
        weight = 1.0f;
    } else {
        if (!(action.m_fadeInEnd > 0.0f) || !(action.m_phase < action.m_fadeInEnd))
            return;
        const float faded = action.m_phase / action.m_fadeInEnd;
        if (g_blendsInByBodyPart) {
            const float early = 1.0f - ClampToRange(faded * 2.0f, 0.0f, 1.0f);
            float* const weights = const_cast<float*>(bodyParts->m_slotWeights);
            weights[2] = early;
            weights[0] = early;
            weights[1] = 1.0f - faded;
            movementWeight = faded;
            filter = AnimFilter_BoneSlotWeight;
            weight = 1.0f;
        } else {
            movementWeight = GetFadeInWeight(1.0f - faded);
            weight = ClampToRange(movementWeight, 0.0f, 1.0f);
        }
    }
    AnimFrame_Blend(&blender->m_frame, &blender->m_locomotion->m_frame, nullptr, filter,
                    filter ? bodyParts : nullptr, weight, AnimDof_BlendCallback, 0);
}

}  // namespace

/**
 * pongBlender::UpdateFrame @ 0x820CC678 | size: 0xBB0 (was pongPlayer_UpdateLocomotionState)
 *
 * Runs what plays now: an emote, a serve, a swing made while waiting, a swing,
 * the emote after a point or, without any of them, the movement. The movement
 * is mixed into the start and the end of the clips. The face comes last. The
 * pose is left in m_frame.
 */
void pongBlender::UpdateFrame() {
    ActionPhase action = { false, 0.0f, m_fadeInEnd, m_fadeOutStart, 1.0f };
    bool showsEmote = false;
    m_movementWeight = 0.0f;

    if (IsEmoting()) {
        if (m_locomotion)
            StopMovement(this);
        UpdateEmote(m_emoteBlender, &m_frame);
    } else if (IsServing()) {
        UpdateServe(this, &action);
    } else if (IsJunkSwinging()) {
        UpdateJunkSwing(this, &action);
    } else if (IsSwinging()) {
        showsEmote = UpdateSwing(this, &action);
    } else if (IsReactingToPoint()) {
        UpdatePostPoint(this, &action);
    } else {
        if (m_locomotion)
            m_locomotion->m_isEnabled = true;
        CopyFrame(&m_frame, &m_locomotion->m_frame);
        m_movementWeight = 1.0f;
    }

    if (action.m_isBlended)
        BlendMovement(this, action);
    if (showsEmote && IsReactingToPoint()) {
        UpdateEmote(m_postPointBlender, &m_emoteFrame);
        AnimFrame_Blend(&m_frame, &m_emoteFrame, nullptr, nullptr, nullptr,
                        ClampToRange(m_movementWeight, 0.0f, 1.0f), AnimDof_BlendCallback, 0);
    }
    if (m_faceBlender)
        m_faceBlender->Update(&m_frame);
    if (m_extraFrame)
        CopyFrame(&m_frame, m_extraFrame);
}
