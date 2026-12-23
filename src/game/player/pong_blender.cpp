/**
 * pong_blender.cpp - pongBlender, the animations of a player
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The queries (is a swing running, may one start) are in pong_player_state.cpp.
 * The update is in pong_blender_update.cpp, the resource constructor in anim/pong_blender_resource.cpp.
 */

#include "pong_blender.hpp"

#include "anim/pcr_face_anim_blender.hpp"
#include "anim/pcr_swing.hpp"
#include "anim/pcr_swing_blender.hpp"
#include "game/data/gd_cr_data.hpp"
#include "physics/ph_bound_layout.hpp"
#include "pong_player_internal.hpp"
#include "rage/animation/anim_frame.hpp"
#include "rage/sys_param.hpp"
#include "game/ball/pong_ball.hpp"

#include <initializer_list>

using namespace pongGuest;

struct atSingleton;

extern uint32_t g_activeBallNodePtr;           // @ 0x82606570  guest address of a gmBallNode
extern uint8_t  g_categoryUsed[2][14];         // @ 0x825EAB48
extern void*    g_pPostPointMgr;               // @ 0x8271A2FC
sysParam g_optionNoDeferredSwings("nodeferredswings");  // @ 0x825C9FA8
extern const QuatPose g_identityQuatPose;      // @ 0x825CB850
extern uint32_t g_messageSinkCount;            // @ 0x825F3864
extern void*    g_messageSinks[256];           // @ 0x825F3868
extern uint32_t g_messageSinkGroups[];         // @ 0x825F3968
extern uint8_t  g_messageSinkTargets[];        // @ 0x825F3A68

extern "C" void rage_free(void* memory);                          // @ 0x820C00C0
extern void crAnimBlenderState_Init(void* animSubState);          // @ 0x8224C810
extern void pongRecoveryState_Reset(void* recoveryState);         // @ 0x820DCD20 (was game_CD20)  stops a serve
extern void Vector_RotateY(float* vec, float angle);              // @ 0x8223AB70

namespace {

constexpr int      kSwingCategories = 14;
constexpr uint16_t kMessagePointOver = 0x4805;  // counts one more play of the clip after a point
constexpr float    kFrameTime = 1.0f / 30.0f;   // @ 0x82079BB8
constexpr float    kPi = 3.14159274f;           // @ 0x82079B30

AnimFrame* FrameAt(pongPlayerState* blender, uint32_t offset) {
    return reinterpret_cast<AnimFrame*>(reinterpret_cast<uint8_t*>(blender) + offset);
}

pcrFaceAnimBlender* FaceBlender(const pongPlayerState* blender) {
    return GuestPtr<pcrFaceAnimBlender>(blender->m_unk084);
}

void ClearUsedCategories(int32_t playerIndex) {
    for (int i = 0; i < kSwingCategories; ++i)
        g_categoryUsed[playerIndex][i] = 0;
}

float BallRadius() {
    void* ball = ReadGuestPtr<void>(GuestPtr<void>(g_gameBallStatePtr), 0);
    if (!ball)
        return 0.0f;
    return FieldAt<float>(ReadGuestPtr<void>(ReadGuestPtr<void>(ball, 0x04), 0x0C), 0x08);
}

const gdCrAttachmentData* BallAttachment(const pongPlayerState* blender) {
    const void* character = plrPlayerMgr_GetCharData(g_pGameData, blender->PlayerIndex());
    return ReadGuestPtr<gdCrData>(character, 0x2C)->m_attachments[gdCrData::ATTACHMENT_BALL];
}

}  // namespace

// ── Set-up ──────────────────────────────────────────────────────────────────

/** pongBlender::~pongBlender @ 0x820CB960 | size: 0xE0. Only the four frames of animation have to be destroyed. */
static void DestroyFrames(pongPlayerState* blender) {
    for (uint32_t offset = 0x50; offset >= 0x20; offset -= 0x10)
        FrameAt(blender, offset)->AnimFrame::~AnimFrame();
}

