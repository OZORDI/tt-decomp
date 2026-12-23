/**
 * pong_blender_update.cpp - The pose of a player in one step
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "pong_blender.hpp"

#include "anim/pcr_face_anim_blender.hpp"
#include "anim/pcr_swing.hpp"
#include "anim/pcr_swing_blender.hpp"
#include "physics/ph_bound_layout.hpp"
#include "pong_player_internal.hpp"
#include "rage/animation/anim_frame.hpp"
#include "rage/animation/anim_player.hpp"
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

/** How much of the movement shows, 0 to 1. On the player this is a pointer. */
float& MovementWeight(pongPlayerState* blender) { return FieldAt<float>(blender, 0xA8); }

/** The clip that covers the movement and how far it has come. */
struct ActionPhase {
    bool  m_isBlended;     // the movement shows at both ends
    float m_phase;
    float m_fadeInEnd;
    float m_fadeOutStart;
    float m_end;
};

AnimFrame* FrameAt(void* object, uint32_t offset) {
    return reinterpret_cast<AnimFrame*>(static_cast<uint8_t*>(object) + offset);
}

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

void StopMovement(pongPlayerState* blender) {
    blender->m_pLocomotion->m_isEnabled = false;
}

/** The movement goes on from a place, in one of the poses that it can be entered with. */
void StartMovement(pongPlayerState* blender, const phMat44* place, int entryPose) {
    blender->m_pLocomotion->Start(1, &place->row[0].x, entryPose);
    blender->m_pLocomotion->m_isEnabled = true;
}

