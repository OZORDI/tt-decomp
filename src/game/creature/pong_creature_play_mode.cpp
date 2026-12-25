/**
 * pong_creature_play_mode.cpp - what a creature does when the play mode changes,
 * how fast its mover may go, and what it does in every update
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "anim/pcr_anim_events.hpp"
#include "anim/pcr_face_anim_blender.hpp"
#include "game/data/gd_char_data.hpp"
#include "game/data/gd_cr_data.hpp"
#include "game/data/player_slots.hpp"
#include "game/match/pong_message_ids.hpp"
#include "game/network/pong_net_events.hpp"
#include "game/player/pong_blender.hpp"
#include "game/player/pong_player_internal.hpp"
#include "look_at_driver.hpp"
#include "pong_creature.hpp"
#include "pong_mover.hpp"
#include "rage/animation/anim_math.hpp"
#include "rage/sys_param.hpp"
#include "game/data/gd_game_data.hpp"

#include <cmath>
#include <cstring>

using namespace pongGuest;

extern uint8_t g_useDebugRestMatrix;             // @ 0x82606327
extern float g_debugRestMatrix[16];              // @ 0x82606910
sysParam g_optionNoPlayerDraw("noplayerdraw");  // @ 0x825C9F28

sysParam g_optionNoHeadIk("noheadik");  // @ 0x825C9F3C
uint8_t g_isLookAtDisabled = 0;                  // @ 0x82606325  if set, creatures look at nothing; only read

extern void pongCreature_RequestTeleport(pongCreature* creature, const char* caller, const float* matrix,
                                         bool resetSimulated, bool immediate, bool skipInstance);  // @ 0x820C7CE8  teleports
extern bool pongPlayer_IsServing(const pongPlayer* player);  // @ 0x8218C690

namespace {

/** The limits shared by all characters. */
const gdPlyrLimits& Limits() {
    return *g_pCharDataMgr->m_pLimits;
}

/** The attributes of the character of a player. */
const gdPlyrAttr& Attributes(uint32_t playerIndex) {
    return *static_cast<const gdCharData*>(plrPlayerMgr_GetCharData(g_pGameData, playerIndex))->m_pAttributes;
}

/** The character's attributes do not count for this player. */
bool IgnoresStats(uint32_t playerIndex) {
    return g_pGameData->m_onFire[playerIndex][2].m_isSet != 0;
}

float Clamp(float value, float lower, float upper) {
    const float raised = value - lower >= 0.0f ? value : lower;
    return raised - upper >= 0.0f ? upper : raised;
}

float SignOf(float value) {
    if (value > 0.0f)
        return 1.0f;
    return value < 0.0f ? -1.0f : 0.0f;
}

}  // namespace

/** pongMover_GetMaxSpeed @ 0x820CB4D0 | size: 0xC8 (was pg_B4D0_g) */
float pongMover_GetMaxSpeed(const pongMover* mover) {
    if (mover->m_flags & 4)
        return Limits().m_maxSrvMoveSpeed;
    if (IgnoresStats(mover->m_playerIndex))
        return Limits().m_maxMoveSpeed;
    return Attributes(mover->m_playerIndex).m_speed * Limits().m_maxMoveSpeed;
}

/**
 * pongMover_GetMaxAcceleration @ 0x820CB368 | size: 0x164 (was game_B368)
 *
 * While m_usesSpeedUpAcceleration is set the original blends by m_speedUpTime,
 * but both ends are the same setting.
 */
float pongMover_GetMaxAcceleration(const pongMover* mover) {
    const uint32_t player = mover->m_playerIndex;
    const float limit = mover->m_usesSpeedUpAcceleration ? Limits().m_maxMoveAccel : Limits().m_maxMoveAccelNoSpeedUp;
    if (IgnoresStats(player))
        return limit;
    return Attributes(player).m_footwork * limit;
}

/**
 * pongMover_GetSpeedChangeDistance @ 0x820CAF18 | size: 0x170 (was game_AF18)
 *
 * The way along each axis on which the speed goes from one value to another:
 * the difference of the squares over twice the acceleration. `out` is the
 * hidden result pointer.
 */
