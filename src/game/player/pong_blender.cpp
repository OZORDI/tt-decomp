/**
 * pong_blender.cpp - pongBlender, the animations of a player
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The queries (is a swing running, may one start) are in pong_player_state.cpp.
 * The update is in pong_blender_update.cpp, SelectSwing in pong_player.cpp, the resource constructor in
 * anim/pong_blender_resource.cpp.
 */

#include "pong_blender.hpp"

#include "anim/pcr_anim_blenders.hpp"
#include "anim/pcr_face_anim_blender.hpp"
#include "anim/pcr_serve_blender.hpp"
#include "anim/pcr_swing.hpp"
#include "anim/pcr_swing_blender.hpp"
#include "game/data/gd_cr_data.hpp"
#include "game/match/pong_message_ids.hpp"
#include "game/player/player_char_data.hpp"
#include "physics/ph_archetype.hpp"
#include "physics/ph_bound_layout.hpp"
#include "pong_player_internal.hpp"
#include "rage/animation/anim_frame.hpp"
#include "rage/sys_param.hpp"
#include "game/ball/pong_ball.hpp"

#include <initializer_list>

using namespace pongGuest;

extern gmBallNode* g_activeBallNodePtr;        // @ 0x82606570  a gmBallNode
extern uint8_t  g_categoryUsed[2][14];         // @ 0x825EAB48
extern void*    g_pPostPointMgr;               // @ 0x8271A2FC
sysParam g_optionNoDeferredSwings("nodeferredswings");  // @ 0x825C9FA8
extern const QuatPose g_identityQuatPose;      // @ 0x825CB850
extern uint32_t g_messageSinkCount;            // @ 0x825F3864
extern void*    g_messageSinks[256];           // @ 0x825F3868
extern uint32_t g_messageSinkGroups[];         // @ 0x825F3968
extern uint8_t  g_messageSinkTargets[];        // @ 0x825F3A68

extern void Vector_RotateY(float* vec, float angle);              // @ 0x8223AB70

namespace {

constexpr int      kSwingCategories = 14;
constexpr float    kFrameTime = 1.0f / 30.0f;   // @ 0x82079BB8
constexpr float    kPi = 3.14159274f;           // @ 0x82079B30

void ClearUsedCategories(int32_t playerIndex) {
    for (int i = 0; i < kSwingCategories; ++i)
        g_categoryUsed[playerIndex][i] = 0;
}

float BallRadius() {
    void* ball = *g_gameBallStatePtr;
    if (!ball)
        return 0.0f;
    return rage::phInst_GetBound(ball)->m_radiusAboutCentroid;
}

const gdCrAttachmentData* BallAttachment(const pongBlender* blender) {
    return GetPlayerCharData(blender->m_playerIndex).m_pCreature->m_attachments[gdCrData::ATTACHMENT_BALL];
}

}  // namespace

// ── Set-up ──────────────────────────────────────────────────────────────────

/** pongBlender::~pongBlender @ 0x820CB960 | size: 0xE0. Only the four frames have to be destroyed. The deleting one [0] is 0x820CB910. */
pongBlender::~pongBlender() {}