/** pongBlender_Destroy @ 0x820CB910 | size: 0x50 [vtable slot 0]. The entry of the base at +0x04 is 0x820CEB70. */
pongPlayerState* pongBlender_Destroy(pongPlayerState* blender, int flags) {
    DestroyFrames(blender);
    if (flags & 1)
        rage_free(blender);
    return blender;
}

/** pongBlender_SetPlayerIndex @ 0x820CBA40 | size: 0x188 (was game_BA40). Also starts listening to messages. */
void pongBlender_SetPlayerIndex(pongPlayerState* blender, int32_t playerIndex) {
    FieldAt<int32_t>(blender, 0x08) = playerIndex;
    if (blender->m_pRecoveryState)
        blender->m_pRecoveryState->m_playerIndex = playerIndex;
    if (pcrFaceAnimBlender* face = FaceBlender(blender))
        face->m_playerIndex = playerIndex;
    if (blender->m_pSwingBlender)
        blender->m_pSwingBlender->m_playerIndex = playerIndex;
    for (pcrSwingSolver* solver : blender->m_pSwingSlots) {
        if (solver)
            solver->m_playerIndex = playerIndex;
    }
    if (blender->m_pAnimState)
        FieldAt<int32_t>(blender->m_pAnimState, 0x198) = playerIndex;

    if (blender->m_pCreatureState2) {
        CallVirtual<void>(blender->m_pCreatureState2, 2, playerIndex);

        void* const sink = reinterpret_cast<uint8_t*>(blender) + 4;  // the second base
        bool isRegistered = false;
        for (uint32_t i = 0; i < g_messageSinkCount; ++i) {
            if (g_messageSinks[i] == sink) {
                isRegistered = true;
                break;
            }
        }
        if (!isRegistered) {
            g_messageSinkTargets[g_messageSinkCount] = 128;
            g_messageSinks[g_messageSinkCount]       = sink;
            g_messageSinkGroups[g_messageSinkCount]  = 0x200;
            ++g_messageSinkCount;
        }
    }
    CallVirtual<void>(blender->m_pCreatureState, 2, playerIndex);
}

/** pongBlender_OnMessage @ 0x820CD3B8 | size: 0xB0 */
void pongBlender_OnMessage(void* sink, const uint16_t* message) {
    pongPlayerState* blender = reinterpret_cast<pongPlayerState*>(static_cast<uint8_t*>(sink) - 4);
    if (!blender->m_pCreatureState2 || *message != kMessagePointOver)
        return;
    if (blender->m_pCreatureState2->IsActive())
        return;
    if (blender->PlayerIndex() != FieldAt<int32_t>(g_pPostPointMgr, 0x08))
        return;
    const int32_t index = FieldAt<int32_t>(blender->m_pCreatureState2, 0x1AC);
    if (index >= 0)
        ++ReadGuestPtr<int32_t>(blender->m_pCreatureState2, 0x1A0)[index];
}

/** pongBlender_Reset @ 0x820CBBC8 | size: 0x350 (was LocomotionStateAnim_BBC8_g) */
void pongBlender_Reset(pongPlayerState* blender) {
    blender->m_pSwingSubState = nullptr;
    FieldAt<uint8_t>(blender, 0x14) = 0;
    for (pcrSwingSolver* solver : blender->m_pSwingSlots) {
        if (solver) {
            solver->m_plan.Clear();
            solver->m_targetPosition = {};
        }
    }
    if (blender->m_pSwingBlender)
        blender->m_pSwingBlender->Stop();
    if (blender->m_pRecoveryState)
        pongRecoveryState_Reset(blender->m_pRecoveryState);
    if (pongAnimState* swing = blender->m_pAnimState) {
        crAnimBlenderState_Init(&swing->m_pAnimSubState);
        swing->m_swingPhase = 0.0f;
    }
    if (blender->m_pCreatureState2)
        CallVirtual<void>(blender->m_pCreatureState2, 3);
    if (pcrFaceAnimBlender* face = FaceBlender(blender))
        face->Reset();
    CallVirtual<void>(blender->m_pCreatureState, 3);
    if (blender->m_pSwingData)
        CallVirtual<void>(blender->m_pSwingData, 3, 1,
                          MatchSlots()->GetPlayerMatrix(blender->PlayerIndex()), 0);

    AnimSkeleton* const skeleton = static_cast<AnimSkeleton*>(blender->m_pParent);
    AnimFrame* const frame = FrameAt(blender, 0x40);
    blender->m_animTimer = -1.0f;
    FieldAt<uint8_t>(blender, 0x13) = 0;
    AnimSkeleton_ApplyFrame(skeleton, frame);
    AnimFrame_SetPose(frame, kAnimDofMoverTranslation, kAnimDofMoverRotation, 0, &g_identityQuatPose);
    blender->m_swingSelectResult = 1;
    ClearUsedCategories(blender->PlayerIndex());
}