vec3* pongMover_GetSpeedChangeDistance(vec3* out, const pongMover* mover, const vec3* fromVelocity,
                                       const vec3* toVelocity) {
    const float signX = SignOf(fromVelocity->x + toVelocity->x);
    const float signZ = SignOf(fromVelocity->z + toVelocity->z);
    vec3 change;
    change.x = std::fabs(toVelocity->x * toVelocity->x - fromVelocity->x * fromVelocity->x) * signX;
    change.y = std::fabs(toVelocity->y * toVelocity->y - fromVelocity->y * fromVelocity->y) * 0.0f;
    change.z = std::fabs(toVelocity->z * toVelocity->z - fromVelocity->z * fromVelocity->z) * signZ;
    // The callers add this one too. 0 for all finite velocities.
    change._pad = (toVelocity->_pad * toVelocity->_pad - fromVelocity->_pad * fromVelocity->_pad) * 0.0f;
    *out = change;
    const float acceleration = pongMover_GetMaxAcceleration(mover);
    // One step of refinement, as in the original: without any acceleration the way is NaN and not infinite.
    const float estimate = 1.0f / acceleration;
    const float inverse = estimate + estimate * (1.0f - estimate * acceleration);
    out->x = change.x * inverse * 0.5f;
    out->y = change.y * inverse * 0.5f;
    out->z = change.z * inverse * 0.5f;
    out->_pad = change._pad * inverse * 0.5f;
    return out;
}

/** pongCreature_SetPlayMode @ 0x820C6CF8 | size: 0x340 (was pg_6CF8). See pongPlayer_SetPlayMode. */
void pongCreature_SetPlayMode(pongCreature* creature, int32_t playMode) {
    pongBlender* const blender = creature->m_blender;
    int32_t& currentMode = creature->m_playMode;
    uint8_t& isEmoteStarted = FieldAt<uint8_t>(blender, 0x14);
    pongMover* const mover = creature->m_mover;

    if (currentMode == playMode) {
        if (!isEmoteStarted && playMode == PLAY_MODE_EMOTE) {
            isEmoteStarted = 1;
            CallVirtual<void>(blender->m_pEmoteBlender, 3);
        }
        return;
    }

    if (currentMode == PLAY_MODE_RESTING && playMode == PLAY_MODE_WAITING) {
        FieldAt<uint8_t>(blender, 0x13) = 0;
        blender->m_pLocomotion->Start(1, nullptr, 0);
        mover->m_flags &= ~4;
    } else if (currentMode == PLAY_MODE_EMOTE) {
        creature->m_isVisible = !g_optionNoPlayerDraw.IsSet();
        isEmoteStarted = 0;
        CallVirtual<void>(blender->m_pEmoteBlender, 3);
        const PlayerManagerView* players = GetPlayerManager();
        mover->Reset(pongPlayer_IsServing(
            reinterpret_cast<const pongPlayer*>(players->m_pPlayers[players->m_slotPlayers[creature->m_playerIndex]])));
    }

    if (currentMode == PLAY_MODE_RALLY)
        creature->m_isInRally = 0;
    if (currentMode != PLAY_MODE_RESTING && playMode == PLAY_MODE_SERVE) {
        pongBlender_PrepareServe(blender);
        mover->m_flags |= 4;
        const float maxSpeed = pongMover_GetMaxSpeed(mover);
        g_useDebugRestMatrix = 0;
        mover->m_inputX = Clamp(mover->m_inputX, -maxSpeed, maxSpeed);
        mover->m_inputZ = Clamp(mover->m_inputZ, -maxSpeed, maxSpeed);
    } else if (playMode == PLAY_MODE_EMOTE) {
        pongBlender_Reset(blender);
        isEmoteStarted = 1;
        CallVirtual<void>(blender->m_pEmoteBlender, 3);
    } else if (playMode == PLAY_MODE_RESTING) {
        const float* place = MatchSlots()->GetPlayerMatrix(mover->m_playerIndex);
        for (int i = 0; i < 16; ++i)
            g_debugRestMatrix[i] = place[i];
        const int32_t player = creature->m_playerIndex;
        if (g_pGameData->IsOnlineMatch()
            && MatchSlots()->m_controlModes[player] == gdGameData::CONTROL_HUMAN) {
            PostGameMessage(msgNet::kServeReady, (player != 0 ? 2 : 1) | 0x40, 0, nullptr);
        }
    } else if (playMode == PLAY_MODE_RALLY) {
        creature->m_isInRally = 1;
    }

    if (currentMode == PLAY_MODE_RESTING)
        PostGameMessagef(msgPlyr::kExitServeReady, SlotMask(static_cast<uint32_t>(creature->m_playerIndex)) | 0x80, "i",
                         playMode == PLAY_MODE_SERVE ? 1 : 0);
    if (playMode != PLAY_MODE_EMOTE && playMode != PLAY_MODE_NONE) {
        creature->m_isEmoteStarted = 0;
        creature->m_isPointOver = 0;
    }
    creature->SetSwingQueued(false);
    currentMode = playMode;
}