/** pongBlender::SetPlayerIndex @ 0x820CBA40 | size: 0x188 (was game_BA40). Also starts listening to messages. */
void pongBlender::SetPlayerIndex(int32_t playerIndex) {
    m_playerIndex = playerIndex;
    if (m_serveBlender)
        m_serveBlender->m_playerIndex = playerIndex;
    if (m_faceBlender)
        m_faceBlender->m_playerIndex = playerIndex;
    if (m_swingBlender)
        m_swingBlender->m_playerIndex = playerIndex;
    for (pcrSwingSolver* solver : m_swingSolvers) {
        if (solver)
            solver->m_playerIndex = playerIndex;
    }
    if (m_junkSwingBlender)
        m_junkSwingBlender->m_playerIndex = playerIndex;

    if (m_postPointBlender) {
        m_postPointBlender->SetPlayerIndex(playerIndex);

        pongMessageSink* const sink = this;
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
    m_emoteBlender->SetPlayerIndex(playerIndex);
}

/** pongBlender::Process @ 0x820CD3B8 | size: 0xB0 [slot 1 of pongMessageSink]. Counts how often each emote was shown. */
void pongBlender::Process(const pongMessage* message) {
    if (!m_postPointBlender || message->m_id != msgInline::kEnterMiniEmote)
        return;
    if (m_postPointBlender->IsStopped())
        return;
    if (m_playerIndex != FieldAt<int32_t>(g_pPostPointMgr, 0x08))
        return;
    const int32_t index = m_postPointBlender->m_activeEmote;
    if (index >= 0)
        ++m_postPointBlender->m_playCounts[index];
}

/** pongBlender::Reset @ 0x820CBBC8 | size: 0x350 (was LocomotionStateAnim_BBC8_g) */
void pongBlender::Reset() {
    m_selectedSolver = nullptr;
    m_isEmoteStarted = 0;
    for (pcrSwingSolver* solver : m_swingSolvers) {
        if (solver) {
            solver->m_plan.Clear();
            solver->m_targetPosition = {};
        }
    }
    if (m_swingBlender)
        m_swingBlender->Stop();
    if (m_serveBlender)
        m_serveBlender->Reset();
    if (m_junkSwingBlender)
        m_junkSwingBlender->Reset();
    if (m_postPointBlender)
        m_postPointBlender->Reset();
    if (m_faceBlender)
        m_faceBlender->Reset();
    m_emoteBlender->Reset();
    if (m_locomotion)
        m_locomotion->Start(1, MatchSlots()->GetPlayerMatrix(m_playerIndex), 0);

    m_blendWeight = -1.0f;
    m_isInServeMode = 0;
    AnimSkeleton_ApplyFrame(m_skeleton, &m_keptFrame);
    AnimFrame_SetPose(&m_keptFrame, kAnimDofMoverTranslation, kAnimDofMoverRotation, 0, &g_identityQuatPose);
    m_swingSelectResult = 1;
    ClearUsedCategories(m_playerIndex);
}

/** pongBlender::PrepareServe @ 0x820CE2B8 | size: 0xC8 (was game_E2B8) */
void pongBlender::PrepareServe() {
    m_isInServeMode = 1;
    m_locomotion->Start(0, nullptr, 0);
    m_junkSwingBlender->Reset();
    m_swingBlender->Stop();
}

// ── Swings ──────────────────────────────────────────────────────────────────

/** pongBlender::MustQueueSwing @ 0x820CC2C0 | size: 0x108 (was game_C2C0). Only for players at a controller. */
bool pongBlender::MustQueueSwing(const SwingPlan* plan) const {
    if (g_optionNoDeferredSwings.IsSet())
        return false;
    if (MatchSlots()->m_controlModes[m_playerIndex] != gdGameData::CONTROL_HUMAN
            || (plan->m_flags & SwingPlan::kAbort))
        return false;
    if (!plan->HasSnapshot())
        return true;
    return !(plan->m_flags & (SwingPlan::kMiss | SwingPlan::kNear)) && plan->m_timeUntilStart > 0.0f;
}

/** pongBlender::StartSwing @ 0x820CE170 | size: 0x148 (was game_E170). Starts the swing of the chosen solver. */
void pongBlender::StartSwing() {
    pcrSwingSolver* const solver = m_selectedSolver;
    solver->FudgeBall();
    ShotEntry(m_playerIndex)->m_hitZone = solver->m_plan.m_hitZone;
    m_swingBlender->Start(&solver->m_plan, &solver->m_targetPosition);

    if (m_faceBlender) {
        uint8_t flags = 0;
        if (solver->m_isItz)
            flags |= pcrFaceAnimBlender::kItz;
        if (solver->m_isSoftShot)
            flags |= pcrFaceAnimBlender::kSoftshot;
        if (solver->m_plan.m_flags & SwingPlan::kAbort)
            flags |= pcrFaceAnimBlender::kAbort;
        if (solver->m_plan.m_flags & SwingPlan::kMiss)
            flags |= pcrFaceAnimBlender::kMiss;
        m_faceBlender->StartSwing(flags, solver->m_plan.m_hitZone);
    }
    ClearUsedCategories(m_playerIndex);
}

/**
 * pongBlender::GetPaddleVelocity @ 0x820CE458 | size: 0x1FC (was pongPlayer_E458_g)
 *
 * For a swing the PostHitPaddleVel of its clips, faster by as much as the
 * contact comes earlier than in the clips. For a serve that of its clip. Turned
 * round for the player on the far side.
 */
vec3 pongBlender::GetPaddleVelocity() const {
    vec3 velocity;
    velocity.x = velocity.y = velocity.z = 0.0f;  // the fourth lane is left unset
    const bool isSwinging = IsSwinging();
    if (!isSwinging && !IsServing())
        return velocity;

    if (isSwinging) {
        const SwingPlan& plan = m_selectedSolver->m_plan;
        velocity = plan.m_clips.m_postHitPaddleVelocity;
        if (plan.m_timeUntilStart >= 0.0f && !m_swingBlender->m_hasAnticipation) {
            const float speed = static_cast<float>(plan.m_contactFrame) * kFrameTime
                              / (m_swingBlender->m_contactTime - m_swingBlender->m_startTime);
            velocity.x *= speed;
            velocity.y *= speed;
            velocity.z *= speed;
            velocity._pad *= speed;
        }
    } else if (IsServing()) {
        const pcrSwingBlend* const clips = m_serveBlender->m_serve->m_blends[m_serveBlender->m_blend];
        if (clips)
            velocity = clips->m_postHitPaddleVelocity;
    }
    if (!MatchSlots()->m_bFarSide[m_playerIndex])
        Vector_RotateY(&velocity.x, kPi);
    return velocity;
}

// ── Frames ──────────────────────────────────────────────────────────────────

/** pongBlender::BlendFrame @ 0x820CC5A8 | size: 0xD0 (was game_C5A8). The timer goes from 0 to 1 and then to -1. */
AnimFrame* pongBlender::BlendFrame(const AnimFrame* frame) {
    AnimFrame* const result = &m_blendFrame;
    AnimFrame_Blend(result, &m_keptFrame, nullptr, nullptr, nullptr, 0.0f, AnimDof_CopyCallback, 0);
    float weight = m_blendWeight >= 0.0f ? m_blendWeight : 0.0f;
    weight = weight - 1.0f >= 0.0f ? 1.0f : weight;
    AnimFrame_Blend(result, frame, nullptr, nullptr, nullptr, weight, AnimDof_BlendCallback, 0);

    m_blendWeight += g_cm_frameTime;
    if (m_blendWeight > 1.0f)
        m_blendWeight = -1.0f;
    return result;
}

/** pongBlender::IsPlayingAlternative @ 0x820CD738 | size: 0x74 (was game_D738). Asks the current state of the movement, if it is not blending. */
bool pongBlender::IsPlayingAlternative() const {
    if (m_movementWeight > 0.0f || m_movementWeight != m_movementWeight) {
        const pongLocomotionController* const locomotion = m_locomotion;
        if (locomotion->m_isEnabled) {
            if (LocomotionState* const state = locomotion->m_blender.m_state)
                return state->IsPlayingAlternative();
        }
    }
    return 0;
}

/**
 * pongBlender::GetHeldBallMatrix @ 0x820CE090 | size: 0xDC (was game_E090)
 *
 * The attachment is made for a ball of the normal size; a larger one is moved
 * along the first axis of the hand by what its radius has grown.
 */
void pongBlender::GetHeldBallMatrix(phMat44* outMatrix) const {
    phMat44 hand;
    BallAttachment(this)->GetBoneMatrix(&hand, m_skeleton);
    BallAttachment(this)->GetPropMatrix(outMatrix, m_skeleton);

    const float scale = g_activeBallNodePtr->m_scale;
    const float distance = (1.0f - 1.0f / scale) * BallRadius();
    outMatrix->row[3].x += hand.row[0].x * distance;
    outMatrix->row[3].y += hand.row[0].y * distance;
    outMatrix->row[3].z += hand.row[0].z * distance;
    outMatrix->row[3].w += hand.row[0].w * distance;
}