/** Starts the movement where a clip has brought the player, facing as at the start of a point. */
void StartMovementAfterClip(pongPlayerState* blender, const AnimFrame* frame) {
    alignas(16) phMat44 place = *reinterpret_cast<const phMat44*>(MatchSlots()->GetPlayerMatrix(blender->PlayerIndex()));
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

/** Runs an emote blender (slot 4) and takes its pose (slot 8). */
void UpdateEmote(void* emoteBlender, AnimFrame* frame) {
    CallVirtual<void>(emoteBlender, 4);
    CallVirtual<void>(emoteBlender, 8, frame);
}

void UpdateServe(pongPlayerState* blender, ActionPhase* action) {
    pongRecoveryState* const serve = blender->m_pRecoveryState;
    if (blender->m_pLocomotion && WasPassed(serve->m_recoveryTimer, serve->m_unkA8, action->m_fadeInEnd))
        StopMovement(blender);

    const pongLocomotionController* const movement = blender->m_pLocomotion;
    pongRecoveryState_Update(serve, movement->m_mode == 0 && movement->m_action == 3, movement->m_side == 1);

    const float end = pongRecoveryState_GetEndFraction(serve);
    if (WasPassed(serve->m_recoveryTimer, serve->m_unkA8, end) && blender->m_pLocomotion)
        StartMovementAfterClip(blender, FrameAt(serve, 0x80));

    if (serve->m_bForceBlock) {
        CopyFrame(FrameAt(blender, 0x20), &blender->m_pLocomotion->m_frame);
        return;
    }
    CopyFrame(FrameAt(blender, 0x20), FrameAt(serve, 0x80));
    action->m_isBlended    = true;
    action->m_phase        = serve->m_recoveryTimer;
    action->m_fadeOutStart = pongRecoveryState_GetEndFraction(serve);
}

void UpdateAnimState(pongPlayerState* blender, ActionPhase* action) {
    pongAnimState* const state = blender->m_pAnimState;
    if (blender->m_pLocomotion && WasPassed(state->GetPhase(), state->GetPreviousPhase(), action->m_fadeInEnd))
        StopMovement(blender);

    pongAnimState_Update(state);
    if (blender->m_pLocomotion) {
        const float end = pongAnimState_GetEndPhase(state);
        if (WasPassed(state->GetPhase(), state->GetPreviousPhase(), end))
            StartMovementAfterClip(blender, FrameAt(state, 0x180));
    }

    CopyFrame(FrameAt(blender, 0x20), FrameAt(state, 0x180));
    action->m_isBlended    = !FieldAt<uint8_t>(blender, 0x13);
    action->m_phase        = state->GetPhase();
    action->m_fadeOutStart = pongAnimState_GetEndPhase(state);
}

/** Returns whether an emote after the point is to be blended in. */
bool UpdateSwing(pongPlayerState* blender, ActionPhase* action) {
    pcrSwingBlender* const swing = blender->m_pSwingBlender;
    if (blender->m_pLocomotion && WasPassed(swing->m_phase, swing->m_previousPhase, action->m_fadeInEnd))
        StopMovement(blender);

    if (g_swingInFlightFlag)
        blender->m_pSwingSubState = blender->m_pSwingSlots[0];
    const SwingPlan* const plan = &blender->m_pSwingSubState->m_plan;
    swing->m_previousPhase = swing->m_phase;
    swing->UpdatePhase(plan);
    swing->UpdatePose(plan);
    swing->PostEvents(plan);

    const AnimClip* const clip = plan->m_clips.m_clips[0];
    if (blender->m_unk084 && !g_swingInFlightFlag) {
        pcrFaceAnimBlender* const face = GuestPtr<pcrFaceAnimBlender>(blender->m_unk084);
        face->m_unk0C = Fraction(clip, plan->m_contactFrame);
        face->m_unk10 = swing->m_phase;
    }

    const float blendOut = Fraction(clip, plan->m_blendOutFrame);
    if (WasPassed(swing->m_phase, swing->m_previousPhase, blendOut) && blender->m_pLocomotion) {
        alignas(16) phMat44 place = *reinterpret_cast<const phMat44*>(g_identityMatrix);
        place.row[3] = reinterpret_cast<const phVec4&>(PlaybackOf(blender->PlayerIndex())->m_endPosition);
        StartMovement(blender, &place, plan->m_entryPose);
    }

    CopyFrame(FrameAt(blender, 0x20), &swing->m_frame);
    action->m_isBlended = !FieldAt<uint8_t>(blender, 0x13) && !g_swingInFlightFlag;
    action->m_phase     = swing->m_phase;
    if (plan->m_snapshot.m_time > 0.0f) {
        action->m_fadeOutStart = blendOut;
        action->m_end          = swing->m_blendEndPhase;
    }
    const bool showsEmote = blender->IsCreatureState2Active() && action->m_phase > action->m_fadeOutStart;
    if (swing->m_phase >= swing->m_blendEndPhase)
        blender->m_pSwingSubState = nullptr;
    return showsEmote;
}

void UpdatePostPoint(pongPlayerState* blender, ActionPhase* action) {
    if (blender->m_pLocomotion)
        StopMovement(blender);
    UpdateEmote(blender->m_pCreatureState2, FrameAt(blender, 0x20));
    if (blender->IsSwingTimerActive())
        return;

    const AnimPlayer* const player = &FieldAt<AnimPlayer>(blender->m_pCreatureState2, 0x10);
    const uint32_t clipAddress = player->m_mode == AnimPlayer::kModeClip ? player->m_clip : 0;
    const float duration = FieldAt<float>(GuestPtr<AnimClip>(clipAddress), 0x0C);
    action->m_phase        = player->m_phase;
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
void BlendMovement(pongPlayerState* blender, const ActionPhase& action) {
    AnimBoneSlotWeightFilter* const bodyParts = GuestPtr<AnimBoneSlotWeightFilter>(blender->m_bodyPartFilter);
    float& movementWeight = MovementWeight(blender);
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
    AnimFrame_Blend(FrameAt(blender, 0x20), &blender->m_pLocomotion->m_frame, nullptr, filter,
                    filter ? bodyParts : nullptr, weight, AnimDof_BlendCallback, 0);
}

}  // namespace

/**
 * pongPlayer_UpdateLocomotionState @ 0x820CC678 | size: 0xBB0
 *
 * Runs what plays now: an emote, a serve, the clip of pongAnimState, a swing,
 * the emote after a point or, without any of them, the movement. The movement
 * is mixed into the start and the end of the clips. The face comes last. The
 * pose is left in the frame at +0x20.
 */
void pongPlayer_UpdateLocomotionState(pongPlayer* playerState) {
    pongPlayerState* const blender = static_cast<pongPlayerState*>(playerState);
    AnimFrame* const frame = FrameAt(blender, 0x20);
    ActionPhase action = { false, 0.0f, blender->m_fadeInEnd, FieldAt<float>(blender, 0xA4), 1.0f };
    bool showsEmote = false;
    MovementWeight(blender) = 0.0f;

    if (blender->IsCreatureStateReady()) {
        if (blender->m_pLocomotion)
            StopMovement(blender);
        UpdateEmote(blender->m_pCreatureState, frame);
    } else if (blender->IsRecovering()) {
        UpdateServe(blender, &action);
    } else if (blender->IsSwingPhaseBlocked()) {
        UpdateAnimState(blender, &action);
    } else if (blender->IsSwingTimerActive()) {
        showsEmote = UpdateSwing(blender, &action);
    } else if (blender->IsCreatureState2Active()) {
        UpdatePostPoint(blender, &action);
    } else {
        if (blender->m_pLocomotion)
            blender->m_pLocomotion->m_isEnabled = true;
        CopyFrame(frame, &blender->m_pLocomotion->m_frame);
        MovementWeight(blender) = 1.0f;
    }

    if (action.m_isBlended)
        BlendMovement(blender, action);
    if (showsEmote && blender->IsCreatureState2Active()) {
        AnimFrame* const emoteFrame = FrameAt(blender, 0x30);
        UpdateEmote(blender->m_pCreatureState2, emoteFrame);
        AnimFrame_Blend(frame, emoteFrame, nullptr, nullptr, nullptr,
                        ClampToRange(MovementWeight(blender), 0.0f, 1.0f), AnimDof_BlendCallback, 0);
    }
    if (blender->m_unk084)
        GuestPtr<pcrFaceAnimBlender>(blender->m_unk084)->Update(frame);
    if (blender->m_extraFrame)
        CopyFrame(frame, GuestPtr<AnimFrame>(blender->m_extraFrame));
}