/** pongBlender_PrepareServe @ 0x820CE2B8 | size: 0xC8 (was game_E2B8) */
void pongBlender_PrepareServe(pongPlayerState* blender) {
    FieldAt<uint8_t>(blender, 0x13) = 1;
    CallVirtual<void>(blender->m_pSwingData, 3, 0, 0, 0);
    pongAnimState* swing = blender->m_pAnimState;
    crAnimBlenderState_Init(&swing->m_pAnimSubState);
    swing->m_swingPhase = 0.0f;
    blender->m_pSwingBlender->Stop();
}

// ── Swings ──────────────────────────────────────────────────────────────────

/** pongBlender_MustQueueSwing @ 0x820CC2C0 | size: 0x108 (was game_C2C0). Only for players at a controller. */
bool pongBlender_MustQueueSwing(const pongPlayerState* blender, const SwingPlan* plan) {
    if (g_optionNoDeferredSwings.IsSet())
        return false;
    if (MatchSlots()->m_controlModes[blender->PlayerIndex()] != 1 || (plan->m_flags & SwingPlan::kAbort))
        return false;
    if (!plan->HasSnapshot())
        return true;
    return !(plan->m_flags & (SwingPlan::kMiss | SwingPlan::kUnk01)) && plan->m_timeUntilStart > 0.0f;
}

/** pongBlender_StartSwing @ 0x820CE170 | size: 0x148 (was game_E170). Starts the swing of the chosen solver. */
void pongBlender_StartSwing(pongPlayerState* blender) {
    pcrSwingSolver* const solver = blender->m_pSwingSubState;
    solver->FudgeBall();
    ShotEntry(blender->PlayerIndex())->m_hitZone = solver->m_plan.m_hitZone;
    blender->m_pSwingBlender->Start(&solver->m_plan, &solver->m_targetPosition);

    if (pcrFaceAnimBlender* face = FaceBlender(blender)) {
        uint8_t flags = 0;
        if (solver->m_unk178)
            flags |= pcrFaceAnimBlender::kFlag0;
        if (solver->m_unk179)
            flags |= pcrFaceAnimBlender::kFlag1;
        if (solver->m_plan.m_flags & SwingPlan::kAbort)
            flags |= pcrFaceAnimBlender::kAbort;
        if (solver->m_plan.m_flags & SwingPlan::kMiss)
            flags |= pcrFaceAnimBlender::kMiss;
        face->StartSwing(flags, solver->m_plan.m_hitZone);
    }
    ClearUsedCategories(blender->PlayerIndex());
}

/**
 * pongBlender_GetPaddleVelocity @ 0x820CE458 | size: 0x1FC (was pongPlayer_E458_g)
 *
 * For a swing the PostHitPaddleVel of its clips, faster by as much as the
 * contact comes earlier than in the clips. For a serve that of its clip. Turned
 * round for the player on the far side.
 */