/**
 * pongCreature::UpdatePose @ 0x820C69A0 | size: 0x1C8 (was pongPlayer_69A0_g)
 *
 * Steps the blenders, moves the creature along with its swing and turns the
 * result into bone matrices. Then the head and the eyes are turned.
 */
void pongCreature::UpdatePose() {
    pongPlayer* const blender = m_blender;
    if (blender != nullptr) {
        blender->UpdateAnimationState();
        if (m_mover != nullptr && m_playerIndex >= 0 && !blender->IsEmoting() &&
            (blender->IsSwinging() || blender->IsServing() || blender->IsJunkSwinging())) {
            const bool clampToCourt = blender->IsJunkSwinging();
            const vec3 movement = blender->GetSwingTargetVector();
            pongMover_Move(m_mover, &movement, clampToCourt);
        }
    }

    // The original asks here whether a replay is playing, but does the same in both cases.
    AnimSkeleton_CalcBoneMatrices(m_skeleton);

    if (m_hasLookAt && !g_optionNoHeadIk.IsSet() && !g_isLookAtDisabled) {
        AnimFrame* const frame = reinterpret_cast<AnimFrame*>(&blender->m_animFrame);
        m_lookAtController->UpdateBody();
        m_lookAtController->ApplyToFrame(frame, false);
        m_lookAtController->UpdateFace();
        m_lookAtController->ApplyToFrame(frame, true);
    }
}

/** pongCreature::StartEmote @ 0x820C7530 | size: 0x360. The name comes from its messages. */
void pongCreature::StartEmote(bool resetSimulated) {
    const CreatureAnimationRequest& request = g_creatureAnimationRequests[m_playerIndex];
    if (request.m_clipName == nullptr) {
        rage_DebugLog("pongCreature::StartEmote() - specify an animation before starting to play");
        return;
    }
    const pongAnimationInfo* const info = pongCreatureType_FindAnimation(m_type, request.m_clipName);
    const AnimClip* const clip = info != nullptr ? info->m_clip : nullptr;
    if (clip == nullptr) {
        rage_DebugLog("pongCreature::StartEmote() - trying to play nonexistent anim '%s'", request.m_clipName);
        return;
    }

    float matrix[4][4];
    std::memcpy(matrix, request.m_matrix, sizeof(matrix));
    if (Matrix_IsIdentity(request.m_matrix[0])) {
        AnimDofQuaternion rotation(kAnimDofMoverRotation, 0);
        AnimDofVector3 translation(kAnimDofMoverTranslation, 0);
        AnimClip_SampleDof(clip, 0.0f, &rotation);
        AnimClip_SampleDof(clip, 0.0f, &translation);
        Quat_ToMatrix(matrix[0], rotation.m_value);
        std::memcpy(matrix[3], translation.m_value, sizeof(matrix[3]));
        if (MatchSlots()->m_bFarSide[m_playerIndex] == 0) {
            Matrix_RotateYHalfTurn(matrix[0]);
        }
    }
    const gdCrData* const data =
        static_cast<const gdCharData*>(plrPlayerMgr_GetCharData(g_pGameData, m_playerIndex))->m_pCreature;
    rage_DebugLog("pongCreature::StartEmote() - '%s' playing '%s' anim at (%.2f, %.2f, %.2f)",
                  data->m_modelNames[0][0], request.m_clipName, matrix[3][0], matrix[3][1], matrix[3][2]);

    pongBlender* const blender = m_blender;
    float motion[4] = {0.0f, 0.0f, 0.0f};  // up to the start time; the fourth lane is not set in the original
    if (CallVirtual<bool>(blender->m_pEmoteBlender, 5, clip, motion, request.m_startTime)) {
        if (auto* const face = GuestPtr<pcrFaceAnimBlender>(blender->m_faceBlender)) {
            face->StartEmote(clip->m_name, request.m_startTime);
        }
    }
    m_isEmoteStarted = 1;

    if (request.m_startTime > 0.0f) {
        for (int axis = 0; axis < 3; ++axis) {
            matrix[3][axis] += matrix[0][axis] * motion[0] + (matrix[2][axis] * motion[2] + matrix[1][axis] * motion[1]);
        }
    }
    pongCreature_RequestTeleport(this, "pongCreature::StartEmote", matrix[0], resetSimulated, true, false);
}