vec3* pongBlender_GetPaddleVelocity(vec3* out, pongPlayerState* blender) {
    out->x = out->y = out->z = 0.0f;
    const pcrSwingBlender* swing = blender->m_pSwingBlender;
    const bool isSwinging = swing && swing->IsRunning();
    if (!isSwinging && !blender->IsRecovering())
        return out;

    if (isSwinging) {
        const SwingPlan& plan = blender->m_pSwingSubState->m_plan;
        vec3 velocity = reinterpret_cast<const vec3&>(plan.m_clips.m_unk30[2]);
        if (plan.m_timeUntilStart >= 0.0f && !swing->m_hasAnticipation) {
            const float speed = static_cast<float>(plan.m_contactFrame) * kFrameTime
                              / (swing->m_contactTime - swing->m_startTime);
            velocity.x *= speed;
            velocity.y *= speed;
            velocity.z *= speed;
            velocity._pad *= speed;
        }
        *out = velocity;
    } else if (blender->IsRecovering()) {
        const pongRecoveryState* serve = blender->m_pRecoveryState;
        const void* clip = GuestPtr<void>(
            ReadGuestPtr<uint32_t>(serve->m_pFollowAction, 0x2C)[serve->m_transformIndex]);
        if (clip) {
            *out = FieldAt<vec3>(clip, 0x50);
        } else {
            vec3 none;
            none.x = none.y = none.z = 0.0f;  // the fourth lane is left unset
            *out = none;
        }
    }
    if (!MatchSlots()->m_unk40[blender->PlayerIndex()])
        Vector_RotateY(&out->x, kPi);
    return out;
}

// ── Frames ──────────────────────────────────────────────────────────────────

/** pongBlender_BlendFrame @ 0x820CC5A8 | size: 0xD0 (was game_C5A8). The timer goes from 0 to 1 and then to -1. */
AnimFrame* pongBlender_BlendFrame(pongPlayerState* blender, const AnimFrame* frame) {
    AnimFrame* const result = FrameAt(blender, 0x50);
    AnimFrame_Blend(result, FrameAt(blender, 0x40), nullptr, nullptr, nullptr, 0.0f, AnimDof_CopyCallback, 0);
    float weight = blender->m_animTimer >= 0.0f ? blender->m_animTimer : 0.0f;
    weight = weight - 1.0f >= 0.0f ? 1.0f : weight;
    AnimFrame_Blend(result, frame, nullptr, nullptr, nullptr, weight, AnimDof_BlendCallback, 0);

    blender->m_animTimer += g_cm_frameTime;
    if (blender->m_animTimer > 1.0f)
        blender->m_animTimer = -1.0f;
    return result;
}

/** pongBlender_IsPlayingAlternative @ 0x820CD738 | size: 0x74 (was game_D738). Asks the current state of the movement, if it is not blending. */
int pongBlender_IsPlayingAlternative(pongPlayerState* blender) {
    if (FieldAt<float>(blender, 0xA8) > 0.0f || FieldAt<float>(blender, 0xA8) != FieldAt<float>(blender, 0xA8)) {
        const pongSwingData* movement = blender->m_pSwingData;
        if (FieldAt<uint8_t>(movement, 0x154)) {
            if (void* state = ReadGuestPtr<void>(movement, 0xC0))
                return CallVirtual<int>(state, 15);
        }
    }
    return 0;
}

/**
 * pongBlender_GetHeldBallMatrix @ 0x820CE090 | size: 0xDC (was game_E090)
 *
 * The attachment is made for a ball of the normal size; a larger one is moved
 * along the first axis of the hand by what its radius has grown.
 */
void pongBlender_GetHeldBallMatrix(pongPlayerState* blender, phMat44* outMatrix) {
    const AnimSkeleton* skeleton = static_cast<const AnimSkeleton*>(blender->m_pParent);
    phMat44 hand;
    BallAttachment(blender)->GetBoneMatrix(&hand, skeleton);
    BallAttachment(blender)->GetPropMatrix(outMatrix, skeleton);

    const float scale = GuestPtr<gmBallNode>(g_activeBallNodePtr)->m_scale;
    const float distance = (1.0f - 1.0f / scale) * BallRadius();
    outMatrix->row[3].x += hand.row[0].x * distance;
    outMatrix->row[3].y += hand.row[0].y * distance;
    outMatrix->row[3].z += hand.row[0].z * distance;
    outMatrix->row[3].w += hand.row[0].w * distance;
}
